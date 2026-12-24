add_executable(BookFinishedMarksTest
  BookFinishedMarksTest.cpp
)

target_include_directories(BookFinishedMarksTest PRIVATE
  ${REPO_ROOT}/src
  ${REPO_ROOT}/src/network
)

target_link_libraries(BookFinishedMarksTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(BookFinishedMarksTest)
