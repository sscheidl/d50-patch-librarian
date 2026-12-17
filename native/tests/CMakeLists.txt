add_library(d50_test_support STATIC
    support/test_data.cpp
    support/test_main.cpp)
target_include_directories(d50_test_support PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(d50_test_support PUBLIC d50_core)
target_compile_definitions(d50_test_support PRIVATE
    D50_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    D50_LEGACY_FIXTURE_DIR="${PROJECT_SOURCE_DIR}/../tests/fixtures")

function(d50_add_test name)
    cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;LIBRARIES")
    add_executable(${name} ${arg_SOURCES})
    target_link_libraries(${name} PRIVATE d50_test_support ${arg_LIBRARIES})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

d50_add_test(d50_codec_tests SOURCES core/codec_tests.cpp)
d50_add_test(d50_bank_tests SOURCES core/bank_tests.cpp)

# Differential test against the released Python 0.4.2 sources.
add_executable(d50_inspect tools/inspect_main.cpp)
target_link_libraries(d50_inspect PRIVATE d50_core)
set(D50_PYTHON_REFERENCE "" CACHE PATH "Python 0.4.2 source tree used by the differential test")
if(D50_PYTHON_REFERENCE)
    find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)
    add_test(NAME d50_python_differential
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tools/differential.py"
            --reference "${D50_PYTHON_REFERENCE}" --tool $<TARGET_FILE:d50_inspect>)
endif()
