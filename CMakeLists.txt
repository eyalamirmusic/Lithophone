cmake_minimum_required(VERSION 3.31)

project(Lithophone VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

if (APPLE)
    enable_language(OBJCXX)
    set(CMAKE_XCODE_ATTRIBUTE_CLANG_LINK_OBJC_RUNTIME NO)
endif ()

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/CMake")

option(LITHOPHONE_LTO "Link-time optimisation in Release; links take much longer" OFF)

# eacp turns LTO on per target; empty flags make that a no-op.
macro(litho_apply_lto_choice)
    if (NOT LITHOPHONE_LTO)
        foreach (lang C CXX OBJC OBJCXX)
            set(CMAKE_${lang}_COMPILE_OPTIONS_IPO "")
        endforeach ()
    endif ()
endmacro()

litho_apply_lto_choice()

# eacp first, so MakeASound and EACPModels share this one copy.
find_package(eacp REQUIRED)
find_package(MakeASound REQUIRED)
find_package(EACPModels REQUIRED)
find_package(NanoTest REQUIRED)

eacp_default_setup()
litho_apply_lto_choice()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

include(LithoTargets)

add_subdirectory(Lib)
add_subdirectory(Apps)

enable_testing()
add_subdirectory(Tests)
