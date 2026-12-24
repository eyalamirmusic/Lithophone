include(CPM)

# Jolt Physics, pinned to a release; provides the target Jolt. Library only: no
# samples, tests, viewer, debug renderer, profiler or GPU compute.
CPMAddPackage(
        NAME JoltPhysics
        GITHUB_REPOSITORY jrouwe/JoltPhysics
        GIT_TAG v5.7.0
        SOURCE_SUBDIR Build
        EXCLUDE_FROM_ALL YES
        SYSTEM YES
        OPTIONS
            "TARGET_UNIT_TESTS OFF"
            "TARGET_HELLO_WORLD OFF"
            "TARGET_PERFORMANCE_TEST OFF"
            "TARGET_SAMPLES OFF"
            "TARGET_VIEWER OFF"
            "ENABLE_INSTALL OFF"
            "ENABLE_ALL_WARNINGS OFF"
            "ENABLE_OBJECT_STREAM OFF"
            "GENERATE_DEBUG_SYMBOLS OFF"
            "OVERRIDE_CXX_FLAGS OFF"
            "INTERPROCEDURAL_OPTIMIZATION OFF"
            "FLOATING_POINT_EXCEPTIONS_ENABLED OFF"
            "DEBUG_RENDERER_IN_DEBUG_AND_RELEASE OFF"
            "PROFILER_IN_DEBUG_AND_RELEASE OFF"
            "CROSS_PLATFORM_DETERMINISTIC ON"
            "USE_WASM_SIMD ON"
            "USE_STATIC_MSVC_RUNTIME_LIBRARY OFF"
            "JPH_USE_DX12 OFF"
            "JPH_USE_VK OFF"
            "JPH_USE_MTL OFF"
            "JPH_USE_CPU_COMPUTE OFF")
