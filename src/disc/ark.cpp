// GH2 resolves an archive path to a part and byte offset in
// Archive::GetFileInfo (0x2ac618), checks blocks with Archive::IsValidBlock
// (0x2ac9e8) and reads sectors with CDRead (0x2ae9c0). Index MAIN.HDR once
// and serve generated files as additional parts after the disc's own.

#include "disc/ark.h"

#include "disc/disc.h"
#include "guest.h"
#include "ps2_runtime.h"
#include "ps2_runtime_macros.h"
#include "runtime/ps2_disc_image.h"

#include <algorithm>
#include <cstring>
#include <iostream>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace gh2::ark
{
    namespace
    {
        // An ark part or one loose file: `length` bytes, read from an
        // offset.
        struct Part
        {
            std::function<size_t(uint64_t offset, uint8_t *dst, size_t size)> read;
            uint64_t length = 0u;
            uint32_t size = 0u; // from the header, what IsValidBlock bounds by
        };

        struct Entry
        {
            uint32_t part;
            uint32_t offset; // in the part
            uint32_t size;
            uint32_t uncompressedSize;
        };

        struct Disc
        {
            std::string serial;
            std::unordered_map<std::string, Entry> files; // dir/name -> entry
            // Files served in place of its own (addMade), each path's in the
            // order added: how each is made, when it is served (always, for
            // one with none), and it once made.
            struct Maker
            {
                std::function<std::optional<Made>()> make;
                std::function<bool()> when;
                bool tried = false;
                std::optional<Entry> made;
            };
            std::unordered_map<std::string, std::vector<Maker>> makers;
            // Its own files changed (addFix): those still to change, by
            // each fix in turn, and those changed.
            std::unordered_map<std::string, std::vector<std::function<void(std::vector<uint8_t> &)>>> fixes;
            std::unordered_map<std::string, Entry> fixed;
        };

        // Paths under `as` are `source`'s on one disc, and nowhere else.
        struct Rename
        {
            std::string as;
            size_t disc;
            std::string source;
        };

        std::vector<Part> s_parts;
        std::vector<Disc> s_discs;
        std::vector<Rename> s_renames;
        std::unordered_map<std::string, Entry> s_loose; // searched before all else
        std::unordered_map<std::string, std::function<std::optional<Made>()>> s_made; // loose once made
        std::vector<std::pair<std::string, std::function<std::optional<Made>(const std::string &)>>> s_makers;
        uint32_t s_blockSizeAddress = 0u;
        struct Layer
        {
            std::unordered_map<std::string, Entry> files;
        };
        std::vector<Layer> s_layers;
        std::optional<size_t> s_front; // the layer searched before the game disc
        std::optional<size_t> s_boot;  // bootFrom's
        std::unordered_set<std::string> s_bootFiles;
        // A path starting `prefix` found as `layer` in front would find it,
        // without the prefix where `strip` (alias's) or as it is (lend's).
        struct Route
        {
            std::string prefix;
            std::optional<size_t> layer;
            bool strip;
        };
        std::vector<Route> s_routes;
        bool s_routing = false; // a route's own find, which takes no route again

        uint32_t word(const std::vector<uint8_t> &data, size_t &at)
        {
            uint32_t value = 0u;
            if (at + 4u <= data.size())
                std::memcpy(&value, data.data() + at, 4u);
            at += 4u;
            return value;
        }

        // MAIN.HDR as Archive::Read (0x2ac8e8) reads it: version 3, the part
        // sizes, ArkHash's string buffer and slot table, then 20-byte
        // entries of byte offset over all parts, name slot, dir slot, size
        // and uncompressed size.
        bool index(DiscImage &image)
        {
            DiscImage::Extent header;
            if (!image.find("GEN/MAIN.HDR", header) || header.isDir)
            {
                std::cerr << "[ark] no GEN/MAIN.HDR" << std::endl;
                return false;
            }
            std::vector<uint8_t> hdr(header.size);
            if (image.readExtent(header, 0u, hdr.data(), hdr.size()) != hdr.size())
            {
                std::cerr << "[ark] short read of MAIN.HDR" << std::endl;
                return false;
            }

            size_t at = 0u;
            const uint32_t version = word(hdr, at);
            if (version != 3u)
            {
                std::cerr << "[ark] MAIN.HDR version " << version << ", not 3" << std::endl;
                return false;
            }
            word(hdr, at); // the part count again, as Archive's +0x00
            const uint32_t partCount = word(hdr, at);
            const uint32_t firstPart = static_cast<uint32_t>(s_parts.size());
            std::vector<uint32_t> partSizes;
            for (uint32_t i = 0u; i < partCount; ++i)
                partSizes.push_back(word(hdr, at));
            for (uint32_t i = 0u; i < partCount; ++i)
            {
                const std::string path = "GEN/MAIN_" + std::to_string(i) + ".ARK";
                DiscImage::Extent file;
                if (!image.find(path, file) || file.isDir)
                {
                    std::cerr << "[ark] no " << path << std::endl;
                    s_parts.resize(firstPart);
                    return false;
                }
                s_parts.push_back({[&image, file](uint64_t offset, uint8_t *dst, size_t size)
                                   { return image.readExtent(file, offset, dst, size); },
                                   file.size, partSizes[i]});
            }

            const uint32_t stringBytes = word(hdr, at);
            const size_t strings = at;
            at += stringBytes;
            const uint32_t slotCount = word(hdr, at);
            std::vector<uint32_t> slots;
            for (uint32_t i = 0u; i < slotCount; ++i)
                slots.push_back(word(hdr, at));
            auto slotString = [&](uint32_t slot) -> std::string
            {
                if (slot >= slots.size() || slots[slot] >= stringBytes)
                    return {};
                const char *s = reinterpret_cast<const char *>(hdr.data() + strings + slots[slot]);
                return std::string(s, strnlen(s, stringBytes - slots[slot]));
            };

            std::unordered_map<std::string, Entry> files;
            const uint32_t entryCount = word(hdr, at);
            for (uint32_t i = 0u; i < entryCount && at + 20u <= hdr.size(); ++i)
            {
                uint32_t offset = word(hdr, at);
                const uint32_t name = word(hdr, at);
                const uint32_t dir = word(hdr, at);
                const uint32_t size = word(hdr, at);
                const uint32_t uncompressedSize = word(hdr, at);
                // The part holding the offset, as GetFileInfo walks it.
                uint32_t part = 0u;
                while (part + 1u < partCount && offset >= partSizes[part])
                    offset -= partSizes[part++];
                files[slotString(dir) + "/" + slotString(name)] = {firstPart + part, offset, size, uncompressedSize};
            }
            const std::string serial = disc::serial(image);
            std::cerr << "[ark] game disc (" << serial << "): " << files.size() << " files in " << partCount
                      << " part" << (partCount == 1u ? "" : "s") << std::endl;
            s_discs.push_back({serial, std::move(files)});
            return true;
        }

        // FileGetPath (0x2a34e8) and FileGetName (0x2a3698): split at the
        // last '/', or the last '\' when there is none. No separator is
        // dir ".", and a separator first or after ':' stays in the dir.
        std::string key(const char *path)
        {
            const char *slash = std::strrchr(path, '/');
            if (!slash)
                slash = std::strrchr(path, '\\');
            if (!slash)
                return std::string(".") + "/" + path;
            const bool keep = slash == path || slash[-1] == ':';
            return std::string(path, slash + (keep ? 1 : 0)) + "/" + (slash + 1);
        }

        // Parts are added on the game thread as files are made, while
        // another thread may be reading a disc's own (readFile).
        std::mutex s_partsMutex;

        Entry addPart(Part part)
        {
            const std::lock_guard lock(s_partsMutex);
            const Entry entry{static_cast<uint32_t>(s_parts.size()), 0u, part.size, 0u};
            s_parts.push_back(std::move(part));
            return entry;
        }

        // Bytes held for as long as the game may read them.
        Entry addBytes(std::vector<uint8_t> bytes)
        {
            auto held = std::make_shared<const std::vector<uint8_t>>(std::move(bytes));
            const uint32_t size = static_cast<uint32_t>(held->size());
            return addPart({[held](uint64_t offset, uint8_t *dst, size_t want)
                            {
                                const size_t n = offset < held->size()
                                                     ? std::min<size_t>(want, held->size() - offset)
                                                     : 0u;
                                std::memcpy(dst, held->data() + offset, n);
                                return n;
                            },
                            size, size});
        }

        std::optional<std::vector<uint8_t>> read(const Entry *entry, size_t most = SIZE_MAX);

        // A disc's own file, changed now if it is still to be.
        const Entry *ownOn(Disc &disc, const std::string &name)
        {
            const auto own = disc.files.find(name);
            if (own == disc.files.end())
                return nullptr;
            if (const auto fix = disc.fixes.find(name); fix != disc.fixes.end())
            {
                const auto changes = std::move(fix->second);
                disc.fixes.erase(fix);
                // A fix added once the file was read and changed goes on top
                // of those changes.
                const auto before = disc.fixed.find(name);
                if (auto bytes = read(before != disc.fixed.end() ? &before->second : &own->second))
                {
                    for (const auto &change : changes)
                        change(*bytes);
                    disc.fixed[name] = addBytes(std::move(*bytes));
                }
            }
            const auto fixed = disc.fixed.find(name);
            return fixed != disc.fixed.end() ? &fixed->second : &own->second;
        }

        // A disc's file as the game gets it: the one made in its place by
        // the last added maker that is served now, made now if it is still
        // to be, else its own.
        const Entry *findOn(Disc &disc, const std::string &name)
        {
            const Entry *own = ownOn(disc, name);
            if (!own)
                return nullptr;
            const auto makers = disc.makers.find(name);
            if (makers == disc.makers.end())
                return own;
            for (auto maker = makers->second.rbegin(); maker != makers->second.rend(); ++maker)
            {
                if (maker->when && !maker->when())
                    continue;
                if (!maker->tried)
                {
                    maker->tried = true;
                    if (auto file = maker->make())
                    {
                        const uint32_t size = file->size;
                        maker->made = addPart({std::move(file->read), size, size});
                    }
                }
                if (maker->made)
                    return &*maker->made;
            }
            return own;
        }

        const Entry *findIn(const Layer &layer, const std::string &name)
        {
            if (const auto it = layer.files.find(name); it != layer.files.end())
                return &it->second;
            return nullptr;
        }

        const Entry *find(const std::string &name);

        // The first route `name` starts with, found as that route has it.
        const Entry *routed(const std::string &name)
        {
            if (s_routing)
                return nullptr;
            for (const Route &route : s_routes)
            {
                if (name.compare(0u, route.prefix.size(), route.prefix) != 0)
                    continue;
                const auto front = s_front;
                s_front = route.layer;
                s_routing = true;
                const Entry *entry = find(route.strip ? name.substr(route.prefix.size()) : name);
                s_routing = false;
                s_front = front;
                return entry;
            }
            return nullptr;
        }

        // Loose files first, made ones as they are asked for, then the routes,
        // then the boot's own, then renames, then the layer in front if one
        // is, then each disc in turn. A file made in place of a disc's own is
        // found wherever that disc's is.
        const Entry *find(const std::string &name)
        {
            const auto loose = s_loose.find(name);
            if (loose != s_loose.end())
                return &loose->second;
            if (const auto made = s_made.find(name); made != s_made.end())
            {
                auto file = made->second();
                s_made.erase(made);
                if (file)
                {
                    const uint32_t size = file->size;
                    return &(s_loose[name] = addPart({std::move(file->read), size, size}));
                }
            }
            for (const auto &[prefix, make] : s_makers)
                if (name.compare(0u, prefix.size(), prefix) == 0)
                    if (auto file = make(name))
                    {
                        const uint32_t size = file->size;
                        return &(s_loose[name] = addPart({std::move(file->read), size, size}));
                    }
            if (const Entry *entry = routed(name))
                return entry;
            if (s_boot && s_bootFiles.count(name) != 0u)
                if (const Entry *entry = findIn(s_layers[*s_boot], name))
                    return entry;
            for (const Rename &rename : s_renames)
            {
                if (name.compare(0u, rename.as.size(), rename.as) != 0)
                    continue;
                return findOn(s_discs[rename.disc], rename.source + name.substr(rename.as.size()));
            }
            if (s_front)
                if (const Entry *entry = findIn(s_layers[*s_front], name))
                    return entry;
            for (Disc &disc : s_discs)
                if (const Entry *entry = findOn(disc, name))
                    return entry;
            return nullptr;
        }

        // Archive::GetFileInfo(this, path, &part, &offset, &size,
        // &uncompressedSize), true when found.
        void getFileInfo(uint8_t *rdram, R5900Context *ctx, PS2Runtime *)
        {
            const uint32_t path = GPR_U32(ctx, 5);
            const Entry *found = nullptr;
            if (path != 0u)
            {
                const std::string name = key(reinterpret_cast<const char *>(getMemPtr(rdram, path)));
                found = find(name);
                // Retail asks only for files it has, so a miss is news.
                static std::unordered_set<std::string> s_missed;
                if (!found && s_missed.insert(name).second)
                    std::cerr << "[ark] no file " << name << std::endl;
            }
            const Entry entry = found ? *found : Entry{};
            store<uint32_t>(rdram, GPR_U32(ctx, 6), entry.part);
            store<uint32_t>(rdram, GPR_U32(ctx, 7), entry.offset);
            store<uint32_t>(rdram, GPR_U32(ctx, 8), entry.size);
            store<uint32_t>(rdram, GPR_U32(ctx, 9), entry.uncompressedSize);
            SET_GPR_U32(ctx, 2, found ? 1u : 0u);
            ctx->pc = GPR_U32(ctx, 31);
        }

        // Archive::IsValidBlock(this, part, block): block within the part.
        void isValidBlock(uint8_t *rdram, R5900Context *ctx, PS2Runtime *)
        {
            const int32_t part = static_cast<int32_t>(GPR_U32(ctx, 5));
            const int32_t block = static_cast<int32_t>(GPR_U32(ctx, 6));
            bool valid = false;
            if (part >= 0 && static_cast<size_t>(part) < s_parts.size() && block >= 0)
            {
                const uint32_t blockSize = load<uint32_t>(rdram, s_blockSizeAddress);
                valid = blockSize != 0u &&
                        static_cast<uint32_t>(block) <= (s_parts[part].size - 1u) / blockSize;
            }
            SET_GPR_U32(ctx, 2, valid ? 1u : 0u);
            ctx->pc = GPR_U32(ctx, 31);
        }

        // CDRead(part, sector, count, buffer), sectors within the part. The
        // read finishes before returning, as the runtime's sceCdRead does,
        // so CDReadDone (sceCdSync) finds it done. Returns true on failure.
        void cdRead(uint8_t *rdram, R5900Context *ctx, PS2Runtime *)
        {
            const uint32_t part = GPR_U32(ctx, 4);
            const uint64_t offset = static_cast<uint64_t>(GPR_U32(ctx, 5)) * DiscImage::kSectorSize;
            const size_t bytes = static_cast<size_t>(GPR_U32(ctx, 6)) * DiscImage::kSectorSize;
            bool failed = true;
            if (part < s_parts.size() && offset < s_parts[part].length)
            {
                const Part &p = s_parts[part];
                // The last block runs past the part's end; the disc beyond
                // it is never used, so only the file's bytes are read.
                const size_t want = std::min<uint64_t>(bytes, p.length - offset);
                failed = p.read(offset, getMemPtr(rdram, GPR_U32(ctx, 7)), want) != want;
            }
            if (failed)
                std::cerr << "[ark] read failed: part " << part << " sector " << GPR_U32(ctx, 5) << std::endl;
            SET_GPR_U32(ctx, 2, failed ? 1u : 0u);
            ctx->pc = GPR_U32(ctx, 31);
        }
    }

    void addFile(const std::string &path, std::vector<uint8_t> bytes)
    {
        s_loose[key(path.c_str())] = addBytes(std::move(bytes));
    }

    size_t addLayer()
    {
        s_layers.emplace_back();
        return s_layers.size() - 1u;
    }

    void addFile(size_t layer, const std::string &path, std::vector<uint8_t> bytes)
    {
        s_layers[layer].files[key(path.c_str())] = addBytes(std::move(bytes));
    }

    Made held(std::vector<uint8_t> bytes)
    {
        const auto file = std::make_shared<const std::vector<uint8_t>>(std::move(bytes));
        return {static_cast<uint32_t>(file->size()), [file](uint64_t offset, uint8_t *dst, size_t want)
                {
                    const size_t n = offset < file->size() ? std::min<size_t>(want, file->size() - offset) : 0u;
                    std::memcpy(dst, file->data() + offset, n);
                    return n;
                }};
    }

    void addMade(const std::string &path, std::function<std::optional<Made>()> make)
    {
        s_made[key(path.c_str())] = std::move(make);
    }

    void addMaker(const std::string &prefix, std::function<std::optional<Made>(const std::string &path)> make)
    {
        s_makers.emplace_back(prefix, std::move(make));
    }

    void addMade(size_t disc, const std::string &path, std::function<std::optional<Made>()> make,
                 std::function<bool()> when)
    {
        if (disc >= s_discs.size())
            return;
        s_discs[disc].makers[key(path.c_str())].push_back({std::move(make), std::move(when)});
    }

    void addFix(size_t disc, const std::string &path, std::function<void(std::vector<uint8_t> &)> fix)
    {
        if (disc < s_discs.size())
            s_discs[disc].fixes[key(path.c_str())].push_back(std::move(fix));
    }

    std::vector<std::string> paths(size_t disc, const std::string &prefix)
    {
        std::vector<std::string> out;
        if (disc < s_discs.size())
            for (const auto &[name, entry] : s_discs[disc].files)
                if (name.compare(0u, prefix.size(), prefix) == 0)
                    out.push_back(name);
        std::sort(out.begin(), out.end());
        return out;
    }

    size_t discs()
    {
        return s_discs.size();
    }

    namespace
    {
        std::optional<std::vector<uint8_t>> read(const Entry *entry, size_t most)
        {
            if (!entry)
                return std::nullopt;
            std::vector<uint8_t> bytes(std::min<size_t>(entry->size, most));
            std::unique_lock lock(s_partsMutex);
            const auto from = s_parts[entry->part].read;
            lock.unlock();
            if (from(entry->offset, bytes.data(), bytes.size()) != bytes.size())
                return std::nullopt;
            return bytes;
        }

        // A file read in place as it is asked for.
        std::optional<Made> openEntry(const Entry *entry)
        {
            if (!entry)
                return std::nullopt;
            const Entry at = *entry;
            // Its own copy: the audio worker reads this while the game thread
            // may be adding parts.
            std::unique_lock lock(s_partsMutex);
            auto from = s_parts[at.part].read;
            lock.unlock();
            return Made{at.size, [at, from = std::move(from)](uint64_t offset, uint8_t *dst, size_t want)
                        {
                            if (offset >= at.size)
                                return size_t{0};
                            return from(at.offset + offset, dst, std::min<uint64_t>(want, at.size - offset));
                        }};
        }
    }

    std::optional<std::vector<uint8_t>> readFile(const std::string &path)
    {
        return read(find(key(path.c_str())));
    }

    std::optional<std::vector<uint8_t>> readStart(const std::string &path, size_t most)
    {
        return read(find(key(path.c_str())), most);
    }

    std::optional<Made> open(const std::string &path)
    {
        return openEntry(find(key(path.c_str())));
    }

    std::optional<std::vector<uint8_t>> readFile(size_t disc, const std::string &path)
    {
        if (disc >= s_discs.size())
            return std::nullopt;
        return read(ownOn(s_discs[disc], key(path.c_str())));
    }

    std::optional<std::vector<uint8_t>> readOwn(size_t disc, const std::string &path)
    {
        if (disc >= s_discs.size())
            return std::nullopt;
        const auto own = s_discs[disc].files.find(key(path.c_str()));
        return own != s_discs[disc].files.end() ? read(&own->second) : std::nullopt;
    }

    std::optional<size_t> discWithSerial(const std::string &serial)
    {
        for (size_t i = 0u; i < s_discs.size(); ++i)
        {
            if (s_discs[i].serial == serial)
                return i;
        }
        return std::nullopt;
    }

    const std::string &serial(size_t disc) { return s_discs[disc].serial; }

    void front(std::optional<size_t> layer) { s_front = layer; }

    void alias(const std::string &as, std::optional<size_t> layer)
    {
        s_routes.push_back({key(as.c_str()), layer, true});
    }

    void lend(const std::string &prefix, std::optional<size_t> layer)
    {
        unlend(prefix);
        s_routes.push_back({key(prefix.c_str()), layer, false});
    }

    void unlend(const std::string &prefix)
    {
        const std::string name = key(prefix.c_str());
        std::erase_if(s_routes, [&](const Route &route) { return !route.strip && route.prefix == name; });
    }

    void bootFrom(std::optional<size_t> layer, const std::vector<std::string> &paths)
    {
        s_boot = layer;
        s_bootFiles.clear();
        for (const std::string &path : paths)
            s_bootFiles.insert(key(path.c_str()));
    }

    std::optional<std::vector<uint8_t>> readFront(std::optional<size_t> layer, const std::string &path)
    {
        const std::string name = key(path.c_str());
        if (layer)
            if (const Entry *entry = findIn(s_layers[*layer], name))
                return read(entry);
        return readFile(0u, path);
    }

    std::optional<std::pair<uint32_t, uint32_t>> origin(const std::string &path)
    {
        const Entry *entry = find(key(path.c_str()));
        return entry ? std::optional(std::pair(entry->part, entry->offset)) : std::nullopt;
    }

    void rename(const std::string &as, size_t disc, const std::string &source)
    {
        s_renames.push_back({as, disc, source});
    }

    void install(PS2Runtime &runtime, const Addresses &addresses)
    {
        // Without a disc the game reads GEN/ beside the ELF, and its own
        // archive code stays.
        DiscImage *game = ps2ConfiguredDisc();
        if (!game || !index(*game))
            return;

        s_blockSizeAddress = addresses.arkBlockSize;
        runtime.replaceFunction(addresses.archiveGetFileInfo, getFileInfo);
        runtime.replaceFunction(addresses.archiveIsValidBlock, isValidBlock);
        runtime.replaceFunction(addresses.cdRead, cdRead);
    }
}
