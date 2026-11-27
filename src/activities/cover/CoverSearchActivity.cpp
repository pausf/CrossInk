#include "CoverSearchActivity.h"

#include <Arduino.h>
#include <Bitmap.h>
#include <CoverOverride.h>
#include <Epub.h>
#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <JpegToBmpConverter.h>
#include <Logging.h>
#include <Memory.h>
#include <OpenLibrary.h>
#include <SdCardFontSystem.h>
#include <SecureHttpClient.h>
#include <WiFi.h>

#include <cstdio>
#include <string_view>
#include <utility>

#include "MappedInputManager.h"
#include "RecentBooksStore.h"
#include "SilentRestart.h"
#include "activities/network/WifiSelectionActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "network/HttpDownloader.h"
#include "util/PluginHttp.h"

namespace {

constexpr const char* kCacheRoot = "/.crosspoint";
constexpr size_t kMaxPreviewBytes = 1024 * 1024;
constexpr size_t kMaxCoverBytes = 2 * 1024 * 1024;

bool wifiConnected() { return WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0, 0, 0, 0); }

std::string cacheDirFor(const std::string& bookPath) { return Epub::resolveCachePathForFilePath(bookPath, kCacheRoot); }

// Thumbnails were deleted with the derived files; Unknown makes Home and Library rebuild them.
void markCoverStale(const std::string& bookPath) {
  for (const RecentBook& book : RECENT_BOOKS.getBooks()) {
    if (book.path != bookPath) continue;
    const RecentBook copy = book;
    if (!RECENT_BOOKS.updateBook(copy.path, copy.title, copy.author, copy.coverBmpPath,
                                 RecentBook::CoverState::Unknown))
      LOG_ERR("COVS", "Cannot reset recent cover state for %s", bookPath.c_str());
    return;
  }
}

// CatalogActivity::downloadFile's wolfSSL floor: below it the transfer dies mid-stream.
bool downloadImage(const std::string& url, const std::string& dest, const size_t maxBytes) {
  if (ESP.getFreeHeap() < 40000 || ESP.getMaxAllocHeap() < 20000) {
    LOG_ERR("COVS", "Low heap for download (%u free, %u max block)", ESP.getFreeHeap(), ESP.getMaxAllocHeap());
    return false;
  }
  HttpDownloader::DownloadOptions options;
  options.transport = HttpDownloader::Transport::WOLFSSL;
  options.maxBytes = maxBytes;
  const auto result = HttpDownloader::downloadToFile(url, dest, nullptr, nullptr, "", "", options);
  if (result != HttpDownloader::OK) {
    LOG_ERR("COVS", "Download failed (%d): %s", static_cast<int>(result), url.c_str());
    return false;
  }
  return true;
}

}  // namespace

CoverSearchActivity::CoverSearchActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string bookPath)
    : Activity("CoverSearch", renderer, mappedInput), bookPath(std::move(bookPath)) {}

CoverSearchActivity::~CoverSearchActivity() = default;

bool CoverSearchActivity::hasOverride(const std::string& bookPath) {
  return !CoverOverride::existingOverride(cacheDirFor(bookPath)).empty();
}

bool CoverSearchActivity::restoreCover(const std::string& bookPath) {
  if (!CoverOverride::restore(cacheDirFor(bookPath))) {
    LOG_ERR("COVS", "Cannot restore cover for %s", bookPath.c_str());
    return false;
  }
  markCoverStale(bookPath);
  return true;
}

std::string CoverSearchActivity::previewJpgPath() const { return cacheDir + "/cover_preview.jpg"; }

std::string CoverSearchActivity::previewBmpPath() const { return cacheDir + "/cover_preview.bmp"; }

void CoverSearchActivity::onEnter() {
  Activity::onEnter();
  std::string title, author;
  {
    // Epub carries several caches' worth of members; keep it off the main-task stack.
    auto epub = makeUniqueNoThrow<Epub>(bookPath, kCacheRoot);
    if (!epub) {
      LOG_ERR("COVS", "OOM: Epub for %s", bookPath.c_str());
      finish();
      return;
    }
    cacheDir = epub->getCachePath();
    if (!epub->loadMetadata(title, author)) LOG_ERR("COVS", "No metadata for %s", bookPath.c_str());
  }
  if (!author.empty()) title += (title.empty() ? "" : " ") + author;
  launchKeyboard(std::move(title));
}

void CoverSearchActivity::onExit() {
  Activity::onExit();
  removePreviewFiles();
  session.reset();
  if (WiFi.getMode() != WIFI_MODE_NULL) {
    WiFi.disconnect(false);
    delay(30);
#ifndef SIMULATOR
    // Clear Wi-Fi/TLS fragmentation before returning to normal reading.
    silentRestart();
#endif
    WiFi.mode(WIFI_OFF);
  }
}

bool CoverSearchActivity::preventAutoSleep() {
  return state == State::Searching || state == State::Loading || state == State::Installing;
}

void CoverSearchActivity::launchKeyboard(std::string initialText) {
  auto keyboard =
      makeUniqueNoThrow<KeyboardEntryActivity>(renderer, mappedInput, tr(STR_CHANGE_COVER), std::move(initialText));
  if (!keyboard) {
    LOG_ERR("COVS", "OOM: search keyboard");
    finish();
    return;
  }
  state = State::Input;
  startActivityForResult(std::move(keyboard), [this](const ActivityResult& result) {
    RenderLock lock;
    const auto* text = std::get_if<KeyboardResult>(&result.data);
    if (result.isCancelled || !text || text->text.empty()) {
      finish();
      return;
    }
    query = text->text;
    if (wifiConnected())
      queue(State::Searching, Work::Search);
    else
      launchWifiSelection();
  });
}

void CoverSearchActivity::launchWifiSelection() {
  auto wifi = makeUniqueNoThrow<WifiSelectionActivity>(renderer, mappedInput);
  if (!wifi) {
    LOG_ERR("COVS", "OOM: Wi-Fi selection");
    finish();
    return;
  }
  state = State::Wifi;
  startActivityForResult(std::move(wifi), [this](const ActivityResult& result) {
    RenderLock lock;
    if (result.isCancelled)
      finish();
    else
      queue(State::Searching, Work::Search);
  });
}

void CoverSearchActivity::queue(const State next, const Work work) {
  state = next;
  pendingWork = work;
  requestUpdate();
}

// Input and view state share RenderLock. Blocking network work runs after the
// status screen has been drawn, the same way PluginCatalogActivity::loop does.
void CoverSearchActivity::loop() {
  Work work;
  {
    RenderLock lock;
    handleInput();
    work = pendingWork;
    pendingWork = Work::None;
  }
  if (work == Work::None) return;
  requestUpdateAndWait();
  switch (work) {
    case Work::Search:
      runSearch();
      break;
    case Work::Preview: {
      const bool ok = runPreview();
      RenderLock lock;
      previewOk = ok;
      state = State::Preview;
      break;
    }
    case Work::Install: {
      if (runInstall()) {
        finish();
        return;
      }
      RenderLock lock;
      installFailed = true;
      state = State::Preview;
      break;
    }
    case Work::None:
      break;
  }
  requestUpdate();
}

void CoverSearchActivity::handleInput() {
  if (state != State::Empty && state != State::Preview) return;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  if (state != State::Preview) return;

  int x = 0, y = 0;
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm) || mappedInput.wasScreenTapped(x, y)) {
    if (previewOk) {
      installFailed = false;
      queue(State::Installing, Work::Install);
    }
    return;
  }
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Left || mappedInput.wasReleased(MappedInputManager::Button::Right)) {
    step(1);
  } else if (swipe == MappedInputManager::SwipeDir::Right ||
             mappedInput.wasReleased(MappedInputManager::Button::Left)) {
    step(-1);
  }
}

void CoverSearchActivity::step(const int delta) {
  if (coverIds.size() < 2) return;
  const int count = static_cast<int>(coverIds.size());
  index = static_cast<size_t>((static_cast<int>(index) + delta + count) % count);
  previewOk = false;
  installFailed = false;
  queue(State::Loading, Work::Preview);
}

void CoverSearchActivity::runSearch() {
  {
    RenderLock lock;
    sdFontSystem.releaseForNetwork(renderer);
  }
  session = makeUniqueNoThrow<freeink::SecureHttpClient>();
  if (session)
    session->setReuse(true);
  else
    LOG_ERR("COVS", "OOM: search client; using a per-request connection");

  std::vector<int32_t> ids;
  {
    String body;
    const int status = pluginhttp::request(session.get(), OpenLibrary::searchUrl(query), "GET", "", {}, body,
                                           OpenLibrary::kMaxBodyBytes);
    if (!OpenLibrary::parseCoverIds(status, std::string_view(body.c_str(), body.length()), ids))
      LOG_ERR("COVS", "Search failed (status %d)", status);
  }
  // Images come from another host through redirects, which only HttpDownloader follows.
  session.reset();

  RenderLock lock;
  coverIds = std::move(ids);
  index = 0;
  if (coverIds.empty()) {
    state = State::Empty;
    return;
  }
  LOG_INF("COVS", "%u covers found", static_cast<unsigned>(coverIds.size()));
  state = State::Loading;
  pendingWork = Work::Preview;
}

bool CoverSearchActivity::runPreview() {
  removePreviewFiles();
  if (!Storage.exists(cacheDir.c_str()) && !Storage.mkdir(cacheDir.c_str())) {
    LOG_ERR("COVS", "Cannot create cache dir %s", cacheDir.c_str());
    return false;
  }
  const std::string jpgPath = previewJpgPath();
  if (!downloadImage(OpenLibrary::coverUrl(coverIds[index], 'M'), jpgPath, kMaxPreviewBytes)) return false;

  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight() - UITheme::getInstance().getMetrics().buttonHintsHeight -
                     renderer.getLineHeight(UI_10_FONT_ID) * 2;
  FsFile jpg, bmp;
  if (!Storage.openFileForRead("COVS", jpgPath, jpg)) return false;
  if (!Storage.openFileForWrite("COVS", previewBmpPath(), bmp)) {
    jpg.close();
    return false;
  }
  const bool ok = JpegToBmpConverter::jpegFileTo1BitBmpStreamWithSize(jpg, bmp, width, height, true);
  jpg.close();
  bmp.close();
  Storage.remove(jpgPath.c_str());
  if (!ok) {
    LOG_ERR("COVS", "Cannot convert cover %d", static_cast<int>(coverIds[index]));
    Storage.remove(previewBmpPath().c_str());
  }
  return ok;
}

bool CoverSearchActivity::runInstall() {
  if (!downloadImage(OpenLibrary::coverUrl(coverIds[index], 'L'), CoverOverride::partPath(cacheDir), kMaxCoverBytes))
    return false;
  if (!CoverOverride::install(cacheDir)) {
    LOG_ERR("COVS", "Cannot install cover for %s", bookPath.c_str());
    return false;
  }
  markCoverStale(bookPath);
  LOG_INF("COVS", "Installed cover %d for %s", static_cast<int>(coverIds[index]), bookPath.c_str());
  return true;
}

void CoverSearchActivity::removePreviewFiles() const {
  if (cacheDir.empty()) return;
  for (const std::string& path : {previewJpgPath(), previewBmpPath()})
    if (Storage.exists(path.c_str())) Storage.remove(path.c_str());
}

void CoverSearchActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const int screenHeight = renderer.getScreenHeight();
  const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID);

  const char* status = nullptr;
  switch (state) {
    case State::Input:
    case State::Wifi:
    case State::Searching:
      status = tr(STR_SEARCHING_COVERS);
      break;
    case State::Empty:
      status = tr(STR_NO_COVERS_FOUND);
      break;
    case State::Loading:
      status = tr(STR_LOADING);
      break;
    case State::Installing:
      status = tr(STR_DOWNLOADING);
      break;
    case State::Preview:
      break;
  }

  if (status) {
    renderer.drawCenteredText(UI_10_FONT_ID, screenHeight / 2, status);
  } else {
    const int hintsHeight = UITheme::getInstance().getMetrics().buttonHintsHeight;
    const int footerY = screenHeight - hintsHeight - lineHeight * 2;
    bool drawn = false;
    if (previewOk) {
      FsFile file;
      if (Storage.openFileForRead("COVS", previewBmpPath(), file)) {
        Bitmap bitmap(file);
        if (bitmap.parseHeaders() == BmpReaderError::Ok && bitmap.getWidth() > 0 && bitmap.getHeight() > 0) {
          const int width = renderer.getScreenWidth();
          const int x = bitmap.getWidth() < width ? (width - bitmap.getWidth()) / 2 : 0;
          const int y = bitmap.getHeight() < footerY ? (footerY - bitmap.getHeight()) / 2 : 0;
          drawn = renderer.drawBitmap(bitmap, x, y, width, footerY);
        }
        file.close();
      }
    }
    if (!drawn) renderer.drawCenteredText(UI_10_FONT_ID, footerY / 2, tr(STR_COVER_CANNOT_DISPLAY));

    char counter[24];
    snprintf(counter, sizeof(counter), "%u / %u", static_cast<unsigned>(index + 1),
             static_cast<unsigned>(coverIds.size()));
    renderer.drawCenteredText(UI_10_FONT_ID, footerY + lineHeight / 2,
                              installFailed ? tr(STR_DOWNLOAD_FAILED) : counter);
  }

  const bool canConfirm = state == State::Preview && previewOk;
  const bool canStep = state == State::Preview && coverIds.size() > 1;
  const auto labels = mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), canConfirm ? tr(STR_SELECT) : "",
                                            canStep ? "<" : "", canStep ? ">" : "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
