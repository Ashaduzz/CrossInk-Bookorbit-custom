#include <gtest/gtest.h>

#include <cstdint>
#include <iterator>

#include "ReaderFontSizeStep.h"

TEST(ReaderFontSizeStep, ClampStopsAtBothEndpoints) {
  constexpr uint8_t sizes[] = {10, 12, 16};
  uint8_t pointSize = 16;
  EXPECT_FALSE(changeReaderFontSizeStep(sizes, std::size(sizes), pointSize, true, FontSizeStepMode::Clamp));
  EXPECT_EQ(pointSize, 16);

  pointSize = 10;
  EXPECT_FALSE(changeReaderFontSizeStep(sizes, std::size(sizes), pointSize, false, FontSizeStepMode::Clamp));
  EXPECT_EQ(pointSize, 10);
}

TEST(ReaderFontSizeStep, UsesInstalledAdjacentSizesAndHandlesOneSizeFamilies) {
  constexpr uint8_t irregularSizes[] = {10, 12, 16};
  uint8_t pointSize = 10;
  EXPECT_TRUE(
      changeReaderFontSizeStep(irregularSizes, std::size(irregularSizes), pointSize, true, FontSizeStepMode::Clamp));
  EXPECT_EQ(pointSize, 12);
  EXPECT_TRUE(
      changeReaderFontSizeStep(irregularSizes, std::size(irregularSizes), pointSize, true, FontSizeStepMode::Clamp));
  EXPECT_EQ(pointSize, 16);

  constexpr uint8_t singleSize[] = {14};
  EXPECT_FALSE(changeReaderFontSizeStep(singleSize, std::size(singleSize), pointSize, true, FontSizeStepMode::Clamp));
}
