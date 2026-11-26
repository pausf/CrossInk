# fork-sync

Targets: fork-sync
Governs: .github/workflows/fork-sync.yml scripts/fork_sync.py scripts/test_fork_sync.py

## Outcomes

- Once a day, a GitHub Action in `pausf/CrossInk` checks whether `uxjulia/CrossInk` has a stable
  release newer than the fork's last one.
- When it has one, the Action:
  - puts the fork's patch on top of that release's tag,
  - builds `x4-pro`,
  - publishes a non-draft release in the fork, tagged with the **same `vX.Y.Z`** and carrying
    `firmware-x4-pro-vX.Y.Z.bin`.
- The X4 Pro running the fork sees it through its normal OTA check and updates.
- When the merge conflicts or the build fails, nothing is published, and an issue opens in
  `pausf/CrossInk` with the upstream tag and the failing step. A rerun after the fix publishes.
- It can also be triggered by hand (`workflow_dispatch`) with an optional upstream tag.

## Scope boundaries

In:
- Stable upstream releases only: tags matching `vX.Y.Z` with no suffix, and not marked as a
  prerelease.
- One target: `x4-pro`.
- Detection, merge, build, publish, issue on failure.

Out:
- Release candidates (user, 2026-11-26: "Solo estables").
- Other targets, language/font asset bundles, the release catalog and the signed Pages push of
  upstream's `release.yml`. The fork does not need `RELEASE_PAT`, the signing key or the assets
  repo.
- Auto-resolving conflicts. A human resolves them, following the conflict rules in `CLAUDE.md`.
- Fork-only fixes between upstream releases. They are tagged `vX.Y.Z.N` by hand.

Never out:
- Never publish a release whose build failed or whose patch did not apply cleanly.
- Never force-push over the fork's history.
- Use only the workflow's own `GITHUB_TOKEN`. No personal tokens.

## Constraints

- GitHub cannot fire a workflow on another repo's release, so detection is a scheduled poll.
- OTA needs a published release, a `firmware-x4-pro*.bin` asset with a GitHub `digest`, and a
  numerically newer `vX.Y.Z` tag (`src/network/OtaUpdater.cpp:51-137, 384-389`).
- Builds reuse `.github/actions/setup-platformio` and `pio run -e x4-pro` with
  `CROSSINK_RELEASE_VERSION` set, as `release.yml` does.
- Commits made by the Action use the pausf noreply identity, never upstream's (`release.yml:173`
  hardcodes uxjulia).

## Prior decisions

- Stable releases only (user, 2026-11-26).
- Open an issue on failure (user, 2026-11-26: "Abrir un issue").
- The fork tag mirrors the upstream tag, so the version on the device matches the official one.
  A fork-only fix uses a 4th segment.
- Ceiling: a 4th-segment fix released before upstream's next `vX.Y.Z+1` is fine, but two fixes
  for the same upstream version need `.1`, `.2`.

## Task breakdown

- `scripts/fork_sync.py`, a pure decision function: given the upstream releases JSON and the fork's
  tags, return the upstream tag to sync, or nothing.
- The workflow: schedule + dispatch → decide → merge the tag into the fork's patch branch → build
  x4-pro → release → or open an issue.

## Verification criteria

- When upstream has a stable `vX.Y.Z` that the fork has not released, the decision function shall
  return that tag.
  Proof: scripts/test_fork_sync.py TestForkSync.test_returns_newest_unreleased_stable
- The decision function shall ignore prereleases, drafts and tags with a suffix (`-rc`, `-rc3`).
  Proof: scripts/test_fork_sync.py TestForkSync.test_ignores_prereleases_and_suffixes
- While the fork already has a release for the newest upstream stable, the decision function shall
  return nothing.
  Proof: scripts/test_fork_sync.py TestForkSync.test_noop_when_already_released
- The decision function shall compare versions numerically, so that `v2.10.0` is newer than
  `v2.9.0`.
  Proof: scripts/test_fork_sync.py TestForkSync.test_numeric_version_order
- If the merge conflicts or the build fails, then the workflow shall publish no release and shall
  open an issue naming the upstream tag.
  Proof: manual — dispatch the workflow against a tag with a forced conflict, recorded before
  landing
- When a sync succeeds, the fork shall have a published (non-draft) release with the upstream tag
  and a `firmware-x4-pro-<tag>.bin` asset that has a sha256 digest.
  Proof: manual — `gh release view <tag> -R pausf/CrossInk --json isDraft,assets` after the first run
