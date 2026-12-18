"""The repository's Markdown links follow docs/dev/link-rules.ja.md: none broken, each to the page's own language, and a
page with a counterpart in the other language links to it in the one form under the title, an English page marks
a Japanese-only page with (Japanese), pages are named in words and folders are reached through their README
(tools/docs/check_links.py)."""
import pathlib
import subprocess
import sys

REPO = pathlib.Path(__file__).resolve().parents[2]


def test_doc_links():
    run = subprocess.run([sys.executable, str(REPO / "tools/docs/check_links.py")], capture_output=True, text=True)
    assert run.returncode == 0, run.stdout[-4000:]
