add_executable(stratos main.cpp autodrive.cpp search.cpp input_script.cpp host_window.cpp host_audio.cpp presenter.cpp settings_font.cpp settings_menu.cpp snd_tool.cpp widescreen.cpp
    update_launch.cpp
    stratos.rc)  # the icon (stratos.ico, drawn by tools/make_icon.py) and the version block
stratos_target(stratos)
# Ninja does not see the resource compiler's includes: a new version in version.h must rebuild the version block.
set_source_files_properties(stratos.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/version.h;${CMAKE_CURRENT_SOURCE_DIR}/stratos.ico")
# SDL3 (cmake/Sdl3.cmake): the window and gamepads, called from host_window.cpp only.
target_link_libraries(stratos PRIVATE stratos_cd stratos_game stratos_gfx stratos_host SDL3::SDL3-static winmm xaudio2 ole32)
