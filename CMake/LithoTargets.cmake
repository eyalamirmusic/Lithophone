set(LITHO_LIB_DIR "${PROJECT_SOURCE_DIR}/Lib")

# litho_add_module(<name> <linked targets>...): the static library <name> from
# every source in Lib/<name>, its Preview/ folder left out.
function(litho_add_module name)
    set(dir "${LITHO_LIB_DIR}/${name}")

    file(GLOB_RECURSE sources CONFIGURE_DEPENDS
            "${dir}/*.cpp" "${dir}/*.mm" "${dir}/*.h")
    list(FILTER sources EXCLUDE REGEX "^${dir}/Preview/")

    add_library(${name} STATIC ${sources})
    target_include_directories(${name} PUBLIC "${LITHO_LIB_DIR}")
    target_link_libraries(${name} PUBLIC ${ARGN})
    set_default_target_setting(${name})
endfunction()

# Gives every module with a Preview/Main.cpp a <name>_preview executable.
function(litho_add_previews)
    file(GLOB mains CONFIGURE_DEPENDS "${LITHO_LIB_DIR}/*/Preview/Main.cpp")

    foreach (main IN LISTS mains)
        cmake_path(GET main PARENT_PATH preview_dir)
        cmake_path(GET preview_dir PARENT_PATH module_dir)
        cmake_path(GET module_dir FILENAME module)

        file(GLOB_RECURSE sources CONFIGURE_DEPENDS
                "${preview_dir}/*.cpp" "${preview_dir}/*.mm" "${preview_dir}/*.h")

        add_executable(${module}_preview ${sources})
        target_link_libraries(${module}_preview PRIVATE ${module} litho_Preview)
        set_default_target_setting(${module}_preview)
    endforeach ()
endfunction()

# litho_add_tests(<Module>): litho_<Module>_tests from Tests/<Module>/.
function(litho_add_tests module)
    file(GLOB_RECURSE sources CONFIGURE_DEPENDS
            "${PROJECT_SOURCE_DIR}/Tests/${module}/*.cpp"
            "${PROJECT_SOURCE_DIR}/Tests/${module}/*.h")

    nano_add_executable(litho_${module}_tests
            SOURCES ${sources}
            TARGETS litho_${module})
endfunction()
