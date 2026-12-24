litho_add_module(litho_Core eacp-core)
litho_add_module(litho_Kit litho_Core eacp-models)
litho_add_module(litho_Audio litho_Core MakeASound::Devices)
litho_add_module(litho_Music litho_Core)
find_package(Jolt REQUIRED)
litho_add_module(litho_Physics litho_Core Jolt)
litho_add_module(litho_Camera litho_Core)
litho_add_module(litho_Game litho_Core)
litho_add_module(litho_Touch litho_Core)
litho_add_module(litho_Anim litho_Core eacp-models)
litho_add_module(litho_World litho_Core litho_Kit eacp-models)
litho_add_module(litho_Stones litho_Core litho_Kit eacp-models)
litho_add_module(litho_Flora litho_Core litho_Kit eacp-models)
litho_add_module(litho_Character litho_Core litho_Kit litho_Anim eacp-models)
litho_add_module(litho_Render
        litho_Core eacp-models-render eacp-models-blocks eacp-gpu)
litho_add_module(litho_Look
        litho_Core eacp-models-render eacp-models-blocks eacp-gpu)
litho_add_module(litho_FX
        litho_Core eacp-models-render eacp-models-blocks eacp-gpu)
litho_add_module(litho_Particles
        litho_Core eacp-models-render eacp-models-blocks eacp-gpu)
litho_add_module(litho_HUD litho_Core eacp-gpu eacp-text eacp-graphics)

# A browser has no fonts of the system's to offer a program.
if (EMSCRIPTEN)
    res_embed_add(litho_HUD
            FILES litho_HUD/Resources/InterVariable-Subset.ttf
            NAMESPACE LithoFonts
            CATEGORY LithoFonts)
endif ()

if (LITHOPHONE_BUILD_PREVIEWS)
    litho_add_module(litho_Preview litho_Core eacp-models-render eacp-graphics)
    litho_add_previews()
endif ()
