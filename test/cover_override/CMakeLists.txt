# Reuses library_builder's fake filesystem and the BookCacheUtils dependency set so the real clear
# function runs in the same test as the override store.
add_executable(CoverOverrideTest
  CoverOverrideTest.cpp
  ${REPO_ROOT}/lib/CoverOverride/CoverOverride.cpp
  ${REPO_ROOT}/src/util/BookCacheUtils.cpp
  ${REPO_ROOT}/src/activities/reader/BookStatsTracking.cpp
  ${REPO_ROOT}/src/sync/BookSyncFile.cpp
  ${REPO_ROOT}/src/sync/SyncFiles.cpp
  ${REPO_ROOT}/src/sync/SyncIds.cpp
  ${REPO_ROOT}/src/sync/SyncPending.cpp
  ${REPO_ROOT}/src/sync/SyncState.cpp
  ${REPO_ROOT}/src/sync/SyncParked.cpp
  ${REPO_ROOT}/lib/uzlib/src/uzlib_checksums.c
)
target_include_directories(CoverOverrideTest PRIVATE
  ${REPO_ROOT}/test/library_builder/stubs
  ${REPO_ROOT}/test/sync_ids/stubs
  ${REPO_ROOT}/test/sync_parked/stubs
  ${REPO_ROOT}/lib/CoverOverride
  ${REPO_ROOT}/src
  ${REPO_ROOT}/lib/KOReaderSync
  ${REPO_ROOT}/lib/uzlib/src
)
target_compile_definitions(CoverOverrideTest PRIVATE SIMULATOR)
target_link_libraries(CoverOverrideTest PRIVATE crosspoint_test_common GTest::gtest_main)
gtest_discover_tests(CoverOverrideTest)
