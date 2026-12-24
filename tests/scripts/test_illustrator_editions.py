"""plugin/illustrator-probe: a build for Illustrator 2026 and one for 2027 never share a folder.
Needs no build and no SDK: it reads the project files that build_region_native.py builds."""
import re
import unittest
from pathlib import Path

PROBE = Path(__file__).resolve().parents[2] / "plugin/illustrator-probe"


class IllustratorEditions(unittest.TestCase):
    def test_every_project_writes_into_its_edition(self):
        script = (PROBE / "build_region_native.py").read_text(encoding="utf-8")
        projects = {"RegionProbe", *re.findall(r"'(\w+Tests)', '[\w-]+'", script)}
        self.assertEqual(len(projects), 5)
        for name in projects:
            folders = re.findall(r"<OutDir>(.*?)</OutDir>", (PROBE / f"{name}.vcxproj").read_text(encoding="utf-8"))
            self.assertEqual(len(folders), 1, name)
            self.assertTrue(folders[0].endswith("$(RegionEdition)\\"), f"{name} writes into {folders[0]}")


if __name__ == "__main__":
    unittest.main()
