#include <gtest/gtest.h>

#include "BookReadingChoice.h"

using namespace BookReadingChoice;

namespace {

TEST(BookReadingChoice, RecordSurvivesTheFile) {
  for (const Mode mode : {Mode::Asking, Mode::Reading, Mode::Rereading, Mode::Preview}) {
    for (const bool flag : {false, true}) {
      const Choice choice{mode, flag, !flag};
      uint8_t raw[SIZE];
      encode(choice, raw);
      EXPECT_EQ(decode(raw, sizeof(raw)), choice);
    }
  }
}

TEST(BookReadingChoice, DamagedRecordReadsAsNotAsked) {
  uint8_t raw[SIZE];
  encode({Mode::Preview, false, false}, raw);
  EXPECT_EQ(decode(raw, SIZE - 1).mode, Mode::NotAsked);
  raw[4] = 5;
  EXPECT_EQ(decode(raw, SIZE).mode, Mode::NotAsked);
  raw[4] = static_cast<uint8_t>(Mode::Preview);
  raw[0] ^= 1;
  EXPECT_EQ(decode(raw, SIZE).mode, Mode::NotAsked);
}

TEST(BookReadingChoice, OnlyAnAnswerThatChangesSomethingIsSent) {
  const Choice asking{Mode::Asking, false, true};
  EXPECT_EQ(picked(asking, Mode::Reading), (Choice{Mode::Reading, true, false}));
  EXPECT_EQ(picked(asking, Mode::Rereading), (Choice{Mode::Rereading, true, false}));
  EXPECT_EQ(picked(asking, Mode::Preview), (Choice{Mode::Preview, false, false}));
  // A book opened before the question existed is being read already.
  EXPECT_EQ(picked({}, Mode::Reading), (Choice{Mode::Reading, false, false}));
  // The same answer again: still waiting when it was, not sent twice when it was not.
  EXPECT_TRUE(picked({Mode::Rereading, true, false}, Mode::Rereading).pending);
  EXPECT_FALSE(picked({Mode::Rereading, false, false}, Mode::Rereading).pending);
  // A preview withdraws what was not sent yet; leaving it sends the new status.
  EXPECT_FALSE(picked({Mode::Reading, true, false}, Mode::Preview).pending);
  EXPECT_TRUE(picked({Mode::Preview, false, false}, Mode::Reading).pending);
}

void expectSteps(const Mode mode, const char* server, const char* first, const char* second) {
  const Steps steps = stepsFor(mode, server);
  EXPECT_STREQ(steps.first, first) << server;
  EXPECT_STREQ(steps.second, second) << server;
}

TEST(BookReadingChoice, StatusesSentForWhatBookOrbitHas) {
  expectSteps(Mode::Reading, "", "reading", nullptr);
  expectSteps(Mode::Reading, "unread", "reading", nullptr);
  expectSteps(Mode::Reading, "read", "reading", nullptr);
  expectSteps(Mode::Reading, "reading", nullptr, nullptr);
  expectSteps(Mode::Reading, "rereading", nullptr, nullptr);
  expectSteps(Mode::Rereading, "rereading", nullptr, nullptr);
  expectSteps(Mode::Rereading, "read", "reading", nullptr);
  expectSteps(Mode::Rereading, "unread", "read", "reading");
  expectSteps(Mode::Rereading, "reading", "read", "reading");
  expectSteps(Mode::Preview, "unread", nullptr, nullptr);
  expectSteps(Mode::Asking, "unread", nullptr, nullptr);
}

}  // namespace
