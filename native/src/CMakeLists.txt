# d50_core: codec and validation. No Qt, no MIDI I/O, no file access.
add_library(d50_core STATIC
    d50/bank.cpp
    d50/charset.cpp
    d50/error.cpp
    d50/frames.cpp
    d50/memory_image.cpp
    d50/parameter_spec.cpp
    d50/patch.cpp
    d50/sha256.cpp)
target_include_directories(d50_core PUBLIC "${PROJECT_SOURCE_DIR}/include")
target_compile_features(d50_core PUBLIC cxx_std_20)
target_link_libraries(d50_core
    PUBLIC d50_build_options
    PRIVATE TaureonMidiEngine::MidiEngine)
