#include "FontFamily.h"

#include <eacp/Text/Text.h>

namespace Litho::HUD
{
std::string chosenFamily()
{
    constexpr const char* wanted[] = {"Avenir Next",
                                      "Segoe UI Variable Display",
                                      "Segoe UI",
                                      "Inter",
                                      "Cantarell",
                                      "Noto Sans",
                                      "DejaVu Sans"};

    for (auto name: wanted)
    {
        auto request = eacp::Text::FontRequest {.family = name};

        if (eacp::Text::GlyphRasterizer(request).resolvedFamily() == name)
            return name;
    }

    return wanted[0];
}
} // namespace Litho::HUD
