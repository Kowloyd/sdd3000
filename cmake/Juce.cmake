# JUCE 8.0.10 and older bundle a VST3 SDK that is not MIT licensed. Do not go below 8.0.11.
if(RACKDELAY_JUCE_PATH)
    add_subdirectory("${RACKDELAY_JUCE_PATH}" JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.7
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()
