#pragma once

#include <string>

// A user-chosen JPEG cover that replaces the EPUB's own cover. It lives in the book cache directory
// (Epub::getCachePath()) and is never regenerated, so it survives cache clears.
namespace CoverOverride {

constexpr const char* FILE_NAME = "cover_override.jpg";

std::string overridePath(const std::string& cacheDir);
// Staging file the download is written to before install() validates and publishes it.
std::string partPath(const std::string& cacheDir);

// Empty when the book has no override.
std::string existingOverride(const std::string& cacheDir);
// FILE_NAME while an override exists, else epubHref unchanged. Callers pick the decoder from this.
std::string effectiveHref(const std::string& cacheDir, const std::string& epubHref);

// Validates and publishes partPath(). On any failure the .part is deleted and nothing else changes.
bool install(const std::string& cacheDir);
bool restore(const std::string& cacheDir);

// Deletes cached thumbnails and cover BMPs so they are rebuilt from the new source. Keeps all user state.
void invalidateDerived(const std::string& cacheDir);

}  // namespace CoverOverride
