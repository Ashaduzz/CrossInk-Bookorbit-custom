add_executable(IpcTaskStackTest IpcTaskStackTest.cpp ${REPO_ROOT}/lib/hal/IpcTaskStack.cpp)
target_include_directories(IpcTaskStackTest PRIVATE stubs)
target_link_libraries(IpcTaskStackTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(IpcTaskStackTest)
