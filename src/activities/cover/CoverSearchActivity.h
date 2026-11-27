#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "activities/Activity.h"

namespace freeink {
class SecureHttpClient;
}

// Keyboard -> Wi-Fi -> Open Library search -> one-by-one preview -> install as the book's cover override.
class CoverSearchActivity final : public Activity {
 public:
  CoverSearchActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string bookPath);
  // Out-of-line so unique_ptr sees the complete SecureHttpClient type.
  ~CoverSearchActivity() override;

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override;

  static bool hasOverride(const std::string& bookPath);
  static bool restoreCover(const std::string& bookPath);

 private:
  enum class State { Input, Wifi, Searching, Empty, Loading, Preview, Installing };
  enum class Work { None, Search, Preview, Install };

  std::string bookPath;
  std::string cacheDir;
  std::string query;
  std::unique_ptr<freeink::SecureHttpClient> session;
  std::vector<int32_t> coverIds;
  size_t index = 0;
  State state = State::Input;
  Work pendingWork = Work::None;
  bool previewOk = false;
  bool installFailed = false;

  std::string previewJpgPath() const;
  std::string previewBmpPath() const;
  void launchKeyboard(std::string initialText);
  void launchWifiSelection();
  void queue(State next, Work work);
  void handleInput();
  void step(int delta);
  void runSearch();
  bool runPreview();
  bool runInstall();
  void removePreviewFiles() const;
};
