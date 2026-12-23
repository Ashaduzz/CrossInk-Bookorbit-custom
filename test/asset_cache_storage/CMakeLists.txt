cmake_minimum_required(VERSION 3.16)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  project(asset_cache_storage_tests LANGUAGES CXX)
  set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
  enable_testing()
endif()
add_executable(AssetCacheStorageTest AssetCacheStorageTest.cpp
  ${REPO_ROOT}/lib/AssetCacheStorage/AssetCacheStorage.cpp
  ${REPO_ROOT}/lib/HalFlashPartition/HalFlashPartition.cpp)
target_include_directories(AssetCacheStorageTest PRIVATE stubs ${REPO_ROOT}/test/language_cache/stubs
  ${REPO_ROOT}/lib/AssetCacheStorage ${REPO_ROOT}/lib/HalFlashPartition)
target_compile_definitions(AssetCacheStorageTest PRIVATE SIMULATOR)
target_compile_features(AssetCacheStorageTest PRIVATE cxx_std_20)
target_compile_options(AssetCacheStorageTest PRIVATE -Wall -Wextra -Werror -UNDEBUG)
add_test(NAME AssetCacheStorageTest COMMAND AssetCacheStorageTest)
