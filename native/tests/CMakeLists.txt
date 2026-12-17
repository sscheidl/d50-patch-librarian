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

if(D50_BUILD_APP)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(d50_storage_tests storage/storage_tests.cpp)
    set_target_properties(d50_storage_tests PROPERTIES AUTOMOC ON WIN32_EXECUTABLE OFF)
    target_link_libraries(d50_storage_tests PRIVATE d50_test_support d50_storage Qt6::Test)
    add_test(NAME d50_storage_tests COMMAND d50_storage_tests)
    set_tests_properties(d50_storage_tests PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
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
