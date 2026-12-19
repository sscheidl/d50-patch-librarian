add_library(d50_test_support STATIC support/test_data.cpp)
target_include_directories(d50_test_support PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(d50_test_support PUBLIC d50_core)
target_compile_definitions(d50_test_support PRIVATE
    D50_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    D50_LEGACY_FIXTURE_DIR="${PROJECT_SOURCE_DIR}/../tests/fixtures")

function(d50_add_test name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;LIBRARIES")
    add_executable(${name} support/test_main.cpp ${arg_SOURCES})
    target_link_libraries(${name} PRIVATE d50_test_support ${arg_LIBRARIES})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

d50_add_test(d50_codec_tests SOURCES core/codec_tests.cpp)
d50_add_test(d50_bank_tests SOURCES core/bank_tests.cpp)
d50_add_test(d50_application_tests SOURCES application/bank_editor_tests.cpp LIBRARIES d50_application)
d50_add_test(d50_protocol_tests SOURCES protocol/protocol_tests.cpp LIBRARIES d50_protocol)
# Only simulated transports; no test creates a real one.
d50_add_test(d50_midi_tests SOURCES midi/midi_tests.cpp support/simulated_midi.cpp LIBRARIES d50_midi)

if(D50_BUILD_APP)
    find_package(Qt6 REQUIRED COMPONENTS Test)

    # No window ever appears: widget tests use Qt's offscreen platform. Qt Test writes its
    # text log only to the debugger on Windows unless console logging is forced.
    function(d50_add_qt_test name)
        cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;LIBRARIES")
        add_executable(${name} ${arg_SOURCES})
        set_target_properties(${name} PROPERTIES AUTOMOC ON)
        target_link_libraries(${name} PRIVATE d50_test_support Qt6::Test ${arg_LIBRARIES})
        add_test(NAME ${name} COMMAND ${name})
        set_tests_properties(${name} PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_FORCE_STDERR_LOGGING=1;QT_QPA_FONTDIR=$ENV{SystemRoot}/Fonts"
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
            TIMEOUT 120)
    endfunction()

    d50_add_qt_test(d50_storage_tests SOURCES storage/storage_tests.cpp LIBRARIES d50_storage)
    d50_add_qt_test(d50_ui_tests SOURCES ui/ui_tests.cpp support/simulated_midi.cpp LIBRARIES d50_ui)

    add_test(NAME d50_app_starts COMMAND d50_app --smoke-test)
    set_tests_properties(d50_app_starts PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
        TIMEOUT 60)
endif()

# Differential test against the released Python 0.4.2 sources.
add_executable(d50_inspect tools/inspect_main.cpp)
target_link_libraries(d50_inspect PRIVATE d50_core)
set(D50_PYTHON_REFERENCE "" CACHE PATH "Python 0.4.2 source tree used by the differential test")
if(D50_PYTHON_REFERENCE)
    find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
    add_test(NAME d50_python_differential
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tools/differential.py"
            --reference "${D50_PYTHON_REFERENCE}" --tool $<TARGET_FILE:d50_inspect>)
    if(D50_BUILD_APP)
        add_executable(d50_convert_project tools/convert_project_main.cpp)
        target_link_libraries(d50_convert_project PRIVATE d50_storage)
        add_test(NAME d50_python_reads_native_project
            COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tools/read_native_project.py"
                --reference "${D50_PYTHON_REFERENCE}" --tool $<TARGET_FILE:d50_convert_project>)
        set_tests_properties(d50_python_reads_native_project PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
    endif()
endif()
