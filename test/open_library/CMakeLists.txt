add_executable(OpenLibraryTest OpenLibraryTest.cpp ${REPO_ROOT}/lib/OpenLibrary/OpenLibrary.cpp)
target_include_directories(OpenLibraryTest PRIVATE
  ${REPO_ROOT}/lib/OpenLibrary
  ${REPO_ROOT}/test/minibidi_arabic/stubs  # no-op Logging.h for host tests
)
target_link_libraries(OpenLibraryTest PRIVATE crosspoint_test_common GTest::gtest_main ArduinoJson)
gtest_discover_tests(OpenLibraryTest)
