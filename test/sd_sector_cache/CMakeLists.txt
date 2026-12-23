add_executable(SdSectorCacheTest
  SdSectorCacheTest.cpp
  ${REPO_ROOT}/lib/SdSectorCache/SdSectorCache.cpp
)

target_include_directories(SdSectorCacheTest PRIVATE
  ${REPO_ROOT}/lib/SdSectorCache
)

target_link_libraries(SdSectorCacheTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(SdSectorCacheTest)
