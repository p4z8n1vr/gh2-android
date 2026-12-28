// The save, kept in save.bin instead of on the memory card: the career of
// the game being played (content/campaigns.h) under that game's sections,
// every other game's left as they are.
//
// GHMCSaveData (retail 0x14b240) has Campaign::Save fill a 0x21c00-byte
// buffer, then SaveData1 writes it to the card on a worker thread.
// GHMCLoadData (0x14b9b0) reads it back in LoadData1, and LoadData2 hands it
// to Campaign::Load. Both card halves are replaced: a save turns the buffer
// into store sections, a load turns them back into a buffer. The menus, their
// result codes and Campaign stay the game's.
//
// The store keeps only what differs from a fresh campaign, the one the game
// builds at boot. LoadData2's first call saves that campaign once as the base
// every later load and save measures against, and a campaign switch takes the
// rebuilt Campaign as the new game's (enterGame).
//
// The game's card holds nothing (save/card.cpp). --import-card's PCSX2 card
// is read in place of save.bin by the first load, and becomes save.bin at once.
// --export-card writes the save to a PCSX2 card after the load and each save,
// as the game would have: the save, its icon and the marker file.
//
// Other games' songs get rows in GH2's high score table (HighScoreDB, built
// from a song list at 0x13cef0), starting on their own game's names: the
// fresh campaign takes them, and so does the game, through a load of it.

#include "save/save.h"

#include "guest.h"
#include "hook.h"
#include "save/gh2_text.h"
#include "save/profiles.h"
#include "save/ps2_card.h"
#include "save/results.h"
#include "save/store.h"
#include "script.h"
#include "settings/ini.h"
#include "settings/settings.h"
#include "worker.h"

#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <utility>

namespace gh2::save
{
    namespace
    {
        constexpr uint32_t kBufferSize = 0x21c00u;
        constexpr uint32_t kStreamSize = 0x40u; // a BufStream; GHMCSaveData's stack holds one in 0x20
        constexpr uint32_t kIconSysSize = 964;  // sceMcIconSys

        // ui/mem_card.dta's codes. Any load error but these two asks to make a save.
        constexpr int32_t kNoError = 0;
        constexpr int32_t kReadWriteFailed = -104;
        constexpr int32_t kCorrupt = -105;
        constexpr int32_t kFileExists = -120;

        enum class Loaded
        {
            kNothing,
            kStore,
            kCard,
        };

        const Addresses *s_addresses = nullptr;
        std::string s_path;
        std::string s_importCard;
        std::string s_exportCard;
        bool s_inMemory = false; // a save goes no further than s_store
        Store s_store;
        Loaded s_loaded = Loaded::kNothing;
        std::string s_loadedFrom;
        std::optional<gh2::Save> s_fresh;
        gh2::SongGames s_songGames;
        std::string s_game = "gh2"; // whose career the Campaign holds
        std::map<std::string, std::array<std::string, 5>> s_scoreNames; // by game

        std::string path()
        {
            return s_path.empty() ? settings::userDataPath("save.bin") : s_path;
        }

        // state.ini, beside save.bin, or beside --save's file so a run keeps
        // its own: [game] last, the game last entered, and engine, the note
        // engine picked, and where the menus were left (state()). Written at
        // every change, where the save holds the game only once it saves
        // again, and read before the boot loads the save.
        std::string statePath()
        {
            return s_path.empty() ? settings::userDataPath("state.ini")
                                  : (std::filesystem::path(s_path).parent_path() / "state.ini").string();
        }

        // Its values by section and key, read once.
        using State = std::map<std::string, std::map<std::string, std::string>>;
        std::optional<State> s_state;

        State &readState()
        {
            if (s_state)
                return *s_state;
            s_state.emplace();
            std::ifstream in(statePath());
            std::string line, section;
            while (std::getline(in, line))
            {
                line = ini::trim(line);
                if (ini::skipped(line))
                    continue;
                if (const auto name = ini::sectionName(line))
                    section = *name;
                else if (const size_t eq = line.find('='); eq != std::string::npos)
                    (*s_state)[section][ini::trim(line.substr(0, eq))] = ini::trim(line.substr(eq + 1));
            }
            return *s_state;
        }

        // [band N <game> <difficulty>], if the save has it.
        const Section *bandSection(int slot, const std::string &game, const char *difficulty)
        {
            return s_store.find("band " + std::to_string(slot + 1) + " " + game + " " + difficulty);
        }

        // [quickplay <game> <difficulty>], if the save has it.
        const Section *quickplaySection(const std::string &game, const char *difficulty)
        {
            return s_store.find("quickplay " + game + " " + difficulty);
        }

        gh2::Games games()
        {
            gh2::Games out{s_game, {}};
            for (const auto &[song, game] : s_songGames)
                out.songs[song] = game;
            return out;
        }

        // --export-card's, else settings.ini's export_card puts GHClassic.ps2
        // beside save.bin. Empty when there is none.
        std::string exportPath()
        {
            if (!s_exportCard.empty() || !settings::get(settings::kExportCard))
                return s_exportCard;
            return (std::filesystem::path(path()).parent_path() / "GHClassic.ps2").string();
        }

        std::string guestString(uint8_t *rdram, uint32_t pointer)
        {
            return reinterpret_cast<const char *>(getMemPtr(rdram, load<uint32_t>(rdram, pointer)));
        }

        // OptionData::Save's (0x10d330) fields that settings.ini holds. A load
        // takes settings.ini's, seeding any it lacks from the save; a save
        // hands back what the options menu changed. Widescreen and the sync
        // offset are settings/video_options.cpp's and settings/latency.cpp's.
        struct OptionField
        {
            size_t offset;
            size_t size;
            settings::Key key;
        };
        constexpr OptionField kOptionFields[] = {
            {4, 1, settings::kLefty},        {5, 1, settings::kLeftyP2},    {6, 4, settings::kBandVolume},
            {10, 4, settings::kGuitarVolume}, {14, 4, settings::kFxVolume}, {18, 1, settings::kStereo},
        };

        int32_t optionValue(const std::array<uint8_t, gh2::kOptionsSize> &options, const OptionField &field)
        {
            int32_t value = 0;
            std::memcpy(&value, options.data() + field.offset, field.size);
            return value;
        }

        void applyOptions(std::array<uint8_t, gh2::kOptionsSize> &options)
        {
            for (const OptionField &field : kOptionFields)
            {
                if (!settings::isSet(field.key))
                    settings::set(field.key, optionValue(options, field));
                const int32_t value = settings::get(field.key);
                std::memcpy(options.data() + field.offset, &value, field.size);
            }
        }

        void keepOptions(const std::array<uint8_t, gh2::kOptionsSize> &options)
        {
            for (const OptionField &field : kOptionFields)
                if (optionValue(options, field) != settings::get(field.key))
                    settings::set(field.key, optionValue(options, field));
        }

        void finish(R5900Context *ctx, int32_t result)
        {
            setReturnS32(ctx, result);
            ctx->pc = GPR_U32(ctx, 31);
        }

        // Campaign's Save (vtable slot +0x40) or Load (+0x50) over a buffer
        // of our own, as GHMCSaveData and LoadData2 do. A slot is a this
        // adjustment, then the function. `bytes` go in first and come back out.
        void runCampaign(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime, uint32_t slot,
                         std::vector<uint8_t> &bytes)
        {
            const auto call = [&](uint32_t function, std::initializer_list<uint32_t> args) {
                return static_cast<uint32_t>(runtime->callGuestFunction(rdram, ctx, function, args));
            };
            const uint32_t buffer = call(s_addresses->builtinNew, {kBufferSize});
            // Zeroed: a Save that writes nothing must leave nothing to parse.
            std::memset(getMemPtr(rdram, buffer), 0, kBufferSize);
            std::memcpy(getMemPtr(rdram, buffer), bytes.data(), std::min<size_t>(bytes.size(), kBufferSize));
            const uint32_t stream = call(s_addresses->builtinNew, {kStreamSize});
            call(s_addresses->bufStreamCtor, {stream, buffer, kBufferSize, 1u});
            const uint32_t campaign = load<uint32_t>(rdram, s_addresses->theCampaign);
            const uint32_t vtable = load<uint32_t>(rdram, campaign);
            const uint32_t self =
                campaign + static_cast<uint32_t>(static_cast<int32_t>(load<int16_t>(rdram, vtable + slot)));
            call(load<uint32_t>(rdram, vtable + slot + 4u), {self, stream});
            call(s_addresses->binStreamDtor, {stream, 2u});
            const uint8_t *out = getMemPtr(rdram, buffer);
            bytes.assign(out, out + kBufferSize);
            call(s_addresses->builtinDelete, {stream});
            call(s_addresses->builtinDelete, {buffer});
        }

        std::optional<gh2::Save> saveCampaign(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
        {
            std::vector<uint8_t> bytes;
            runCampaign(rdram, ctx, runtime, 0x40u, bytes);
            return gh2::parse(bytes.data(), bytes.size());
        }

        void loadCampaign(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime, const gh2::Save &save)
        {
            std::vector<uint8_t> bytes = gh2::write(save);
            runCampaign(rdram, ctx, runtime, 0x50u, bytes);
        }

        // Campaign::DeleteSlot builds the band's ProfileState anew from the
        // config as it is now, which guitars lent from other games have grown
        // since the Campaign built the other bands': the items no longer line
        // up, Campaign::Save writes what no load reads, and nothing saves
        // until a campaign switch brings the deleted band back. The band goes
        // through the save instead, its slot the fresh campaign's again.
        PS2Runtime::RecompiledFunction s_deleteSlot = nullptr;
        void deleteSlot(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
        {
            const R5900Context saved = *ctx;
            const uint32_t campaign = GPR_U32(ctx, 4);
            const int32_t slot = GPR_S32(ctx, 5);
            std::optional<gh2::Save> save;
            if (s_fresh && slot >= 0 && slot < gh2::kProfiles)
                save = saveCampaign(rdram, ctx, runtime);
            // All access on: Save wrote nothing.
            if (!save)
            {
                *ctx = saved;
                callOriginal(rdram, ctx, runtime, s_addresses->campaignDeleteSlot, s_deleteSlot);
                return;
            }
            save->profiles[slot] = s_fresh->profiles[slot];
            const auto reset = [&](std::vector<gh2::Item> &items, const std::vector<gh2::Item> &fresh, int per)
            {
                for (gh2::Item &item : items)
                    for (const gh2::Item &base : fresh)
                        if (base.name == item.name)
                            for (int i = slot * per; i < (slot + 1) * per; ++i)
                                item.states[i] = base.states[i];
            };
            reset(save->profileItems, s_fresh->profileItems, 1);
            reset(save->campaignItems, s_fresh->campaignItems, gh2::kDifficulties);
            loadCampaign(rdram, ctx, runtime, *save);
            // DeleteSlot's own last steps: the band played, if this one, is
            // slot 0's, and the Campaign has changed.
            if (load<int32_t>(rdram, campaign + 0x48u) == slot)
                store<int32_t>(rdram, campaign + 0x48u, 0);
            store<uint32_t>(rdram, campaign + 0x7cu, 1u);
            *ctx = saved;
            ctx->pc = GPR_U32(ctx, 31);
        }

        // Other games' songs start on their own game's names.
        void nameDefaults(gh2::Save &fresh)
        {
            for (gh2::SongScores &song : fresh.scores)
                if (const auto game = s_songGames.find(song.song); game != s_songGames.end())
                    for (auto &list : song.lists)
                        for (int rank = 0; rank < gh2::kScoresPerList; ++rank)
                            list[rank].name = s_scoreNames[game->second][rank];
        }

        // The song list HighScoreDB is built from (Campaign's constructor,
        // 0x12cf00) gains the other games' songs: every one the campaign's
        // own list lacks.
        struct HighScoreDbTag;
        void onHighScoreDb(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
        {
            const R5900Context saved = *ctx;
            const uint32_t songs = GPR_U32(ctx, 5);
            const uint32_t scratch = GPR_U32(ctx, 29) - 0x20u;
            SET_GPR_U32(ctx, 29, scratch - 0x10u);
            std::set<std::string> listed;
            for (uint32_t at = load<uint32_t>(rdram, songs); at < load<uint32_t>(rdram, songs + 4u); at += 4u)
                listed.insert(reinterpret_cast<const char *>(getMemPtr(rdram, load<uint32_t>(rdram, at))));
            for (const auto &[song, game] : s_songGames)
            {
                if (listed.count(song) != 0u)
                    continue;
                const uint32_t symbol = script::symbol(rdram, ctx, runtime, song);
                pushBack(rdram, ctx, runtime, songs, &symbol, 4u, s_addresses->symbolsInsertOverflow, scratch);
            }
            *ctx = saved;
        }

        std::string gameOf(const std::string &song)
        {
            const auto it = s_songGames.find(song);
            return it == s_songGames.end() ? s_game : it->second;
        }

        // A game's save folder as each game writes it: the marker file named
        // after it (holding "dummydata"), the save padded to its size, then
        // icon.sys and the icon.
        std::vector<Ps2Card::File> saveFolder(const std::string &dir, const std::string &saveFile,
                                              std::vector<uint8_t> stream, uint32_t size,
                                              std::vector<uint8_t> iconSys, const std::string &iconFile,
                                              std::vector<uint8_t> icon)
        {
            stream.resize(size, 0);
            return {
                {dir, {'d', 'u', 'm', 'm', 'y', 'd', 'a', 't', 'a', 0}},
                {saveFile, std::move(stream)},
                {"icon.sys", std::move(iconSys)},
                {iconFile, std::move(icon)},
            };
        }

        void writeCard(uint8_t *rdram, const gh2::Save &save, const std::string &to)
        {
            std::optional<Ps2Card> card = Ps2Card::open(to);
            if (!card)
            {
                std::error_code error;
                if (std::filesystem::exists(to, error))
                {
                    std::cerr << "[save] " << to << " is not an 8 MB PS2 card; not exported" << std::endl;
                    return;
                }
                card = Ps2Card::format();
            }
            const uint32_t icon = load<uint32_t>(rdram, s_addresses->mcIconData);
            if (icon == 0u)
            {
                std::cerr << "[save] no card icon built; not exported" << std::endl;
                return;
            }
            const uint8_t *iconSys = getMemPtr(rdram, s_addresses->mcIconSys);
            const uint8_t *iconData = getMemPtr(rdram, icon);
            const std::string saveFile = guestString(rdram, s_addresses->mcSaveFile);
            // Its own songs alone: the game would drop the rest on loading.
            gh2::Save own = save;
            std::erase_if(own.scores, [](const gh2::SongScores &s) { return gameOf(s.song) != s_game; });
            const std::string dir = guestString(rdram, s_addresses->mcBaseDir);
            auto stream = gh2::write(own);
            if (stream.size() > kBufferSize)
            {
                std::cerr << "[save] save does not fit its card file" << std::endl;
                return;
            }
            auto folder = saveFolder(dir, saveFile, std::move(stream), kBufferSize,
                                     {iconSys, iconSys + kIconSysSize}, guestString(rdram, s_addresses->mcIconFile),
                                     {iconData, iconData + load<uint32_t>(rdram, s_addresses->mcIconSize)});
            if (!card->replaceDir(dir, folder) || !card->save(to))
                std::cerr << "[save] could not write " << to << std::endl;
            else
                std::cout << "[save] exported to " << to << std::endl;
        }

        void saveData1(uint8_t *rdram, R5900Context *ctx, PS2Runtime *)
        {
            const uint32_t buffer = load<uint32_t>(rdram, s_addresses->mcBuffer);
            const std::optional<gh2::Save> save = gh2::parse(getMemPtr(rdram, buffer), kBufferSize);
            // All access on: Campaign::Save wrote nothing, and the card would
            // have taken the buffer's garbage.
            if (!save)
                return finish(ctx, kNoError);
            if (!s_fresh)
            {
                std::cerr << "[save] no fresh campaign to measure against; not saved" << std::endl;
                return finish(ctx, kReadWriteFailed);
            }
            if (s_inMemory)
            {
                keepOptions(save->options);
                gh2::toStore(*save, *s_fresh, s_store, games());
                std::cout << "[save] kept in memory, not written" << std::endl;
                return finish(ctx, kNoError);
            }
            // As retail's (0x14b514): a save already there is replaced only once
            // the player said so, which the menus ask for on this code.
            Store old;
            const ReadResult there = readFile(path(), old);
            if (there != ReadResult::kMissing && load<uint32_t>(rdram, s_addresses->mcOverwrite) == 0u)
                return finish(ctx, kFileExists);
            keepOptions(save->options);
            gh2::toStore(*save, *s_fresh, s_store, games());
            // A damaged save is only ever replaced by choice, and kept aside.
            if (there == ReadResult::kCorrupt)
            {
                std::error_code error;
                std::filesystem::rename(path(), path() + ".bad", error);
                std::cerr << "[save] the damaged save is now " << path() << ".bad" << std::endl;
            }
            if (!writeFile(path(), s_store))
            {
                std::cerr << "[save] could not write " << path() << std::endl;
                return finish(ctx, kReadWriteFailed);
            }
            if (const std::string to = exportPath(); !to.empty())
                writeCard(rdram, *save, to);
            finish(ctx, kNoError);
        }

        // --import-card's save into the load buffer, once: a later load in
        // the same run is save.bin's.
        bool readCardSave(uint8_t *rdram)
        {
            // The save read here is GH2's career.
            if (s_importCard.empty() || s_game != "gh2")
                return false;
            s_loadedFrom = std::exchange(s_importCard, {});
            const std::string dir = guestString(rdram, s_addresses->mcBaseDir);
            const std::string file = guestString(rdram, s_addresses->mcSaveFile);
            const std::optional<Ps2Card> card = Ps2Card::open(s_loadedFrom);
            const std::optional<std::vector<uint8_t>> found = card ? card->read(dir, file) : std::nullopt;
            if (!found)
            {
                std::cerr << "[save] no " << dir << "/" << file << " on " << s_loadedFrom << std::endl;
                return false;
            }
            std::memcpy(getMemPtr(rdram, load<uint32_t>(rdram, s_addresses->mcBuffer)), found->data(),
                        std::min<size_t>(found->size(), kBufferSize));
            return true;
        }

        void loadData1(uint8_t *rdram, R5900Context *ctx, PS2Runtime *)
        {
            s_loaded = Loaded::kNothing;
            Store store;
            const ReadResult read = readFile(path(), store);
            if (read == ReadResult::kOk)
                s_store = std::move(store);
            if (readCardSave(rdram))
            {
                s_loaded = Loaded::kCard;
                return finish(ctx, kNoError);
            }
            // Only the other games' scores on the card: over save.bin, or a
            // fresh campaign.
            if (read == ReadResult::kOk)
            {
                s_loaded = Loaded::kStore;
                return finish(ctx, kNoError);
            }
            switch (read)
            {
            case ReadResult::kOk:
                break;
            case ReadResult::kCorrupt:
                // The game's damaged-save dialog, which offers to make a new one.
                std::cerr << "[save] " << path() << " is damaged" << std::endl;
                return finish(ctx, kCorrupt);
            case ReadResult::kMissing:
                break;
            }
            finish(ctx, kReadWriteFailed);
        }

        // A card save is GH2's alone: it takes GH2's progress and the scores of
        // the songs it has, and the other games' scores stay.
        void overCard(gh2::Save &save, const gh2::Save &card)
        {
            std::vector<gh2::SongScores> scores = card.scores;
            for (const gh2::SongScores &song : save.scores)
                if (std::none_of(scores.begin(), scores.end(),
                                 [&](const gh2::SongScores &s) { return s.song == song.song; }))
                    scores.push_back(song);
            save = card;
            save.scores = std::move(scores);
        }

        // A card save becomes save.bin at once, the old one kept as save.bin.bak.
        void storeCardSave(const gh2::Save &save)
        {
            if (s_inMemory)
            {
                gh2::toStore(save, *s_fresh, s_store, games());
                return;
            }
            std::error_code error;
            if (std::filesystem::exists(path(), error))
                std::filesystem::copy_file(path(), path() + ".bak", std::filesystem::copy_options::overwrite_existing,
                                           error);
            gh2::toStore(save, *s_fresh, s_store, games());
            if (writeFile(path(), s_store))
                std::cout << "[save] " << s_loadedFrom << " is now " << path() << std::endl;
            else
                std::cerr << "[save] could not write " << path() << std::endl;
        }

        // Guest calls clobber the hooked call's arguments, so the context goes back.
        struct LoadData2Tag;
        void onLoadData2(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
        {
            R5900Context saved = *ctx;
            if (!s_fresh)
            {
                s_fresh = saveCampaign(rdram, ctx, runtime);
                // The other games' rows take their names in the game too, so
                // a save without them leaves them right.
                if (s_fresh && !s_songGames.empty())
                {
                    nameDefaults(*s_fresh);
                    gh2::Save boot = *s_fresh;
                    applyOptions(boot.options);
                    loadCampaign(rdram, ctx, runtime, boot);
                }
            }
            if (GPR_S32((&saved), 4) == kNoError && s_loaded != Loaded::kNothing)
            {
                uint8_t *buffer = getMemPtr(rdram, load<uint32_t>(rdram, s_addresses->mcBuffer));
                std::optional<gh2::Save> save;
                if (s_fresh)
                    save = gh2::fromStore(s_store, *s_fresh, games());
                if (save && s_loaded == Loaded::kCard)
                {
                    if (const std::optional<gh2::Save> card = gh2::parse(buffer, kBufferSize))
                        overCard(*save, *card);
                    else
                        save.reset();
                }
                std::vector<uint8_t> bytes;
                if (save)
                {
                    applyOptions(save->options);
                    bytes = gh2::write(*save);
                }
                if (bytes.empty() || bytes.size() > kBufferSize)
                {
                    std::cerr << "[save] could not load the save" << std::endl;
                    SET_GPR_S32((&saved), 4, kCorrupt);
                }
                else
                {
                    std::memcpy(buffer, bytes.data(), bytes.size());
                    if (s_loaded == Loaded::kCard && s_fresh)
                        storeCardSave(*save);
                    if (const std::string to = exportPath(); !to.empty())
                    {
                        runtime->callGuestFunction(rdram, ctx, s_addresses->setupMcIcon, {});
                        writeCard(rdram, *save, to);
                    }
                }
            }
            *ctx = saved;
        }
    }

    namespace
    {
        const char *const kDifficulties[gh2::kDifficulties] = {"easy", "medium", "hard", "expert"};
        // Each "song.<name>" in a section whose state has a word starting
        // `start` (gh2_text.h): "unlocked", or "stars=", which a song has
        // once it is finished.
        void songsWith(const Section &section, const std::string &start, std::set<std::string> &out)
        {
            for (const auto &[key, value] : section.values)
            {
                if (key.rfind("song.", 0) != 0)
                    continue;
                std::istringstream words(value);
                for (std::string word; words >> word;)
                    if (word.rfind(start, 0) == 0)
                        out.insert(key.substr(5, key.find('#') == std::string::npos ? std::string::npos : key.find('#') - 5));
            }
        }
    }

    std::array<std::set<std::string>, 4> passedSongs(const std::string &game, int slot)
    {
        std::array<std::set<std::string>, 4> passed;
        for (int d = 0; d < gh2::kDifficulties; ++d)
            if (const Section *section = bandSection(slot, game, kDifficulties[d]))
                songsWith(*section, "stars=", passed[static_cast<size_t>(d)]);
        return passed;
    }

    std::array<std::set<std::string>, 4> fullComboSongs(const std::string &game, int slot)
    {
        std::array<std::set<std::string>, 4> found;
        for (int d = 0; d < gh2::kDifficulties; ++d)
            for (const Section *section :
                 {bandSection(slot, game, kDifficulties[d]), quickplaySection(game, kDifficulties[d])})
                if (section)
                    for (const auto &[key, value] : section->values)
                        if (key.rfind("fc.", 0) == 0)
                            found[static_cast<size_t>(d)].insert(key.substr(3));
        return found;
    }

    void keepFullCombo(int slot, int difficulty, const std::string &song)
    {
        if (slot < 0 || slot >= gh2::kProfiles || difficulty < 0 || difficulty >= gh2::kDifficulties)
            return;
        s_store.section("band " + std::to_string(slot + 1) + " " + s_game + " " + kDifficulties[difficulty])
            .set("fc." + song, "1");
    }

    void keepQuickplayFullCombo(int difficulty, const std::string &song)
    {
        // Named songs (save/results.h) keep theirs in [best], by chart.
        if (difficulty < 0 || difficulty >= gh2::kDifficulties || isNamed(song))
            return;
        s_store.section("quickplay " + gameOf(song) + " " + kDifficulties[difficulty]).set("fc." + song, "1");
    }

    bool hasFullCombo(const std::string &song, int difficulty)
    {
        if (difficulty < 0 || difficulty >= gh2::kDifficulties)
            return false;
        const char *const name = kDifficulties[difficulty];
        if (isNamed(song))
            return anyFullCombo(song, name);
        const std::string game = gameOf(song), key = "fc." + song;
        if (const Section *section = quickplaySection(game, name); section && section->get(key))
            return true;
        for (int slot = 0; slot < gh2::kProfiles; ++slot)
            if (const Section *section = bandSection(slot, game, name); section && section->get(key))
                return true;
        return false;
    }

    std::set<std::string> unlockedSongs(const std::string &game)
    {
        std::set<std::string> unlocked;
        for (int slot = 0; slot < gh2::kProfiles; ++slot)
            for (const char *difficulty : kDifficulties)
                if (const Section *section = bandSection(slot, game, difficulty))
                    songsWith(*section, "unlocked", unlocked);
        return unlocked;
    }

    bool unlockedItem(const std::string &game, const std::string &item)
    {
        for (const Section &section : s_store.sections)
        {
            // [band N <game>] and [band N <game> <difficulty>].
            std::istringstream name(section.name);
            std::string band, slot, named;
            if (!(name >> band >> slot >> named) || band != "band" || named != game)
                continue;
            for (const auto &[key, value] : section.values)
            {
                // "<type>.<item>", "#2" on for one listed twice.
                const size_t dot = key.find('.');
                if (dot == std::string::npos || key.substr(dot + 1, key.find('#') - dot - 1) != item)
                    continue;
                std::istringstream words(value);
                for (std::string word; words >> word;)
                    if (word == "unlocked")
                        return true;
            }
        }
        return false;
    }

    void leaveGame(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        if (!s_fresh)
            return;
        // Nothing with all access on, which no save holds either.
        if (const std::optional<gh2::Save> save = saveCampaign(rdram, ctx, runtime))
        {
            keepOptions(save->options);
            gh2::toStore(*save, *s_fresh, s_store, games());
        }
    }

    std::string lastGame()
    {
        if (std::string game = state("game", "last"); !game.empty())
            return game;
        // Before the boot's load, the save as it is on disk.
        Store disk;
        const Store &store = s_store.find(kOwnSection) || readFile(path(), disk) != ReadResult::kOk ? s_store : disk;
        const Section *section = store.find(kOwnSection);
        const std::string *game = section ? section->get("campaign") : nullptr;
        return game ? *game : "gh2";
    }

    void keepLastGame(const std::string &game)
    {
        s_store.section(kOwnSection).set("campaign", game);
        keepState("game", "last", game);
    }

    std::string state(const std::string &section, const std::string &key)
    {
        const State &state = readState();
        const auto s = state.find(section);
        if (s == state.end())
            return "";
        const auto k = s->second.find(key);
        return k != s->second.end() ? k->second : "";
    }

    std::map<std::string, std::string> stateSection(const std::string &section)
    {
        const State &state = readState();
        const auto s = state.find(section);
        return s == state.end() ? std::map<std::string, std::string>{} : s->second;
    }

    void keepState(const std::string &section, const std::string &key, const std::string &value)
    {
        std::string &kept = readState()[section][key];
        if (kept == value)
            return;
        kept = value;
        if (s_inMemory)
            return;
        // Of writes waiting, only the last.
        static std::atomic<uint64_t> s_written{0u};
        const uint64_t mine = ++s_written;
        const auto write = [mine, state = *s_state, path = statePath()]
        {
            if (mine != s_written.load())
                return;
            const auto lines = [&](std::ofstream &out)
            {
                for (const auto &[name, keys] : state)
                {
                    out << "[" << name << "]\n";
                    for (const auto &[k, v] : keys)
                        out << k << " = " << v << "\n";
                    out << "\n";
                }
            };
            if (ini::writeReplacing(path, lines))
                std::cerr << "[save] could not write " << path << std::endl;
        };
        // The game at once, as a quit straight after must keep
        // it. The rest off the game thread, as a list scrolled fast
        // changes it every few frames.
        if (section == "game")
            write();
        else
            worker::run(write);
    }

    std::string gameOfSong(const std::string &song)
    {
        return gameOf(song);
    }

    // The disk's taken once where no save has been loaded yet, so a best
    // kept before the load adds to it.
    const Section *keptSection(const std::string &name)
    {
        static std::set<std::string> s_read;
        if (s_read.insert(name).second && s_loaded == Loaded::kNothing && !s_store.find(name))
        {
            Store disk;
            if (readFile(path(), disk) == ReadResult::kOk)
                if (const Section *section = disk.find(name))
                    s_store.sections.push_back(*section);
        }
        return s_store.find(name);
    }

    void keepSection(const std::string &name, const std::function<void(Section &)> &change)
    {
        keptSection(name);
        change(s_store.section(name));
        // Into the save on disk as it is there, its careers as the game last
        // saved them.
        Store disk;
        if (s_inMemory || readFile(path(), disk) != ReadResult::kOk)
            return;
        change(disk.section(name));
        if (!writeFile(path(), disk))
            std::cerr << "[save] could not write " << path() << std::endl;
    }

    void dropSections(const std::string &prefix)
    {
        const auto mine = [&](const std::string &name) { return name.starts_with(prefix); };
        s_store.removeIf(mine);
        Store disk;
        if (s_inMemory || readFile(path(), disk) != ReadResult::kOk)
            return;
        disk.removeIf(mine);
        if (!writeFile(path(), disk))
            std::cerr << "[save] could not write " << path() << std::endl;
    }

    std::optional<Best> keptBest(const std::string &key, std::optional<int> profile, const std::string &mode)
    {
        const Section *section = profile ? keptSection(bestSection(profile, mode)) : nullptr;
        const std::string *best = section ? section->get(key) : nullptr;
        return best ? parseBest(*best) : std::nullopt;
    }

    bool anyFullCombo(const std::string &song, const std::string &difficulty)
    {
        for (const std::string &played : {playedKey(song, difficulty), playedKey(song, difficulty, "guitar", "gamepad")})
            for (int profile = 0; profile < kProfiles; ++profile)
                if (const auto best = keptBest(played, profile); best && best->fullCombo)
                    return true;
        return false;
    }

    void keepBest(const std::string &key, std::optional<int> profile, const Best &best, const std::string &mode)
    {
        if (!profile)
            return;
        // Each the better of its own and the new: the disk's may be behind
        // this run's where a write failed.
        keepSection(bestSection(profile, mode),
                    [&](Section &section)
                    {
                        const std::string *was = section.get(key);
                        const auto old = was ? parseBest(*was) : std::nullopt;
                        section.set("version", std::to_string(kBestVersion));
                        section.set(key, bestText(old ? better(*old, best) : best));
                    });
    }

    void enterGame(const std::string &game, uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        s_game = game;
        keepLastGame(game);
        s_fresh = saveCampaign(rdram, ctx, runtime);
        if (!s_fresh)
        {
            std::cerr << "[save] no fresh " << game << " campaign to measure against" << std::endl;
            return;
        }
        nameDefaults(*s_fresh);
        reloadGame(rdram, ctx, runtime);
    }

    void reloadGame(uint8_t *rdram, R5900Context *ctx, PS2Runtime *runtime)
    {
        // Nothing before the boot's load, which loads under the engine judging.
        if (!s_fresh)
            return;
        gh2::Save save = gh2::fromStore(s_store, *s_fresh, games());
        applyOptions(save.options);
        loadCampaign(rdram, ctx, runtime, save);
    }

    void usePath(const std::string &path)
    {
        s_path = path;
    }

    void keepInMemory()
    {
        s_inMemory = true;
    }

    void importCard(const std::string &path)
    {
        s_importCard = path;
    }

    void exportCard(const std::string &path)
    {
        s_exportCard = path;
    }

    void addScoreSongs(const std::string &game, const std::vector<std::string> &songs,
                       const std::array<std::string, 5> &names)
    {
        for (const std::string &song : songs)
            s_songGames[song] = game;
        s_scoreNames[game] = names;
    }

    void install(PS2Runtime &runtime, const Addresses &addresses)
    {
        s_addresses = &addresses;
        runtime.replaceFunction(addresses.saveData1, saveData1);
        runtime.replaceFunction(addresses.loadData1, loadData1);
        EntryHook<LoadData2Tag>::install(runtime, addresses.loadData2, onLoadData2);
        EntryHook<HighScoreDbTag>::install(runtime, addresses.highScoreDbCtor, onHighScoreDb);
        replaceKeeping(runtime, addresses.campaignDeleteSlot, deleteSlot, s_deleteSlot);
        installResults(runtime, addresses);
    }
}
