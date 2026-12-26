#include "build_info.h"

namespace gh2::build
{
    const char *const kVersion = GHC_VERSION;

    std::string shownVersion()
    {
        return kVersion;
    }
}
