add_executable(BookReadingChoiceTest
  BookReadingChoiceTest.cpp
)

target_include_directories(BookReadingChoiceTest PRIVATE
  ${REPO_ROOT}/src
  ${REPO_ROOT}/src/util
)

target_link_libraries(BookReadingChoiceTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(BookReadingChoiceTest)
