#include "OpenLibrary.h"

#include <ArduinoJson.h>
#include <Logging.h>

#include <cstdio>

namespace OpenLibrary {

namespace {
constexpr char kTag[] = "OLIB";

bool isUnreserved(const unsigned char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' ||
         c == '.' || c == '~';
}
}  // namespace

std::string searchUrl(std::string_view query) {
  std::string url = "https://openlibrary.org/search.json?q=";
  url.reserve(url.size() + query.size() * 3 + 40);
  for (const unsigned char c : query) {
    if (isUnreserved(c)) {
      url += static_cast<char>(c);
    } else {
      char buf[4];
      snprintf(buf, sizeof(buf), "%%%02X", c);
      url += buf;
    }
  }
  url += "&fields=cover_i,title,author_name&limit=20";
  return url;
}

std::string coverUrl(const int32_t coverId, const char size) {
  return "https://covers.openlibrary.org/b/id/" + std::to_string(coverId) + "-" + size + ".jpg";
}

bool parseCoverIds(const int httpStatus, const std::string_view body, std::vector<int32_t>& out) {
  out.clear();
  if (httpStatus != 200) {
    LOG_ERR(kTag, "HTTP status %d", httpStatus);
    return false;
  }
  if (body.size() > kMaxBodyBytes) {
    LOG_ERR(kTag, "Body too large: %zu", body.size());
    return false;
  }

  JsonDocument filter;
  filter["docs"][0]["cover_i"] = true;

  JsonDocument doc;
  const DeserializationError err =
      deserializeJson(doc, body.data(), body.size(), DeserializationOption::Filter(filter));
  if (err) {
    LOG_ERR(kTag, "JSON parse failed: %s", err.c_str());
    return false;
  }
  if (!doc["docs"].is<JsonArrayConst>()) {
    LOG_ERR(kTag, "Response has no docs array");
    return false;
  }

  out.reserve(kMaxResults);
  for (JsonObjectConst entry : doc["docs"].as<JsonArrayConst>()) {
    if (out.size() >= kMaxResults) break;
    const JsonVariantConst id = entry["cover_i"];
    if (!id.is<int32_t>()) continue;
    const int32_t value = id.as<int32_t>();
    if (value > 0) out.push_back(value);
  }
  return true;
}

}  // namespace OpenLibrary
