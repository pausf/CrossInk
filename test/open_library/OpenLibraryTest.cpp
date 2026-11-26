#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "OpenLibrary.h"

TEST(OpenLibraryTest, BuildsEncodedSearchUrl) {
  EXPECT_EQ(OpenLibrary::searchUrl("dune"),
            "https://openlibrary.org/search.json?q=dune&fields=cover_i,title,author_name&limit=20");
  EXPECT_EQ(OpenLibrary::searchUrl("Cien años & a?b#c"),
            "https://openlibrary.org/search.json?q=Cien%20a%C3%B1os%20%26%20a%3Fb%23c"
            "&fields=cover_i,title,author_name&limit=20");
  EXPECT_EQ(OpenLibrary::coverUrl(12345, 'M'), "https://covers.openlibrary.org/b/id/12345-M.jpg");
  EXPECT_EQ(OpenLibrary::coverUrl(7, 'L'), "https://covers.openlibrary.org/b/id/7-L.jpg");
}

TEST(OpenLibraryTest, ParsesCoverIdsSkippingMissing) {
  const std::string body = R"({"numFound":4,"docs":[{"cover_i":111,"title":"A"},{"title":"No cover"},)"
                           R"({"cover_i":0,"title":"Zero"},{"cover_i":"x"},{"cover_i":333,"author_name":["B"]}]})";
  std::vector<int32_t> ids{9};
  ASSERT_TRUE(OpenLibrary::parseCoverIds(200, body, ids));
  EXPECT_EQ(ids, (std::vector<int32_t>{111, 333}));

  ASSERT_TRUE(OpenLibrary::parseCoverIds(200, R"({"docs":[]})", ids));
  EXPECT_TRUE(ids.empty());
}

TEST(OpenLibraryTest, RejectsMalformedResponses) {
  std::vector<int32_t> ids{1};
  EXPECT_FALSE(OpenLibrary::parseCoverIds(500, R"({"docs":[{"cover_i":1}]})", ids));
  EXPECT_TRUE(ids.empty());
  EXPECT_FALSE(OpenLibrary::parseCoverIds(200, "not json", ids));
  EXPECT_FALSE(OpenLibrary::parseCoverIds(200, R"({"numFound":0})", ids));
  EXPECT_FALSE(OpenLibrary::parseCoverIds(200, std::string(32 * 1024 + 1, ' '), ids));
}
