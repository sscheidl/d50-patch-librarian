configure_file("${PROJECT_SOURCE_DIR}/cmake/version.hpp.in" "${PROJECT_BINARY_DIR}/generated/d50/version.hpp" @ONLY)

# Codec and validation. No Qt, no MIDI I/O, no file access.
add_library(d50_core STATIC
    d50/bank.cpp
    d50/charset.cpp
    d50/error.cpp
    d50/frames.cpp
    d50/memory_image.cpp
    d50/parameter_spec.cpp
    d50/patch.cpp
    d50/sha256.cpp)
target_include_directories(d50_core PUBLIC
    "${PROJECT_SOURCE_DIR}/include"
    "${PROJECT_BINARY_DIR}/generated")
target_compile_features(d50_core PUBLIC cxx_std_20)
target_link_libraries(d50_core
    PUBLIC d50_build_options
    PRIVATE TaureonMidiEngine::MidiEngine)

# Working bank, editing commands and release rules. No Qt.
add_library(d50_application STATIC
    application/bank_editor.cpp
    application/bank_project.cpp
    application/bank_release.cpp)
target_include_directories(d50_application PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(d50_application PUBLIC d50_core)

if(D50_BUILD_APP)
    find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets)

    # Files and project format.
    add_library(d50_storage STATIC
        storage/file_io.cpp
        storage/project_document.cpp
        storage/project_json.cpp)
    target_compile_definitions(d50_storage PUBLIC
        QT_NO_CAST_FROM_ASCII QT_NO_CAST_TO_ASCII QT_NO_KEYWORDS)
    target_link_libraries(d50_storage PUBLIC d50_application Qt6::Core)
endif()
