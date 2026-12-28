#include "content/card.h"

#include "disc/ark.h"
#include "formats/dtb.h"

namespace gh2::content
{
    namespace
    {
        // `key`'s value in a (key value...) array.
        const dtb::Node *value(const dtb::Node &array, const std::string &key, size_t at = 1)
        {
            const dtb::Node *found = dtb::find(array, key);
            return found && found->nodes.size() > at ? &found->nodes[at] : nullptr;
        }
    }

    std::optional<std::vector<uint8_t>> cardIcon(size_t disc)
    {
        const dtb::Files files = [disc](const std::string &path) { return ark::readFile(disc, path); };
        dtb::Macros macros;
        const auto mc = dtb::read("config/mc.dta", macros, files);
        const dtb::Node *icon = mc ? dtb::find(*mc, "ps2_icon") : nullptr;
        const dtb::Node *file = icon ? value(*icon, "file") : nullptr;
        const auto bytes = file ? ark::readFile(disc, "mc/" + file->text) : std::nullopt;
        return bytes ? std::optional(std::vector<uint8_t>(bytes->begin(), bytes->end())) : std::nullopt;
    }
}
