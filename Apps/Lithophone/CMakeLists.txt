file(GLOB_RECURSE sources CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h")
litho_keep_own_platform(sources)

# Only the web build reads THREADS: it gives MakeASound its AudioWorklet, and
# needs a cross-origin isolated page (docs/app.md).
eacp_add_app(Lithophone ${sources}
        THREADS
        BUNDLE_ID com.eyalamir.lithophone
        DISPLAY_NAME "Lithophone"
        ICON Resources/AppIcon.png
        DESCRIPTION "Make a sound, wake the sun.")

target_include_directories(Lithophone PRIVATE Source)

target_link_libraries(Lithophone PRIVATE
        litho_Core
        litho_Game
        litho_Touch
        litho_Anim
        litho_Character
        litho_World
        litho_Stones
        litho_Flora
        litho_Render
        litho_Look
        litho_Audio
        litho_Music
        litho_Physics
        litho_Camera
        litho_HUD
        litho_FX
        litho_Particles
        eacp-graphics)

if (APPLE)
    eacp_add_plist_entries(Lithophone
            LSApplicationCategoryType public.app-category.games)
    set_target_properties(Lithophone PROPERTIES MACOSX_BUNDLE TRUE)
endif ()

# The generated textures and meshes are hundreds of megabytes while they are
# being made; past 2 GB a page has to be told. eacp lets the memory grow.
# index.html is the game's own page, full window; eacp's Lithophone.html beside
# it also shows what the program prints. isolation.js is index.html's service
# worker, for hosts that cannot send the isolation headers.
if (EMSCRIPTEN)
    target_link_options(Lithophone PRIVATE
            -sSTACK_SIZE=8MB
            -sINITIAL_MEMORY=256MB
            -sMAXIMUM_MEMORY=4GB)

    set(web_files "")

    foreach (name index.html isolation.js)
        set(web_file "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${name}")
        list(APPEND web_files "${web_file}")

        add_custom_command(OUTPUT "${web_file}"
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                    "${CMAKE_CURRENT_SOURCE_DIR}/Web/${name}" "${web_file}"
                DEPENDS "Web/${name}"
                VERBATIM)
    endforeach ()

    add_custom_target(LithophoneWebPage DEPENDS ${web_files})
    add_dependencies(Lithophone LithophoneWebPage)
endif ()

eacp_set_gui_subsystem(Lithophone)
set_default_target_setting(Lithophone)

# As in litho_add_module, and after the defaults, whose -Wextra turns it on.
if (EMSCRIPTEN)
    target_compile_options(Lithophone PRIVATE
            -Wno-missing-designated-field-initializers
            -Wno-c++23-extensions)
endif ()
