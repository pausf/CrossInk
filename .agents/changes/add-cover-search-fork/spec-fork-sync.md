# fork-sync

Targets: fork-sync
Governs: .github/workflows/fork-sync.yml scripts/fork_sync.py scripts/test_fork_sync.py src/network/OtaUpdater.cpp

## Outcomes

- The x4-pro firmware of the fork checks `https://api.github.com/repos/pausf/CrossInk/releases/latest`
  for updates.
- Once a day, a GitHub Action in `pausf/CrossInk` asks the decision rule below for an upstream tag.
  When it gets one, it:
  - merges that tag into `covers` (a merge commit, never a rebase),
  - builds `x4-pro`,
  - publishes a non-draft release in the fork, tagged with the **same `vX.Y.Z`** and carrying
    `firmware-x4-pro-vX.Y.Z.bin`,
  - and only then moves `covers` to the merge commit.
- The X4 Pro running the fork sees the release through its normal OTA check and updates.
- When any step fails, nothing is published and `covers` does not move. An issue titled
  `fork-sync: <tag>` opens in `pausf/CrossInk`, unless one is already open. After a human merges
  the tag into `covers` by hand, the next run (scheduled or dispatched) builds and publishes.
- It can also be triggered by hand (`workflow_dispatch`) with optional `tag` and `branch` inputs.

**Decision rule.**

- Inputs: the upstream releases JSON, the list of fork release tags, and a floor of `v2.0.0`
  (the tag `covers` was cut from).
- Stable means: not a draft, not a prerelease, and a tag of `v` plus 3 or 4 numeric
  dot-separated segments with nothing after them.
- Rule:
  1. Take the newest stable upstream tag S, comparing numerically.
  2. If S is below the floor, return nothing.
  3. If the fork has a release whose tag is S or numerically higher, return nothing.
  4. Otherwise return S.
- Older tags published after a newer one are never back-filled.

## Scope boundaries

In:
- Stable upstream releases as defined above.
- One target: `x4-pro`.
- The OTA default URL.
- Detection, merge, build, publish, issue on failure.

Out:
- Release candidates (user, 2026-11-26: "Solo estables").
- Back-filling skipped versions.
- Other targets, language/font asset bundles, the release catalog and the signed Pages push of
  upstream's `release.yml`. The fork does not need `RELEASE_PAT`, the signing key or the assets
  repo.
- Auto-resolving conflicts. A human resolves them, following the conflict rules in `CLAUDE.md`.
- Fork-only fixes between upstream releases. They are tagged `vX.Y.Z.N` by hand.

Never out:
- Never publish a release whose build failed or whose merge conflicted.
- Never force-push.
- Use only the workflow's own `GITHUB_TOKEN`. No personal tokens.

## Constraints

- GitHub cannot fire a workflow on another repo's release, so detection is a scheduled poll.
  Scheduled workflows run only on the default branch, so `covers` is the fork's default branch.
- OTA needs a published release, a `firmware-x4-pro*.bin` asset with a GitHub `digest`, and a
  numerically newer `vX.Y.Z[.N]` tag (`src/network/OtaUpdater.cpp:51-137, 384-389`).
- Builds reuse `.github/actions/setup-platformio` and `pio run -e x4-pro` with
  `CROSSINK_RELEASE_VERSION` set, as `release.yml` does.
- Commits made by the Action use `pausf <44770747+pausf@users.noreply.github.com>`, never
  upstream's identity (`release.yml:173` hardcodes uxjulia).
- OTA writes flash and never the SD card, so a fork update keeps every cover override.

## Prior decisions

- Stable releases only (user, 2026-11-26).
- Open an issue on failure (user, 2026-11-26: "Abrir un issue"). One per tag, no duplicates
  (assumed, 2026-11-26).
- Merge into a fixed branch (user, 2026-11-26: "Merge en rama fija").
- First run publishes the newest stable ≥ `v2.0.0`, with no back-fill (assumed, 2026-11-26).
- The fork tag mirrors the upstream tag, so the version on the device matches the official one.
  A fork-only fix uses a 4th segment.
- Ceiling: two fixes for the same upstream version need `.1`, `.2`.
- The release is created from `sync/<tag>` before `covers` moves, so a failed release never leaves
  `covers` ahead of the fork's releases.

## Task breakdown

- `scripts/fork_sync.py`: the decision rule as a pure function plus a thin CLI. The OTA default
  URL change goes with it, because both are this capability's testable code.
- The workflow: schedule + dispatch → decide → merge → build → push `sync/<tag>` → release →
  fast-forward `covers`, or open an issue at any failure.
- GitHub setup: the fork, `covers` as default branch, upstream workflows disabled.

## Verification criteria

- When upstream's newest stable is above the floor and the fork has no release for it or above, the
  decision function shall return that tag.
  Proof: scripts/test_fork_sync.py TestForkSync.test_returns_newest_unreleased_stable
- While the fork has no releases at all, the decision function shall return the newest stable that
  is at or above `v2.0.0`.
  Proof: scripts/test_fork_sync.py TestForkSync.test_first_run_returns_newest_above_floor
- The decision function shall ignore drafts, prereleases and tags with a suffix (`-rc`, `-rc3`),
  even when they are numerically the newest.
  Proof: scripts/test_fork_sync.py TestForkSync.test_ignores_prereleases_and_suffixes
- While the fork has a release at or above the newest upstream stable, the decision function shall
  return nothing, even if older upstream tags were never released in the fork.
  Proof: scripts/test_fork_sync.py TestForkSync.test_noop_when_fork_is_current
- The decision function shall compare versions numerically, so that `v2.10.0` is newer than
  `v2.9.0` and `v2.0.0.1` is newer than `v2.0.0`.
  Proof: scripts/test_fork_sync.py TestForkSync.test_numeric_version_order
- The default `CROSSINK_OTA_RELEASE_URL` in `src/network/OtaUpdater.cpp` shall be
  `https://api.github.com/repos/pausf/CrossInk/releases/latest`.
  Proof: scripts/test_fork_sync.py TestForkSync.test_ota_default_url_points_at_fork
  (it reads the source file, so it fails if the file is not changed)
- If the merge conflicts, then the workflow shall publish no release, leave the branch where it
  was, and open one `fork-sync: <tag>` issue, even after a second run.
  Proof: manual — dispatch with `branch` set to a throwaway branch carrying a conflicting edit,
  twice; recorded on checklist box 5
- When a sync succeeds, the fork shall have a published (non-draft) release with the upstream tag
  and a `firmware-x4-pro-<tag>.bin` asset with a sha256 digest, and `covers` shall point at the
  release's commit.
  Proof: manual — `gh release view <tag> -R pausf/CrossInk --json isDraft,assets` and
  `git ls-remote` after the first run; recorded on checklist box 5
