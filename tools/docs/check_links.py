"""Check the repository's Markdown links (docs/link-rules.ja.md).

    python tools/docs/check_links.py            # every problem, then a count per kind
    python tools/docs/check_links.py --summary  # the counts only
    python tools/docs/check_links.py --fix      # point language links at the page's own language

Kinds:
  broken     a relative link whose file does not exist
  language   a Japanese page (*.ja.md) linking to an English page that has a Japanese version, or an English page
             linking to a Japanese page that has an English version
  pair       a page with a counterpart in the other language that does not link to it
Links to the web, to anchors in the same page and into work/ are not checked.
"""
import argparse
import pathlib
import re
import sys

REPO = pathlib.Path(__file__).resolve().parents[2]
SKIP_DIRS = {".git", ".tools", ".claude", "work", "node_modules", ".venv", "vendor", "__pycache__"}
LINK = re.compile(r"(?<!!)\[[^\]]*\]\(([^)\s]+)(?:\s+\"[^\"]*\")?\)")


def pages():
    for p in REPO.rglob("*.md"):
        if not SKIP_DIRS.intersection(p.relative_to(REPO).parts):
            yield p


def is_ja(p):
    return p.name.endswith(".ja.md")


def counterpart(p):
    """The other language's version of a page, or None when it has none."""
    other = p.with_name(p.name[:-len(".ja.md")] + ".md") if is_ja(p) else p.with_name(p.name[:-len(".md")] + ".ja.md")
    return other if other.exists() else None


def check(page):
    text = page.read_text(encoding="utf-8")
    # Code spans and fenced blocks hold examples, not links.
    text = re.sub(r"```.*?```", "", text, flags=re.S)
    text = re.sub(r"`[^`\n]*`", "", text)
    out = []
    targets = set()
    for m in LINK.finditer(text):
        href = m.group(1)
        if re.match(r"^[a-z][a-z0-9+.-]*:", href) or href.startswith("#"):
            continue
        path = href.split("#", 1)[0]
        if not path:
            continue
        target = (page.parent / path).resolve()
        if "work" in target.relative_to(REPO).parts if target.is_relative_to(REPO) else False:
            continue
        line = text.count("\n", 0, m.start()) + 1
        if not target.exists():
            out.append(("broken", line, href))
            continue
        targets.add(target)
        own = counterpart(page)
        if target.suffix == ".md" and target != page and (own is None or target != own.resolve()):
            if is_ja(page) and not is_ja(target) and counterpart(target):
                out.append(("language", line, f"{href} (a Japanese page links to the English one)"))
            elif not is_ja(page) and is_ja(target) and counterpart(target):
                out.append(("language", line, f"{href} (an English page links to the Japanese one)"))
    other = counterpart(page)
    if other and other.resolve() not in targets:
        out.append(("pair", 1, f"no link to {other.name}"))
    return out


def fix(page):
    """Rewrite the page's language links to the same language's version; the count."""
    text = page.read_text(encoding="utf-8")
    n = 0

    def repl(m):
        nonlocal n
        href = m.group(1)
        if re.match(r"^[a-z][a-z0-9+.-]*:", href) or href.startswith("#"):
            return m.group(0)
        path, _, anchor = href.partition("#")
        target = (page.parent / path).resolve()
        own = counterpart(page)
        if not path.endswith(".md") or not target.exists() or target == page.resolve() or \
                (own is not None and target == own.resolve()):
            return m.group(0)
        if is_ja(page) and not is_ja(target) and counterpart(target):
            new = path[:-len(".md")] + ".ja.md"
        elif not is_ja(page) and is_ja(target) and counterpart(target):
            new = path[:-len(".ja.md")] + ".md"
        else:
            return m.group(0)
        n += 1
        return m.group(0).replace(href, new + ("#" + anchor if anchor else ""), 1)

    # Only outside code: split on fences and code spans, rewrite the prose parts.
    parts = re.split(r"(```.*?```|`[^`\n]*`)", text, flags=re.S)
    parts = [p if i % 2 else LINK.sub(repl, p) for i, p in enumerate(parts)]
    if n:
        page.write_text("".join(parts), encoding="utf-8")
    return n


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--summary", action="store_true")
    ap.add_argument("--fix", action="store_true")
    args = ap.parse_args()
    if args.fix:
        print("rewritten:", sum(fix(p) for p in sorted(pages())))
    counts = {}
    for page in sorted(pages()):
        for kind, line, what in check(page):
            counts[kind] = counts.get(kind, 0) + 1
            if not args.summary:
                print(f"{page.relative_to(REPO)}:{line}: {kind}: {what}")
    for kind in ("broken", "language", "pair"):
        print(f"{kind}: {counts.get(kind, 0)}")
    return 1 if counts else 0


if __name__ == "__main__":
    sys.exit(main())
