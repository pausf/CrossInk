"""Pick the upstream CrossInk release the fork should sync, or nothing.

Usage: fork_sync.py <upstream_releases.json> <fork_tags.txt>
Prints the tag to sync, or nothing. Rule: spec-fork-sync.md.
"""

import json
import re
import sys

FLOOR = (2, 0, 0)
STABLE = re.compile(r"^v(\d+)\.(\d+)\.(\d+)(?:\.(\d+))?$")


def version(tag):
    m = STABLE.match(tag)
    if not m:
        return None
    return tuple(int(g) for g in m.groups() if g is not None)


def pick_tag(upstream, fork_tags):
    stable = [
        (v, r["tag_name"])
        for r in upstream
        if not r.get("draft") and not r.get("prerelease") and (v := version(r["tag_name"]))
    ]
    if not stable:
        return None
    newest, tag = max(stable)
    if newest < FLOOR:
        return None
    fork = [v for t in fork_tags if (v := version(t))]
    if fork and max(fork) >= newest:
        return None
    return tag


def main():
    with open(sys.argv[1]) as f:
        upstream = json.load(f)
    with open(sys.argv[2]) as f:
        fork_tags = f.read().split()
    tag = pick_tag(upstream, fork_tags)
    if tag:
        print(tag)


if __name__ == "__main__":
    main()
