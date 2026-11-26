#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace OpenLibrary {

constexpr size_t kMaxBodyBytes = 32 * 1024;
constexpr size_t kMaxResults = 20;

std::string searchUrl(std::string_view query);

// size is 'M' or 'L'.
std::string coverUrl(int32_t coverId, char size);

// Clears out. Returns false on non-200, oversized, malformed or docs-less responses.
bool parseCoverIds(int httpStatus, std::string_view body, std::vector<int32_t>& out);

}  // namespace OpenLibrary
