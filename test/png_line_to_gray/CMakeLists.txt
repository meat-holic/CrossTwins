add_executable(PngLineToGrayTest
  PngLineToGrayTest.cpp
  ${REPO_ROOT}/lib/Epub/Epub/converters/PngLineToGray.cpp
)

target_link_libraries(PngLineToGrayTest PRIVATE
  crosspoint_test_common
  GTest::gtest_main
)

gtest_discover_tests(PngLineToGrayTest)
