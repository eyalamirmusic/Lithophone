file(GLOB_RECURSE sources CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h")

eacp_add_app(Lithophone ${sources}
        BUNDLE_ID com.eyalamir.lithophone
        DISPLAY_NAME "Lithophone"
        ICON Resources/AppIcon.png
        DESCRIPTION "Make a sound, wake the sun.")

eacp_add_plist_entries(Lithophone
        LSApplicationCategoryType public.app-category.games)

target_include_directories(Lithophone PRIVATE Source)

target_link_libraries(Lithophone PRIVATE
        litho_Core
        litho_Game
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

set_target_properties(Lithophone PROPERTIES MACOSX_BUNDLE TRUE)

eacp_set_gui_subsystem(Lithophone)
set_default_target_setting(Lithophone)
