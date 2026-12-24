include(CPM)

# The tip of develop, pinned (see Findeacp.cmake).
CPMAddPackage(
        NAME MakeASound
        GITHUB_REPOSITORY eyalamirmusic/MakeASound
        GIT_TAG 4ccdcd2d4c9e11d7f7b75470fb239fb00aa1f46a
        EXCLUDE_FROM_ALL YES
        OPTIONS
            "MAKEASOUND_BUILD_ALL OFF"
            "MAKEASOUND_BUILD_APPS OFF"
            "MAKEASOUND_BUILD_TESTS OFF")
