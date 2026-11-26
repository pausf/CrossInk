#include <CoverOverride.h>
#include <gtest/gtest.h>

#include <string>

#include "../../src/activities/reader/BookReadingStats.h"
#include "../../src/util/BookCacheUtils.h"
#include "HalStorage.h"
#include "KOReaderDocumentId.h"

// BookCacheUtils pulls in sync tracking that hashes the book; none of it matters to these tests.
std::string KOReaderDocumentId::calculate(const std::string&, uint32_t* sampledSize) {
  if (sampledSize) *sampledSize = 0;
  return std::string(32, '0');
}
std::string KOReaderDocumentId::calculateFromFilename(const std::string&) { return std::string(32, 'f'); }
bool BookReadingStats::peekCompleted(const std::string&) { return false; }

namespace {

const std::string cache = "/.crosspoint/epub_1";

std::string jpeg(const size_t size = 2048) {
  std::string bytes(size, 'x');
  bytes[0] = static_cast<char>(0xFF);
  bytes[1] = static_cast<char>(0xD8);
  bytes[2] = static_cast<char>(0xFF);
  return bytes;
}

bool has(const std::string& name) { return Storage.exists((cache + "/" + name).c_str()); }

std::string contents(const std::string& name) {
  const auto& bytes = fake::files.at(cache + "/" + name)->bytes;
  return std::string(bytes.begin(), bytes.end());
}

class CoverOverrideTest : public ::testing::Test {
 protected:
  void SetUp() override {
    fake::reset();
    fake::add(cache + "/progress.bin", "progress");
    fake::add(cache + "/sync.bin", "sync");
    fake::add(cache + "/reader_settings.bin", "settings");
    fake::add(cache + "/cover_src.jpg", "epub cover");
    fake::add(cache + "/thumb_100x150_v2.bmp", "thumb");
    fake::add(cache + "/thumb_100x150_fit_v2.bmp", "fit");
    fake::add(cache + "/cover_v2.bmp", "cover");
    fake::add(cache + "/cover_crop_v2.bmp", "crop");
  }

  void expectPreviousStateSurvives() {
    EXPECT_EQ(contents("cover_override.jpg"), "previous");
    EXPECT_TRUE(has("thumb_100x150_v2.bmp"));
    EXPECT_FALSE(has("cover_override.jpg.part"));
  }
};

TEST_F(CoverOverrideTest, ReturnsOverrideOnlyWhenPresent) {
  EXPECT_EQ(CoverOverride::existingOverride(cache), "");
  fake::add(cache + "/cover_override.jpg", jpeg());
  EXPECT_EQ(CoverOverride::existingOverride(cache), cache + "/cover_override.jpg");
}

TEST_F(CoverOverrideTest, EffectiveHrefPrefersOverride) {
  EXPECT_EQ(CoverOverride::effectiveHref(cache, "OEBPS/cover.png"), "OEBPS/cover.png");
  fake::add(cache + "/cover_override.jpg", jpeg());
  const std::string href = CoverOverride::effectiveHref(cache, "OEBPS/cover.png");
  EXPECT_EQ(href, "cover_override.jpg");
  EXPECT_TRUE(href.ends_with(".jpg"));
}

TEST_F(CoverOverrideTest, InvalidationKeepsUserState) {
  fake::add(cache + "/cover_override.jpg", jpeg());
  CoverOverride::invalidateDerived(cache);
  EXPECT_FALSE(has("thumb_100x150_v2.bmp"));
  EXPECT_FALSE(has("thumb_100x150_fit_v2.bmp"));
  EXPECT_FALSE(has("cover_v2.bmp"));
  EXPECT_FALSE(has("cover_crop_v2.bmp"));
  EXPECT_TRUE(has("progress.bin"));
  EXPECT_TRUE(has("sync.bin"));
  EXPECT_TRUE(has("reader_settings.bin"));
  EXPECT_TRUE(has("cover_override.jpg"));
  EXPECT_TRUE(has("cover_src.jpg"));
}

TEST_F(CoverOverrideTest, InstallPublishesAndInvalidates) {
  fake::add(cache + "/cover_override.jpg", "previous");
  fake::add(cache + "/cover_override.jpg.part", jpeg());
  ASSERT_TRUE(CoverOverride::install(cache));
  EXPECT_EQ(contents("cover_override.jpg"), jpeg());
  EXPECT_FALSE(has("cover_override.jpg.part"));
  EXPECT_FALSE(has("thumb_100x150_v2.bmp"));
  EXPECT_TRUE(has("progress.bin"));
}

TEST_F(CoverOverrideTest, RestoreRemovesOverrideAndInvalidates) {
  fake::add(cache + "/cover_override.jpg", jpeg());
  ASSERT_TRUE(CoverOverride::restore(cache));
  EXPECT_FALSE(has("cover_override.jpg"));
  EXPECT_FALSE(has("cover_v2.bmp"));
  EXPECT_TRUE(has("sync.bin"));
}

TEST_F(CoverOverrideTest, ClearCachePreservesOverride) {
  fake::add(cache + "/cover_override.jpg", jpeg());
  ASSERT_TRUE(clearBookCacheDirectoryPreservingStats(cache));
  EXPECT_EQ(contents("cover_override.jpg"), jpeg());
  EXPECT_FALSE(has("thumb_100x150_v2.bmp"));
  EXPECT_FALSE(has("cover_src.jpg"));
}

TEST_F(CoverOverrideTest, RejectsNonJpeg) {
  fake::add(cache + "/cover_override.jpg", "previous");
  std::string png = jpeg();
  png[0] = static_cast<char>(0x89);
  fake::add(cache + "/cover_override.jpg.part", png);
  EXPECT_FALSE(CoverOverride::install(cache));
  expectPreviousStateSurvives();
}

TEST_F(CoverOverrideTest, RejectsOutOfBoundsSize) {
  fake::add(cache + "/cover_override.jpg", "previous");
  for (const size_t size : {size_t{1023}, size_t{2 * 1024 * 1024 + 1}}) {
    fake::add(cache + "/cover_override.jpg.part", jpeg(size));
    EXPECT_FALSE(CoverOverride::install(cache)) << size;
    expectPreviousStateSurvives();
  }
}

TEST_F(CoverOverrideTest, MissingPartKeepsPreviousCover) {
  fake::add(cache + "/cover_override.jpg", "previous");
  EXPECT_FALSE(CoverOverride::install(cache));
  expectPreviousStateSurvives();
}

}  // namespace
