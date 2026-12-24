#include "FontFamily.h"

#include <ResEmbed/ResEmbed.h>
#include <eacp/Text/Text.h>

namespace Litho::HUD
{
// The embedded face is cut down to printable ASCII. For anything else, and if it
// is refused, eacp has DejaVu Sans.
std::string chosenFamily()
{
    static const auto family = []
    {
        auto file = ResEmbed::get("InterVariable-Subset.ttf", "LithoFonts");
        auto font = eacp::Text::registerMemoryFont(file.data(), (int) file.size());
        return font ? font->family : std::string {"DejaVu Sans"};
    }();

    return family;
}
} // namespace Litho::HUD
