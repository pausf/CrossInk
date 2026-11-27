# add-cover-search-fork

Tracker: none
Targets: cover-override
Durable decisions: the ones in Prior decisions below and in spec-fork-sync.md
Governs: lib/CoverOverride/** lib/OpenLibrary/** src/activities/cover/** test/cover_override/** test/open_library/** lib/Epub/Epub.cpp src/util/BookCacheUtils.cpp src/activities/home/BookActions.cpp src/activities/home/FileBrowserActionActivity.h src/activities/library/LibraryActivity.cpp src/activities/home/FileBrowserActivity.cpp src/activities/home/SavedItemsHomeActivity.cpp
Kind: new work (not a bug)

## Ask (verbatim)

> vale me gustaria hacer una cosita que es, que desde el propio crossink busqueda yc argue diferente portadas para los libros, lo ves posible?

> busca el so y hagamos algo internet de plugin dentro del xteink sin apliacion movil, importante que se pueda seguir actualizando oficialmente

> no hay manera sin pr a crossink y poder hacerlo desde el xteink?

> hagamos el fork automatico

## Reading

A fork of uxjulia/CrossInk, published as pausf/CrossInk, for the Xteink X4 Pro:

1. On the reader, without a phone: search Open Library for a book's covers, pick one,
   download it, and use it as that book's cover.
2. OTA updates come from the fork's releases instead of upstream's.
3. A GitHub Action follows every official release: puts the fork's patch on top,
   builds, and publishes, so the reader keeps receiving each official version plus
   this feature.

Why a fork: the plugin system cannot assign a cover to an EPUB (fixed `dest_dir`,
no `/` in filenames, per-book cache is `epub_<fnv64(path)>`), and the user does not
want to depend on an upstream PR.

## Decision log

### Session 2026-11-26
- Q: ¿Qué versiones oficiales debe seguir el fork automáticamente? → A: Solo estables (Recommended)
- Q: ¿Desde dónde lanzar «Cambiar portada»? → A: Menú del libro (Recommended)
- Q: ¿Cómo elegir entre portadas? → A: Una a una (Recommended)
- Q: ¿Qué hacer si el merge con una versión oficial falla? → A: Abrir un issue (Recommended)
- Q: ¿Cómo lleva el robot el cambio encima de cada versión oficial? → A: Merge en rama fija (Recommended). Rechazadas: parches con git am -3 (cada conflicto obliga a regenerar parches), rebase + force-push (reescribe historia, prohibido por el contrato)
- Q: (review-spec) ¿Restaurar pide confirmación? → A: no; la portada original sigue dentro del EPUB (assumed — si se quiere, un diálogo más en la tarea 5)
- Q: (review-spec) ¿Elementos guardados también ofrece «Cambiar portada»? → A: sí, es el mismo menú del libro (assumed)
- Q: (review-spec) ¿Primera ejecución del robot sin releases en el fork? → A: publica la estable más nueva ≥ v2.0.0, sin rellenar las intermedias (assumed — un lector solo necesita la última)
- Q: (review-spec) ¿Conflicto que dura varios días? → A: un issue por tag; si ya hay uno abierto con ese título, no abre otro (assumed)

## Outcomes

- From the book menu (long-press or Confirm-hold) in **Library**, **Browse Files** and **Saved items**, an EPUB offers
  **Change cover**. It opens a search prefilled with the book's title and author, editable with the
  on-screen keyboard.
- The search asks Open Library over HTTPS. If Wi-Fi is off, it opens the existing Wi-Fi picker
  first.
- Results are shown **one at a time, full screen**. Left/right (or swipe) moves between them, and
  Confirm sets the one on screen.
- After Confirm, home (including the carousel theme), Library grid and sleep screen all show the
  new cover. No reboot, no manual cache clear.
- With zero usable results, the screen says no covers were found. A result whose image cannot be
  shown says so and cannot be confirmed. Back on the keyboard, the Wi-Fi picker or the preview
  returns to the book menu and changes nothing.
- The same menu offers **Restore original cover** while an override exists. It brings back the
  EPUB's own cover everywhere.
- The override survives **Delete cache** and a reboot. OTA writes flash, never the SD card, so an
  update does not touch it. It is lost if the book is renamed, moved or replaced through upload,
  the same as other per-book state.
- The fork's OTA side (URL and releases) is owned by `spec-fork-sync.md`.

## Scope boundaries

In:
- The menu entries, search, one-by-one preview, set and restore, for EPUB only.
- A per-book override file read by the single cover choke point.

Out (named so they are not added quietly):
- TXT and XTC books. TXT already has a sidecar cover (`lib/Txt/Txt.cpp:52-82`).
- A grid of thumbnails. The user chose one by one.
- An entry in the reader menu or in Home recents. The user chose the book menu only.
- Other cover sources (Google Books, Goodreads, Amazon). Open Library only: free, no API key.
- Writing the cover into the EPUB file itself.
- C3 targets (X3/X4), Sticky and the other envs. The code must stay C3-safe, but only `x4-pro`
  is built and released.
- Upstreaming the change. The user explicitly does not want to depend on a PR.

Never out:
- Validation of everything Open Library returns: JSON shape, size caps, image type, HTTP status.
- No loss of reading state. Setting or restoring a cover must never delete progress, bookmarks
  or stats in the book's cache dir.
- The TLS policy stays the existing SecureNet one. This change adds no new certificate trust.

## Constraints

- The X4 Pro is an ESP32-S3 with 8 MB of PSRAM, but shared code must stay within C3 limits
  (`CLAUDE.md`, Core Rules). Stream downloads to the SD card, use a bounded JSON response with an
  ArduinoJson filter, and reuse one TLS session per search.
- Use `makeUniqueNoThrow`, `FsFile`, `tr(STR_*)` for UI text and `LOG_ERR` + `return false`.
  Never edit generated files: add new strings to `lib/I18n/translations/english.yaml` and run
  `scripts/gen_i18n.py`.
- Merge surface is a cost paid on every upstream release. New code goes into new files, and
  edits to upstream files stay as small hooks.
- OTA rules (`src/network/OtaUpdater.cpp`):
  - The release must be published, because `/releases/latest` skips drafts and prereleases.
  - The asset must be named `firmware-x4-pro*.bin`.
  - It needs a sha256, which GitHub's `digest` field provides.
  - The tag must be `vX.Y.Z[.N]` and numerically greater than the installed version.
- The first switch from official to fork is a manual flash (web installer or SD updater). OTA
  cannot cross repos.

## Prior decisions

- Fork + automatic sync, not plugin, not PR (user, 2026-11-26). A plugin cannot assign an EPUB
  cover: `dest_dir` is fixed, a filename cannot contain `/`, and the cache is `epub_<fnv64(path)>`.
- Launch from the book menu only (user, 2026-11-26: "Menú del libro").
- Choose one by one, full screen (user, 2026-11-26: "Una a una").
- Hook at `Epub::ensureCachedCoverImage` (`lib/Epub/Epub.cpp:1491`), the source-image choke point
  that `generateCoverBmp`, `generateThumbBmpInternal` and `tryGenerateJpegThumbPair` all go
  through. The decoder is picked by the href extension at **four** points (`Epub.cpp:1325`,
  `:1421`, `:1482`, `:1552`), so all four read the effective href. `hasCoverImage()` must be true when an override exists.
- The override lives in the book's cache dir and is added to the preserved-files lists in
  `src/util/BookCacheUtils.cpp:21-62`, so **Delete cache** keeps it.
  - Ceiling: renaming or moving the book loses it, like every per-book state.
  - Upgrade path: a sidecar next to the EPUB.
- Open Library endpoints:
  - Search: `https://openlibrary.org/search.json?q=<query>&fields=cover_i,title,author_name&limit=20`
  - Image: `https://covers.openlibrary.org/b/id/<cover_i>-L.jpg`
  - Results without `cover_i` are skipped.
  - Ceiling: 20 results and no paging. Add `page=` if 20 proves too few.

## Task breakdown

- Override store: path for a book, exists, set (download to `.part`, then rename), restore,
  preserved by the cache clear.
- Cover choke point: prefer the override in `ensureCachedCoverImage`, pick the decoder from it,
  make `hasCoverImage()` true; invalidate `thumb_*_v2.bmp`, `cover*_v2.bmp`, the recent-book
  cover state and `HomeCoverCache` after set or restore.
- Open Library client: build the search URL, parse the response into a list of cover ids.
- Cover search activity: keyboard prefilled, Wi-Fi check, one-by-one preview, Confirm, errors.
- Book menu: `SetCover` and `RestoreCover` actions in `BookActions::buildBookActionItems` and the
  three switches (Library, Browse Files, Saved items).
- Strings: new `STR_*` keys in English.

## Verification criteria

- The cover override store shall return the override path for a book when its override file
  exists, and an empty path otherwise.
  Proof: test/cover_override/CoverOverrideTest.cpp CoverOverrideTest.ReturnsOverrideOnlyWhenPresent
- While an override exists, `CoverOverride::effectiveHref` shall return a `.jpg` href, and
  otherwise the EPUB's own href unchanged.
  Proof: test/cover_override/CoverOverrideTest.cpp CoverOverrideTest.EffectiveHrefPrefersOverride
- When a cover override is installed or restored, the book cache shall keep `progress.bin`,
  `sync.bin` and `reader_settings.bin`, and shall delete every `thumb_*_v2.bmp`,
  `thumb_*_fit_v2.bmp` and `cover*_v2.bmp`.
  Proof: test/cover_override/CoverOverrideTest.cpp CoverOverrideTest.InvalidationKeepsUserState
- When **Delete cache** clears a book's cache, the cover override file shall be preserved.
  Proof: test/cover_override/CoverOverrideTest.cpp CoverOverrideTest.ClearCachePreservesOverride
- If the staged file does not start with `FF D8 FF`, then install shall fail, delete the `.part`
  and leave the previous override and thumbnails untouched.
  Proof: test/cover_override/CoverOverrideTest.cpp CoverOverrideTest.RejectsNonJpeg
- If the staged file is under 1 KB or over 2 MB, then install shall fail the same way.
  Proof: test/cover_override/CoverOverrideTest.cpp CoverOverrideTest.RejectsOutOfBoundsSize
- If the staged file is missing (download failed), then install shall fail and leave the previous
  state untouched.
  Proof: test/cover_override/CoverOverrideTest.cpp CoverOverrideTest.MissingPartKeepsPreviousCover
- The Open Library client shall build a search URL with the query URL-encoded and
  `fields=cover_i,title,author_name&limit=20`.
  Proof: test/open_library/OpenLibraryTest.cpp OpenLibraryTest.BuildsEncodedSearchUrl
- When the search response holds `docs`, the client shall return the `cover_i` of every doc that
  has one, in order, and skip the rest.
  Proof: test/open_library/OpenLibraryTest.cpp OpenLibraryTest.ParsesCoverIdsSkippingMissing
- If the HTTP status is not 200, the body is not JSON, has no `docs`, or is longer than 32 KiB,
  then the parser shall return failure. The parser itself enforces the 32 KiB cap, whatever the
  transport did.
  Proof: test/open_library/OpenLibraryTest.cpp OpenLibraryTest.RejectsMalformedResponses
- When the user confirms a cover on the X4 Pro, home (and carousel theme), Library and sleep screen
  shall show it without a reboot, and it shall still be there after a reboot and after
  **Delete cache**. Restore shall bring the original back. A search with no results and a cover
  that cannot be displayed shall show their messages.
  Proof: manual — hardware check on X4 Pro, recorded on checklist box 7 before landing
  (ceiling: the Epub.cpp hook has no native test, since `Epub` needs a real EPUB on Storage; this
  manual check is its proof)

## Approach

### Summary

The fork lives on a long-lived branch, `covers`, cut from upstream tag `v2.0.0` (not `main`, which
runs ahead of releases), and set as the fork's default branch so scheduled workflows run there.

- **The firmware side** adds two small libraries and one activity:
  - `lib/CoverOverride`: a per-book `cover_override.jpg` in the cache dir, plus invalidation.
  - `lib/OpenLibrary`: the search URL and a parser for its response.
  - `src/activities/cover/CoverSearchActivity`: keyboard → Wi-Fi → search → one-by-one preview →
    install.
  
  Upstream files get only hooks: the cover choke point, the book menu, the preserve list, one
  string block and the OTA URL.
- **The CI side** is one workflow, `fork-sync.yml`. A pure Python decision script picks the
  upstream tag, then the workflow runs `git merge` of that tag into `covers`, builds `x4-pro`,
  and publishes the release. If something fails, it opens an issue instead.

### Technical context

- C++20 with Arduino-ESP32 and ESP-IDF through PlatformIO (`platformio.ini`, `[env:x4-pro]`
  :477-512), built for an ESP32-S3 with PSRAM. Shared code stays C3-safe.
- Libraries already in play:
  - ArduinoJson 7.4.2, used with `DeserializationOption::Filter`.
  - `pluginhttp::request` for a bounded JSON GET with a reusable TLS session
    (`src/util/PluginHttp.h`).
  - `HttpDownloader::downloadToFile` with `stageAsPart` for the image.
  - `JpegToBmpConverter` for the preview.
  - `KeyboardEntryActivity`, `WifiSelectionActivity` and `UiListActivity`/FreeInkUI.
- Tests are native GoogleTest under `test/<target>/`, each with its own `CMakeLists.txt` and
  `stubs/` (see `test/bookmark_store`), registered from `test/CMakeLists.txt`. The CI script's
  tests use Python `unittest`.
- Generated files: run `scripts/gen_i18n.py` after editing `english.yaml`. Never hand-edit
  `lib/I18n/I18n*.h|cpp`.
- **Blast radius.**
  - New files:
    - `lib/CoverOverride/{CoverOverride.h,.cpp}`
    - `lib/OpenLibrary/{OpenLibrary.h,.cpp}`
    - `src/activities/cover/CoverSearchActivity.{h,cpp}`
    - `test/cover_override/*`
    - `test/open_library/*`
    - `scripts/fork_sync.py`
    - `scripts/test_fork_sync.py`
    - `.github/workflows/fork-sync.yml`
  - Upstream files touched, hooks only:
    - `lib/Epub/Epub.cpp` (`ensureCachedCoverImage`, the decoder choice in `generateCoverBmp` /
      `generateThumbBmpInternal` / `tryGenerateJpegThumbPair`, `hasCoverImage`)
    - `src/activities/home/FileBrowserActionActivity.h` (enum)
    - `src/activities/home/BookActions.cpp` (menu items)
    - `src/activities/library/LibraryActivity.cpp`
    - `src/activities/home/FileBrowserActivity.cpp`
    - `src/activities/home/SavedItemsHomeActivity.cpp` (switch cases)
    - `src/util/BookCacheUtils.cpp` (clear-preserve list)
    - `lib/I18n/translations/english.yaml`
    - `src/network/OtaUpdater.cpp` (default URL)
    - `test/CMakeLists.txt`
  - About 10 upstream files and 12 new ones.

### The approach

**The override file.** The override is `<cache>/cover_override.jpg`, where `<cache>` is
`Epub::getCachePath()`.

- Install:
  1. Download to `cover_override.jpg.part`.
  2. Check the first three bytes are `FF D8 FF` and the size is between 1 KB and 2 MB.
  3. Rename the `.part` over the target.
  4. Delete derived files.
  
  If steps 1-3 fail, the `.part` is deleted and nothing else changes. If a delete in step 4
  fails, it is logged; the worst case is a stale thumbnail until the next cache clear, never
  lost data.
- Restore: delete the override, then the derived files.
- Derived files are `thumb_*_v2.bmp`, `thumb_*_fit_v2.bmp` and `cover*_v2.bmp`, listed with the
  existing Storage directory API. Nothing else is touched: progress, sync, stats and settings
  stay.
- Add the override to the **clear** preserve list (`BookCacheUtils.cpp:47-55`), not the
  **upload** list. Replacing the book file is new content, so its override goes.

**The choke point.** `ensureCachedCoverImage` returns the override path when the override exists.

- The four decoder decision points (`Epub.cpp:1325`, `:1421` in `tryGenerateJpegThumbPair`,
  `:1482`, `:1552`) decide from an effective href: `CoverOverride::effectiveHref()`
  returns `"cover_override.jpg"` when the override exists, else the EPUB href. The existing
  `hasJpgExtension` branch then picks the JPEG decoder with no further edits.
- `hasCoverImage()` ORs in the override's existence.
- After install or restore, the activity calls `RECENT_BOOKS.updateBook(..., CoverState::Unknown)`
  and `HomeCoverCache::invalidate()`.

**The search activity.** `CoverSearchActivity` is a plain `Activity`, not a `CatalogActivity`: the
catalog base is a text list, and the user chose a full-screen preview.

- On enter, it opens `KeyboardEntryActivity`, prefilled with `title author` from the book's
  metadata.
- Then it checks Wi-Fi with the same check as `CatalogActivity::checkAndConnectWifi`, launching
  `WifiSelectionActivity` if needed.
- Then it calls `pluginhttp::request` on `OpenLibrary::searchUrl(q)`, capped at 32 KiB, with one
  owned TLS session for the whole activity.
- `OpenLibrary::parseCoverIds` turns the response into up to 20 `cover_i` values.
- Preview: download `-M.jpg` for the current index to a temp file in the cache dir, convert it with
  `JpegToBmpConverter` to fit the screen, and draw it with a "n / N" footer.
  - Left/right or swipe changes the index and repeats the preview.
  - Confirm downloads `-L.jpg` and installs it. Back cancels.
- The temp files are deleted in `onExit()`, and Wi-Fi follows the existing teardown pattern.

**The menu.** `FileBrowserAction::SetCover` and `RestoreCover` are added at the end of the enum, so
upstream values are unchanged.

- Both appear in `buildBookActionItems` inside the EPUB block. `RestoreCover` appears only while
  the override exists.
- Each of the three switches gets two cases that launch the activity or call restore.

**The OTA URL** (owned by `spec-fork-sync.md`). Change the default of `CROSSINK_OTA_RELEASE_URL` in
`OtaUpdater.cpp:30-34`. It is a one-line hunk and does not touch `platformio.ini`, which upstream
edits every release.

**The CI** (owned by `spec-fork-sync.md`).

- `fork-sync.yml` runs on `schedule` (daily) and on `workflow_dispatch` with optional `tag` and
  `branch` inputs. `branch` defaults to `covers` and exists so the conflict path can be tested on
  a throwaway branch. Permissions are `contents: write` and `issues: write`.
- Steps:
  1. `python3 scripts/fork_sync.py` gets the upstream releases JSON
     (`gh api repos/uxjulia/CrossInk/releases`) and the fork's **release** tags
     (`gh release list -R pausf/CrossInk`), then prints the tag to sync or nothing. Its rule is
     in `spec-fork-sync.md`.
  2. Checkout `<branch>` with full history.
  3. Fetch the tag into `refs/upstream/<tag>`, so no upstream tag is created in the fork.
  4. `git merge --no-edit refs/upstream/<tag>` as `pausf <44770747+pausf@users.noreply.github.com>`,
     then `git submodule update --init --recursive`. If the tag is already merged (a human resolved
     a conflict by hand), the merge is a no-op and the run carries on.
  5. Setup with `.github/actions/setup-platformio`.
  6. `CROSSINK_RELEASE_VERSION=<tag> pio run -e x4-pro`.
  7. Push the merge commit to `sync/<tag>`, never to `<branch>` yet.
  8. `gh release create <tag> --target <merge sha> .pio/build/x4-pro/firmware-x4-pro-<tag>.bin`,
     not a draft and not a prerelease.
  9. Fast-forward `<branch>` to the merge commit and delete `sync/<tag>`.
- Any failed step runs `gh issue create` titled `fork-sync: <tag>`, naming the failed step. It
  skips this if an open issue with that title already exists, so a lasting conflict opens one
  issue, not one a day. A failure before step 9 leaves `<branch>` where it was.
- **Upstream's own workflows are disabled in the fork with `gh workflow disable`**, not deleted.
  Editing them would be merge conflicts every release, and `issue-triage.yml` would fire on the
  failure issue with `owner: 'uxjulia'`. That state lives in repo settings, so a merge cannot
  re-enable it.

### The alternatives it beat

| Considered | Why it lost |
|---|---|
| Plugin (`device.json`) | Cannot write into a book's cache dir: fixed `dest_dir`, no `/` in filenames, hash not exposed. |
| Upstream PR | The user does not want to depend on acceptance (2026-11-26). It stays the cleanest path if that changes. |
| Patches + `git am -3` | Every conflict means regenerating the patches by hand (user, 2026-11-26). |
| Rebase + force-push | Rewrites the fork's history, which the contract forbids. |
| Sidecar `<book>.jpg` next to the EPUB | Shows up in Browse Files as a stray image, and Rename/Move would leave it behind. It would survive cache wipes, though. It is the upgrade path named in Prior decisions. |
| `CatalogActivity` subclass | Text rows only. A full-screen preview would fight the base class. |
| OTA URL as a build flag in `platformio.ini` | `platformio.ini` changes every upstream release, so it means more conflicts than a one-line default in `OtaUpdater.cpp`. |
| Thumbnail grid | The user chose one by one. |

### Risks

| Risk | Mitigation |
|---|---|
| An upstream refactor of `Epub.cpp` or the menu breaks the merge | The workflow opens an issue and publishes nothing (`spec-fork-sync.md`). The hooks are a few lines each, so resolving the conflict is small. |
| Open Library returns a progressive JPEG the converter rejects | The preview shows "can't display", the user moves on, and the cover is never installed. The magic-byte check does not catch this; it is detected at convert time and that result is skipped. |
| A cover too tall or wide for the slot | The existing crop and fit logic of the thumb generator handles it. Nothing new. |
| Heap fragmentation from repeated TLS handshakes | One session per activity, as `pluginhttp` recommends. PSRAM on the X4 Pro gives more headroom. |
| A fork release tag collides with a tag copied at fork time | Only versions newer than the fork date are released. The decision script compares against fork **releases**, and `gh release create` fails loudly if the tag exists. |
| The first switch to the fork bricks the reader | Not mitigated by code. The user flashes with the official web installer, which can always re-flash the official firmware. **Accepted.** |
| A `pio run` failure caused by CI caching, not by the code | A rerun via `workflow_dispatch` with the tag. The issue says how. |

### Validation and rollback

- Native tests (`test/cover_override`, `test/open_library`) and `python3 -m unittest
  scripts/test_fork_sync.py` carry the criteria. Then `pio run -e x4-pro` must compile, and the
  hardware check on the X4 Pro proves the visible behaviour.
- **Tests that could pass for the wrong reason:**
  - `InvalidationKeepsUserState` would pass if invalidation deleted nothing. It must also assert
    that the thumbs are gone, and it must be watched failing with the delete loop commented out.
  - `ParsesCoverIdsSkippingMissing` must include a doc without `cover_i` in the middle, or the
    skip is never exercised.
  - `test_ignores_prereleases_and_suffixes` must include a `-rc` that is numerically the newest.
- Rollback on the device: flash the official firmware with the web installer, and OTA goes back to
  upstream. In the repo: revert the branch, and nothing migrates. A leftover
  `cover_override.jpg` is ignored by official firmware.

### Complexity deliberately kept

- **The `.part` + magic check + rename sequence**, instead of downloading straight over the
  override: a failed or wrong download must never leave a book with a broken cover.
- **`refs/upstream/<tag>` instead of fetching tags**, so the fork never holds upstream's tag at
  upstream's commit under the name its own release needs.
- **The decision script in Python instead of inline shell in the YAML**: it is the only part with
  logic (version ordering, prerelease filtering), and it needs tests.

## Checklist

- [x] local, never-pushed branch moved onto upstream tag v2.0.0 (`git rebase --onto v2.0.0`, no force-push exists yet to break); `lib/CoverOverride` (path, exists, install from `.part` with JPEG magic and size check, restore, derived-file invalidation) hooked into `Epub::ensureCachedCoverImage`, the three decoder choices and `hasCoverImage`, plus the clear-preserve entry in `BookCacheUtils.cpp`, with `test/cover_override` · Closes: every cover-override criterion whose Proof is in `test/cover_override/CoverOverrideTest.cpp` · evidence: `ctest -R "CoverOverride|OpenLibrary"` 12/12 passed (9 cover, 3 OL); delete loop emptied + preserve entry removed → 4 tests FAIL incl. InvalidationKeepsUserState and ClearCachePreservesOverride; Epub hook compile only proven by the x4-pro CI build (no local pio run)
- [x] `lib/OpenLibrary` (search URL, filtered parse of `cover_i`, size cap) with `test/open_library` · independent · Closes: every criterion whose Proof is in `test/open_library/OpenLibraryTest.cpp` · evidence: 3/3 in the same ctest run; cover_i validity check removed → ParsesCoverIdsSkippingMissing FAILS
- [x] `scripts/fork_sync.py` decision function and the OTA default URL pointed at pausf/CrossInk, with `scripts/test_fork_sync.py` · independent · Closes: every fork-sync criterion whose Proof is in `scripts/test_fork_sync.py` · evidence: `python3 -m unittest scripts/test_fork_sync.py` 6/6 OK; prerelease filter forced off → test_ignores_prereleases_and_suffixes FAILS
- [x] `CoverSearchActivity` (keyboard prefilled, Wi-Fi check, Open Library search, one-by-one full-screen preview, install, restore) wired into `SetCover`/`RestoreCover` in `BookActions` and the Library, Browse Files and Saved items switches, new English strings (change cover, restore cover, no covers found, cannot display cover) regenerated, `pio run -e x4-pro` compiles · waits on boxes 1 and 2 · Closes: nothing alone (box 6 proves it on hardware) · evidence: x4-pro compiled in fork-sync run 46008743807 (Build x4-pro: success)
- [ ] `.github/workflows/fork-sync.yml` (schedule + dispatch, merge into `covers`, build x4-pro, publish, issue on failure); GitHub fork `pausf/CrossInk` created, `covers` pushed as default branch, upstream workflows disabled — needs the user's go-ahead to push · waits on boxes 3 and 4 · Closes: (fork-sync) the two manual criteria, recorded on this box · progress 2026-11-27: fork pausf/CrossInk created (public, default branch `covers`, Actions enabled, no upstream tags copied); upstream workflows disabled; run 46008743807 success → release v2.0.0 published, isDraft=false, asset firmware-x4-pro-v2.0.0.bin with sha256 digest, `covers` = release commit. Pending: forced-conflict dispatch
- [ ] hardware check on the X4 Pro: flash the `firmware-x4-pro-v2.0.0.bin` from the fork's first release with the official web installer, set a cover from Library, Browse Files and Saved items, see it on home (and carousel), Library and sleep screen, reboot, Delete cache, restore it, try a no-result search; evidence recorded on this box · waits on boxes 4 and 5 · Closes: When the user confirms a cover on the X4 Pro…
