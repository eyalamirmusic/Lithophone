#pragma once

#include "Options.h"

#include <eacp/Graphics/Graphics.h>

// What a desktop and a browser's page do differently. CMake builds one of
// Platform-Native.cpp and Platform-Web.cpp.
namespace Litho::Platform
{
// What the command line starts from.
Options defaultOptions();

Render::Quality deviceQuality();

// Once, on the new window.
void prepareWindow(eacp::Graphics::Window& window, const Options& options);

// Whether Escape ends the program.
bool quitsOnEscape();
} // namespace Litho::Platform
