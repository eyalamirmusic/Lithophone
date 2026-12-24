include(CPM)

# The tip of main, pinned (see Findeacp.cmake).
CPMAddPackage(
        NAME EACPModels
        GITHUB_REPOSITORY eyalamirmusic/eacpmodels
        GIT_TAG f2691a2f87312046091bc969085c3f8edc5bbeb1
        EXCLUDE_FROM_ALL YES
        OPTIONS
            "EACP_MODELS_BUILD_RENDER ON"
            "EACP_MODELS_ENABLE_EXAMPLES OFF"
            "EACP_MODELS_ENABLE_TESTS OFF")
