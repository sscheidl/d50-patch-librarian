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

# Handshake and preview rules. No threads, no transport, no clock.
add_library(d50_protocol STATIC
    protocol/bank_receiver.cpp
    protocol/bank_sender.cpp
    protocol/preview.cpp
    protocol/session.cpp)
target_include_directories(d50_protocol PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(d50_protocol PUBLIC d50_core)

# MIDI jobs on the engine transports. No Qt.
add_library(d50_midi STATIC
    midi/job_controller.cpp
    midi/jobs.cpp
    midi/mailbox.cpp
    midi/transport_factory.cpp)
target_link_libraries(d50_midi
    PUBLIC d50_protocol TaureonMidiEngine::MidiEngine
    PRIVATE TaureonMidiEngine::WinmmTransport)
if(D50_WITH_WMS)
    target_link_libraries(d50_midi PRIVATE TaureonMidiEngine::WmsTransport)
    target_compile_definitions(d50_midi PRIVATE D50_HAS_WMS)
endif()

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

    add_library(d50_ui STATIC
        ui/bank_controller.cpp
        ui/bank_view.cpp
        ui/details_panel.cpp
        ui/diagnostics_panel.cpp
        ui/dialogs.cpp
        ui/main_window.cpp
        ui/midi_controller.cpp
        ui/midi_panel.cpp
        ui/presentation.cpp
        ui/project_panel.cpp
        ui/theme.cpp)
    set_target_properties(d50_ui PROPERTIES AUTOMOC ON)
    target_link_libraries(d50_ui PUBLIC d50_storage d50_midi Qt6::Widgets)

    qt_add_executable(d50_app WIN32 app/main.cpp)
    set_target_properties(d50_app PROPERTIES OUTPUT_NAME D50PatchLibrarian)
    target_link_libraries(d50_app PRIVATE d50_ui)
endif()
