if(NOT DEFINED TEST_EXECUTABLE OR NOT EXISTS "${TEST_EXECUTABLE}")
    message(FATAL_ERROR "Test executable was not built: ${TEST_EXECUTABLE}")
endif()

execute_process(
    COMMAND "${TEST_EXECUTABLE}" --gtest_list_tests
    RESULT_VARIABLE list_result
    OUTPUT_VARIABLE listed_tests
    ERROR_VARIABLE list_error
)

if(NOT list_result EQUAL 0)
    message(FATAL_ERROR "Could not list tests: ${list_error}")
endif()

string(REGEX MATCHALL "(^|\n)[ \t]*[^ \t\n#][^\n]*\n" test_cases "${listed_tests}")
if(NOT test_cases)
    message(FATAL_ERROR "Testing is enabled, but GoogleTest discovered no test cases")
endif()
