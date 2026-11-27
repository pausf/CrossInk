import pathlib
import re
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
from fork_sync import pick_tag  # noqa: E402

REPO = pathlib.Path(__file__).resolve().parent.parent


def rel(tag, draft=False, prerelease=False):
    return {"tag_name": tag, "draft": draft, "prerelease": prerelease}


class TestForkSync(unittest.TestCase):
    def test_returns_newest_unreleased_stable(self):
        upstream = [rel("v2.0.0"), rel("v2.1.0"), rel("v2.0.5")]
        self.assertEqual(pick_tag(upstream, ["v2.0.0"]), "v2.1.0")

    def test_first_run_returns_newest_above_floor(self):
        self.assertEqual(pick_tag([rel("v1.6.1"), rel("v2.0.0")], []), "v2.0.0")
        self.assertIsNone(pick_tag([rel("v1.6.1")], []))

    def test_ignores_prereleases_and_suffixes(self):
        upstream = [
            rel("v2.0.0"),
            rel("v2.1.0", prerelease=True),
            rel("v2.2.0", draft=True),
            rel("v2.3.0-rc"),
            rel("v2.4.0-rc3"),
        ]
        self.assertIsNone(pick_tag(upstream, ["v2.0.0"]))
        self.assertEqual(pick_tag(upstream, []), "v2.0.0")

    def test_noop_when_fork_is_current(self):
        upstream = [rel("v2.0.0"), rel("v2.1.0"), rel("v2.0.5")]
        self.assertIsNone(pick_tag(upstream, ["v2.1.0"]))
        self.assertIsNone(pick_tag(upstream, ["v2.1.0.1"]))

    def test_numeric_version_order(self):
        self.assertEqual(pick_tag([rel("v2.9.0"), rel("v2.10.0")], []), "v2.10.0")
        self.assertIsNone(pick_tag([rel("v2.0.0")], ["v2.0.0.1"]))
        self.assertEqual(pick_tag([rel("v2.0.0.1")], ["v2.0.0"]), "v2.0.0.1")

    def test_ota_default_url_points_at_fork(self):
        src = (REPO / "src/network/OtaUpdater.cpp").read_text()
        m = re.search(r'#define CROSSINK_OTA_RELEASE_URL "([^"]+)"', src)
        self.assertIsNotNone(m)
        self.assertEqual(m.group(1), "https://api.github.com/repos/pausf/CrossInk/releases/latest")

    def test_build_injects_download_endpoints(self):
        wf = (REPO / ".github/workflows/fork-sync.yml").read_text()
        self.assertIn("CROSSINK_ASSET_BASE_URL: https://crossink-languages.s3.us-east-1.amazonaws.com/v1/", wf)
        self.assertIn("CROSSINK_FONT_BASE_URL: http://crossink-fonts.s3.us-east-1.amazonaws.com/", wf)


if __name__ == "__main__":
    unittest.main()
