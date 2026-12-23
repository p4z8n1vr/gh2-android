// Each pair consists of a file name and whether the launcher should accept it.
#include "disc_image.h"

#include <iostream>
#include <string_view>

int main(int argc, char **argv)
{
    if (argc < 3 || argc % 2 != 1)
        return 2;
    for (int i = 1; i < argc; i += 2)
    {
        const bool expected = std::string_view(argv[i + 1]) == "accept";
        if (gh2::android::matchesBuild(argv[i]) != expected)
        {
            std::cerr << "Unexpected disc validation result for " << argv[i] << '\n';
            return 1;
        }
    }
    std::cout << "ARM64 disc validation passed for " << (argc - 1) / 2 << " inputs\n";
}
