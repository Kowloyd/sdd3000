# Standalone C++17 library: no JUCE, no platform code, no dependencies.
add_library(rackdelay_dsp STATIC
    src/AnalogFilters.cpp
    src/AnalogInputStage.cpp
    src/ClockDomainBridge.cpp
    src/DelayEngine.cpp
    src/DelayMemory.cpp
    src/ModulationEngine.cpp
    src/OversampledShaper.cpp
    src/SincKernel.cpp)

target_include_directories(rackdelay_dsp PUBLIC include)
target_compile_features(rackdelay_dsp PUBLIC cxx_std_17)
target_link_libraries(rackdelay_dsp PRIVATE rackdelay_warnings)
