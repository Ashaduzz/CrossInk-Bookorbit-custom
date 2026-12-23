add_executable(ReaderFontSizeStepTest
  ReaderFontSizeStepTest.cpp
)

target_include_directories(ReaderFontSizeStepTest PRIVATE
  ${REPO_ROOT}
  ${REPO_ROOT}/src
)

target_link_libraries(ReaderFontSizeStepTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(ReaderFontSizeStepTest)
