"""docs/reference/libraries(.ja).md lists every bundled library once, in both languages."""
import pathlib
import re

import pytest

REPO = pathlib.Path(__file__).resolve().parents[2]
LIBRARIES = sorted(p.parent.name for p in (REPO / "libraries").glob("*/library.properties"))


@pytest.mark.parametrize("page,readme", [("libraries.ja.md", "README.ja.md"), ("libraries.md", "README.md")])
def test_every_library_is_listed_once(page, readme):
    text = (REPO / "docs" / "reference" / page).read_text(encoding="utf-8")
    listed = re.findall(rf"^\| \[(\w+)\]\(\.\./\.\./libraries/\1/{re.escape(readme)}\)", text, re.M)
    assert sorted(listed) == LIBRARIES
