"""Check release downloads, the README links, source parts and their signed checksum list."""

import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch
from xml.etree import ElementTree


ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "packaging/release"))
import assets
import prepare


class ReleaseAssets(unittest.TestCase):
    def setUp(self):
        self.version = assets.project_version()
        self.names = assets.installers(self.version)

    def test_freebsd_package_revisions(self):
        self.assertEqual(assets.installers("4.1.3")["freebsd15"], "crumbwriter-4.1.3_3-FreeBSD-15-amd64.pkg")
        names = assets.installers("4.0")
        self.assertEqual(names["freebsd15"], "crumbwriter-4.0_3-FreeBSD-15-amd64.pkg")
        self.assertEqual(names["freebsd14"], "crumbwriter-4.0-FreeBSD-14-amd64.pkg")
        self.assertEqual(assets.installers("3.3")["freebsd15"], "crumbwriter-3.3-FreeBSD-15-amd64.pkg")

    def test_linux_release_transition(self):
        previous = assets.installers("4.0")
        self.assertEqual({key for key, name in previous.items() if name.endswith(".deb")},
                         {"ubuntu24.04", "ubuntu26.04", "debian13"})
        self.assertNotIn("flatpak", previous)
        current = assets.installers("4.1.3")
        self.assertEqual(current["flatpak"], "CrumbWriter-4.1.3-Linux-x86_64.flatpak")
        self.assertFalse(any(name.endswith(".deb") for name in current.values()))
        self.assertIn("flatpak-runtime-sources", prepare.SOURCE_PACKAGES)

    def test_flatpak_desktop_identity(self):
        app_id = "org.thecrumbs.CrumbWriter"
        recipe = ROOT / "packaging/flatpak"
        manifest = json.loads((recipe / f"{app_id}.json").read_text())
        metadata = ElementTree.parse(recipe / f"{app_id}.metainfo.xml.in")
        self.assertEqual(manifest["app-id"], app_id)
        self.assertEqual(metadata.findtext("id"), app_id)
        self.assertEqual(metadata.findtext("launchable"), f"{app_id}.desktop")
        self.assertEqual(manifest["command"], "crumbwriter")
        self.assertTrue((ROOT / "data" / f"{app_id}.desktop").is_file())

    def test_readme_navigation(self):
        readme = (ROOT / "README.md").read_text(encoding="utf-8")
        attribution = "Created and directed by **Alfredo Llaquet-Alsina**. Implemented by **ChatGPT**."
        self.assertIn(f"# Crumb Writer\n\n{attribution}\n\n", readme)
        headings = re.findall(r"^## (.+)$", readme, re.MULTILINE)
        self.assertEqual(headings[-1], "Nerd Section")
        self.assertLess(headings.index("Contents"), headings.index("Download Crumb Writer"))
        self.assertLess(headings.index("Download Crumb Writer"), headings.index("Nerd Section"))

        anchors = set()
        for heading in re.findall(r"^#{1,6} (.+)$", readme, re.MULTILINE):
            anchor = re.sub(r"[^\w -]", "", heading.lower()).replace(" ", "-")
            self.assertNotIn(anchor, anchors, heading)
            anchors.add(anchor)
        for target in re.findall(r"\]\(#([^)]+)\)", readme):
            self.assertIn(target, anchors, "Internal link must work on GitHub and in offline Help")

    def test_download_links(self):
        readme = (ROOT / "README.md").read_text(encoding="utf-8")
        notes = subprocess.check_output([sys.executable, assets.__file__, "notes", "owner/project",
                                         f"v{self.version}"], text=True)
        # The table describes published binaries. Development test packages may
        # precede the first public release of their source version.
        table = readme.split("## Download Crumb Writer", 1)[1].split("\n## ", 1)[0]
        download_rows = [line for line in table.splitlines() if line.startswith("| ")][2:]
        versions = set(re.findall(r"/releases/download/v([0-9.]+)/", "\n".join(download_rows)))
        if versions:
            self.assertEqual(len(versions), 1)
            published = versions.pop()
            expected = {f"[{name}](https://github.com/AlfredoLlaquet/crumbwriter/releases/download/v{published}/{name})"
                        for name in assets.installers(published).values()}
        else:
            # The tagged offline manual can identify every asset before direct URLs go live.
            published = self.version
            self.assertIn("[Crumb Writer releases](https://github.com/AlfredoLlaquet/crumbwriter/releases)", table)
            expected = {f"`{name}`" for name in self.names.values()}
        self.assertEqual({row.rsplit("|", 2)[1].strip() for row in download_rows}, expected)
        self.assertEqual(len(download_rows), len(expected))
        for name in self.names.values():
            self.assertIn(f"/releases/download/v{self.version}/{name})", notes)
        if published != self.version:
            # FreeBSD pkg revision numbers distinguish rebuilds of the same editor version.
            package = rf"crumbwriter-{re.escape(self.version)}(?:_[1-9][0-9]*)?-FreeBSD-15-amd64\.pkg"
            self.assertRegex(table, rf"(?m)^pkg install \./{package}$")

    def test_packaged_bytes(self):
        with tempfile.TemporaryDirectory() as temp:
            base = Path(temp)
            incoming, dist = base / "incoming", base / "dist"
            expected = {}
            for i, (target, name) in enumerate(self.names.items()):
                artifact = incoming / f"{target}-installer"
                artifact.mkdir(parents=True)
                expected[name] = bytes([i])
                (artifact / name).write_bytes(expected[name])
            for artifact, template in prepare.SOURCE_PACKAGES.items():
                name = template.format(version=self.version)
                folder = incoming / artifact
                folder.mkdir()
                (folder / name).write_bytes(b"123456789")
                expected[f"{name}.part001"] = b"12345678"
                expected[f"{name}.part002"] = b"9"
            with patch.object(prepare, "PART_SIZE", 8):
                prepare.collect(incoming, dist)
            self.assertEqual(set(path.name for path in dist.iterdir()), {*expected, "SHA256SUMS"})
            hashes = []
            for name, data in sorted(expected.items()):
                self.assertEqual((dist / name).read_bytes(), data)
                hashes.append(f"{hashlib.sha256(data).hexdigest()}  {name}\n")
            self.assertEqual((dist / "SHA256SUMS").read_text(encoding="ascii"), "".join(hashes))


if __name__ == "__main__":
    unittest.main()
