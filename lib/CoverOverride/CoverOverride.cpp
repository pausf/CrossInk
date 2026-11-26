#include "CoverOverride.h"

#include <HalStorage.h>
#include <Logging.h>

#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>

namespace {

constexpr size_t MIN_BYTES = 1024;
constexpr size_t MAX_BYTES = 2 * 1024 * 1024;
constexpr std::string_view DERIVED_SUFFIX = "_v2.bmp";

bool isDerivedName(const std::string_view name) {
  if (!name.ends_with(DERIVED_SUFFIX)) return false;
  return name.starts_with("thumb_") || name.starts_with("cover");
}

bool partIsValidJpeg(const std::string& part) {
  if (!Storage.exists(part.c_str())) {
    LOG_ERR("COVR", "Staged cover missing: %s", part.c_str());
    return false;
  }
  FsFile file = Storage.open(part.c_str());
  if (!file) {
    LOG_ERR("COVR", "Cannot open staged cover: %s", part.c_str());
    return false;
  }
  const size_t size = file.fileSize();
  uint8_t magic[3] = {};
  const bool readOk = size >= MIN_BYTES && size <= MAX_BYTES && file.read(magic, sizeof(magic)) == sizeof(magic);
  file.close();
  if (size < MIN_BYTES || size > MAX_BYTES) {
    LOG_ERR("COVR", "Staged cover size out of bounds: %u", static_cast<unsigned>(size));
    return false;
  }
  if (!readOk || magic[0] != 0xFF || magic[1] != 0xD8 || magic[2] != 0xFF) {
    LOG_ERR("COVR", "Staged cover is not a JPEG");
    return false;
  }
  return true;
}

}  // namespace

namespace CoverOverride {

std::string overridePath(const std::string& cacheDir) { return cacheDir + "/" + FILE_NAME; }

std::string partPath(const std::string& cacheDir) { return overridePath(cacheDir) + ".part"; }

std::string existingOverride(const std::string& cacheDir) {
  const std::string path = overridePath(cacheDir);
  return Storage.exists(path.c_str()) ? path : std::string();
}

std::string effectiveHref(const std::string& cacheDir, const std::string& epubHref) {
  return existingOverride(cacheDir).empty() ? epubHref : std::string(FILE_NAME);
}

void invalidateDerived(const std::string& cacheDir) {
  FsFile dir = Storage.open(cacheDir.c_str());
  if (!dir) {
    LOG_ERR("COVR", "Cannot open cache dir: %s", cacheDir.c_str());
    return;
  }
  if (!dir.isDirectory()) {
    dir.close();
    LOG_ERR("COVR", "Cache path is not a directory: %s", cacheDir.c_str());
    return;
  }

  // Collect first: removing while iterating can skip entries on FAT.
  std::vector<std::string> doomed;
  char name[96];
  for (FsFile entry = dir.openNextFile(); entry; entry = dir.openNextFile()) {
    const bool isDir = entry.isDirectory();
    const size_t len = entry.getName(name, sizeof(name));
    entry.close();
    if (!isDir && len > 0 && len < sizeof(name) && isDerivedName(name)) doomed.emplace_back(name);
  }
  dir.close();

  for (const auto& file : doomed) {
    const std::string path = cacheDir + "/" + file;
    if (!Storage.remove(path.c_str())) LOG_ERR("COVR", "Failed to delete derived file: %s", path.c_str());
  }
}

bool install(const std::string& cacheDir) {
  const std::string part = partPath(cacheDir);
  if (!partIsValidJpeg(part)) {
    if (Storage.exists(part.c_str()) && !Storage.remove(part.c_str())) {
      LOG_ERR("COVR", "Failed to delete staged cover: %s", part.c_str());
    }
    return false;
  }

  // FAT cannot rename over an existing file, so park the previous override and put it back on failure.
  const std::string target = overridePath(cacheDir);
  const std::string backup = target + ".old";
  if (Storage.exists(backup.c_str())) Storage.remove(backup.c_str());
  const bool hadPrevious = Storage.exists(target.c_str());
  if (hadPrevious && !Storage.rename(target.c_str(), backup.c_str())) {
    LOG_ERR("COVR", "Failed to park previous override: %s", target.c_str());
    Storage.remove(part.c_str());
    return false;
  }
  if (!Storage.rename(part.c_str(), target.c_str())) {
    LOG_ERR("COVR", "Failed to publish override: %s", target.c_str());
    if (hadPrevious) Storage.rename(backup.c_str(), target.c_str());
    Storage.remove(part.c_str());
    return false;
  }
  if (hadPrevious) Storage.remove(backup.c_str());
  invalidateDerived(cacheDir);
  return true;
}

bool restore(const std::string& cacheDir) {
  const std::string target = overridePath(cacheDir);
  if (Storage.exists(target.c_str()) && !Storage.remove(target.c_str())) {
    LOG_ERR("COVR", "Failed to remove override: %s", target.c_str());
    return false;
  }
  invalidateDerived(cacheDir);
  return true;
}

}  // namespace CoverOverride
