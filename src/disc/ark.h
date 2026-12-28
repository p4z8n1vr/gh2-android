#pragma once

#include "addresses.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <utility>
#include <string>
#include <vector>

class PS2Runtime;

namespace gh2::ark
{
    // A file served at `path`, ahead of every disc: a loose mod file, or
    // one built at startup.
    void addFile(const std::string &path, std::vector<uint8_t> bytes);

    // A file served at `path` ahead of every disc, made when the game first
    // asks for it: its size, and a reader of its bytes from an offset that
    // returns how many it gave. None if it cannot be made.
    struct Made
    {
        uint32_t size = 0u;
        std::function<size_t(uint64_t offset, uint8_t *dst, size_t size)> read;
    };
    void addMade(const std::string &path, std::function<std::optional<Made>()> make);
    // One that is those bytes, kept for as long as it is read.
    Made held(std::vector<uint8_t> bytes);
    // Each file under `prefix` the same way, `make` given its path, for
    // files too many to add one by one: none where it has nothing there,
    // looked for again the next time.
    void addMaker(const std::string &prefix, std::function<std::optional<Made>(const std::string &path)> make);

    // A file served in place of that disc's own copy of `path`, wherever its
    // copy would be (as a rename's source, under a layer over it, or in the
    // disc's turn) and nowhere else, made when the game first asks for it.
    // None leaves the disc's own. With `when`, it is served only while that
    // holds, asked each time the file is looked for, and made the first time
    // it does. Of several for one path, the last added that is served and
    // makes one wins. Once install has run.
    void addMade(size_t disc, const std::string &path, std::function<std::optional<Made>()> make,
                 std::function<bool()> when = {});

    // That disc's own `path` changed by `fix` the first time it is read,
    // after any fix added before it, wherever it is: as the game gets it when
    // nothing is made in its place, and through readFile(disc, path), so
    // what is made in its place starts from the changed bytes. Once install
    // has run.
    void addFix(size_t disc, const std::string &path, std::function<void(std::vector<uint8_t> &)> fix);

    // That disc's archive paths starting `prefix`, in order, once install
    // has run.
    std::vector<std::string> paths(size_t disc, const std::string &prefix);
    // How many discs are indexed, the game disc first, once install has run.
    size_t discs();
    // That disc's serial, as discWithSerial takes it.
    const std::string &serial(size_t disc);

    // A file's bytes as the game would get them, from wherever it lives.
    std::optional<std::vector<uint8_t>> readFile(const std::string &path);
    // Its first `most` bytes at most: a stream's header.
    std::optional<std::vector<uint8_t>> readStart(const std::string &path, size_t most);

    // A file's bytes from that disc's archive alone.
    std::optional<std::vector<uint8_t>> readFile(size_t disc, const std::string &path);
    // Its bytes as that disc has them, no fix applied: for another thread
    // than the game's, once install has run.
    std::optional<std::vector<uint8_t>> readOwn(size_t disc, const std::string &path);

    // The indexed GH2 disc if its boot executable matches the serial.
    std::optional<size_t> discWithSerial(const std::string &serial);

    // Resolve paths under `as` relative to `source` in the archive.
    void rename(const std::string &as, size_t disc, const std::string &source);

    // Generated files served ahead of the archive while this layer is active.
    size_t addLayer();
    void addFile(size_t layer, const std::string &path, std::vector<uint8_t> bytes);
    void front(std::optional<size_t> layer);
    // A path starting `as` is the rest of it as it is found with that layer
    // in front, or with none: one game's file whichever game is played
    // ("ghc/gh2/ui/sel_character.milo" is GH2's own).
    void alias(const std::string &as, std::optional<size_t> layer);
    // Until unlent, a path starting `prefix` is found as it is with that
    // layer in front, or with none: another game's venue for one song.
    void lend(const std::string &prefix, std::optional<size_t> layer);
    void unlend(const std::string &prefix);
    // Until cleared (no layer), these files are that layer's, where it has
    // them, ahead of every disc and the layer in front: a boot's own scenes,
    // the logos and the card check's, shown as the game the boot will open
    // as before its campaign is switched to (content/campaigns.cpp).
    void bootFrom(std::optional<size_t> layer, const std::vector<std::string> &paths);

    // Read from the selected layer, falling back to the game disc.
    std::optional<std::vector<uint8_t>> readFront(std::optional<size_t> layer, const std::string &path);

    // A file as the game would get it, read in place as it is asked for.
    std::optional<Made> open(const std::string &path);

    // Where a file's bytes live, its part and offset there, as it is found
    // now: one disc's copy differs from another's.
    std::optional<std::pair<uint32_t, uint32_t>> origin(const std::string &path);

    void install(PS2Runtime &runtime, const Addresses &addresses);
}
