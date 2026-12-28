#pragma once

// GH2 loads campaign data and UI scripts from the archive layer in front.
// Screen transitions run pending changes at the next UI poll, when no
// script is running. Career mode uses the band's earned unlocks. Outside
// a career, Quickplay can also use the unlock-all setting.
//
// {campaigns active} identifies the current menus, {campaigns live} the
// campaign. The switch command takes a game, destination screen and mode
// (career or menus). See campaigns.dta for the transition screen.

#include "addresses.h"
#include "script.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

class PS2Runtime;

namespace gh2::campaigns
{
    // `game` can be played as itself, with that layer in front.
    void add(const std::string &game, size_t front);
    // The game disc's own campaign with that layer in front of it: files
    // made here over the disc's own.
    void over(size_t layer);

    // The active campaign's game: the career's in one, else gh2.
    const std::string &active();
    // Every campaign's game, gh2 first.
    std::vector<std::string> games();
    // That game's venues, the active game's by default, in its config's
    // order. None for a game with no campaign.
    const std::vector<std::string> &venues(const std::string &game = active());
    // The game whose venue a song plays in: the active one's unless
    // {campaigns venues_from} named another.
    const std::string &venueGame();

    // Whether `game`'s config has `item` (a character, outfit, guitar or
    // finish) and its career has it to use: one a band has bought there, or
    // one its store does not sell, unless it is earned another way (a
    // finish with its guitar, the Battle Axe by winning, the Grim Ripper's
    // guitar with him). False for a game with no campaign.
    bool unlockedIn(const std::string &game, const std::string &item);
    // Whether any game's career has that guitar or finish to use, a guitar
    // under either name where a game has its own for it. None if it is no
    // game's guitar or finish.
    std::optional<bool> guitarUnlocked(const std::string &item);
    // Whether `item` is a finish of another game's than the active one.
    bool lentFinish(const std::string &item);
    // A script that gives the live config's guitars every other game's
    // finishes of them, and whole each guitar it has none of, each once,
    // for the pickers outside a career.
    const std::string &lendFinishes();
    // A script for the finishes named as a guitar is (GH2's scythe, the
    // discs' controller), which the game cannot tell from the guitar: it is
    // unlocked whenever its guitar is. So the config has one only where it
    // is to be picked: outside a career where its own game's career has
    // its guitar (or the unlock-all cheat is on), in a career the active
    // game's. That makes each game's scythe and controller its own finish
    // of one guitar outside a career. After lendFinishes.
    std::string ownFinishes(uint8_t *rdram);
    // `game`'s own outfits, in its config's order.
    std::vector<std::string> outfits(const std::string &game);
    // `game`'s characters, each with its outfits, its first outfit first,
    // in its config's order.
    std::vector<std::pair<std::string, std::vector<std::string>>> characters(const std::string &game);
    // Every game's guitar finishes (no basses, cheat guitars or scythes),
    // each once, in config order.
    struct Finish
    {
        std::string guitar; // the guitar's key in the live config
        std::string finish; // the finish's key
        std::string model;  // its (outfit ...): the model it is drawn as
        int price = 0;      // finishesOf's: guitar plus finish in that game's store, 0 if neither is sold
    };
    std::vector<Finish> finishes();
    // `game`'s own, the same way, cheapest first (config order among a
    // price).
    std::vector<Finish> finishesOf(const std::string &game);
    // `game`'s Grim Ripper's scythe, by its finish's key ("scythe" for none).
    std::string scytheOf(const std::string &game);
    // Whether a song may play in that game's venue outside its career, as
    // {campaigns venue_open}.
    bool venueOpen(const std::string &game, const std::string &venue);
    // In a career, where every pick is its own game's: the game's mode is
    // career, however it got there.
    bool inCareer(uint8_t *rdram);

    void install(PS2Runtime &runtime, const Addresses &addresses);
}
