# The web preset's toolchain: Emscripten's own, from $EMSDK (an emsdk
# install), else $EMSCRIPTEN_ROOT, else the emcc on PATH (Homebrew's is a
# wrapper in bin, the real one in the libexec beside it).

set(litho_emscripten "")

if (DEFINED ENV{EMSDK} AND EXISTS "$ENV{EMSDK}/upstream/emscripten")
    set(litho_emscripten "$ENV{EMSDK}/upstream/emscripten")
elseif (DEFINED ENV{EMSCRIPTEN_ROOT})
    set(litho_emscripten "$ENV{EMSCRIPTEN_ROOT}")
else ()
    find_program(litho_emcc emcc)

    if (litho_emcc)
        file(REAL_PATH "${litho_emcc}" litho_emcc_path)
        get_filename_component(litho_emscripten "${litho_emcc_path}" DIRECTORY)

        if (EXISTS "${litho_emscripten}/../libexec/cmake")
            get_filename_component(litho_emscripten
                    "${litho_emscripten}/../libexec" ABSOLUTE)
        endif ()
    endif ()
endif ()

file(TO_CMAKE_PATH "${litho_emscripten}" litho_emscripten)
set(litho_emscripten_toolchain
        "${litho_emscripten}/cmake/Modules/Platform/Emscripten.cmake")

if (NOT EXISTS "${litho_emscripten_toolchain}")
    message(FATAL_ERROR "No Emscripten found: install it (brew install emscripten, "
            "or emsdk and source emsdk_env.sh), or set EMSCRIPTEN_ROOT to the "
            "directory holding emcc.")
endif ()

include("${litho_emscripten_toolchain}")
