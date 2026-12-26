"""Check the repository's Markdown links (docs/dev/link-rules.ja.md).

    python tools/docs/check_links.py            # every problem, then a count per kind
    python tools/docs/check_links.py --summary  # the counts only
    python tools/docs/check_links.py --fix      # point language links at the page's own language, put the counterpart
                                                # link in its form, add (Japanese), name pages by title, link READMEs

Kinds:
  broken     a relative link whose file does not exist
  language   a Japanese page (*.ja.md) linking to an English page that has a Japanese version, or an English page
             linking to a Japanese page that has an English version
  pair       a page with a counterpart in the other language that does not link to it
  pairform   the link to the counterpart is not the line `[English](X.md)` / `[日本語](X.ja.md)` right under the title
  mark       an English page links to a Japanese-only page without " (Japanese)" right after the link
  pathtext   a link to a page whose text is a file name (`[usb.ja.md](usb.ja.md)`): the text is the page's name in words
  folder     a link to a folder that has a README: link the README in the page's language
  anchor     a link to a heading (`page.md#heading`, `#heading`) that the page does not have, by GitHub's rule
Links to the web and into work/ are not checked.
"""
import argparse
import os
import pathlib
import re
import sys
import urllib.parse

REPO = pathlib.Path(__file__).resolve().parents[2]
SKIP_DIRS = {".git", ".tools", ".claude", "work", "node_modules", ".venv", "vendor", "__pycache__"}
LINK = re.compile(r"(?<!!)\[[^\]]*\]\(([^)\s]+)(?:\s+\"[^\"]*\")?\)")


def pages():
    for folder, dirs, files in os.walk(REPO):   # pruned on the way down: .tools and the worktrees hold 100,000 folders
        dirs[:] = [d for d in dirs if d not in SKIP_DIRS]
        for name in files:
            if name.endswith(".md"):
                yield pathlib.Path(folder, name)


def is_ja(p):
    return p.name.endswith(".ja.md")


def counterpart(p):
    """The other language's version of a page, or None when it has none."""
    other = p.with_name(p.name[:-len(".ja.md")] + ".md") if is_ja(p) else p.with_name(p.name[:-len(".md")] + ".ja.md")
    return other if other.exists() else None


FENCE = re.compile(r"^(?: {0,3}|[ \t]+)```.*?^[ \t]*```", re.S | re.M)
ANCHORS = {}


def slug(heading):
    """GitHub's anchor of a heading: markup off, lower case, all but letters, digits, `_`, `-` and spaces off,
    spaces to `-`."""
    text = re.sub(r"!?\[([^\]]*)\]\([^)]*\)", r"\1", heading)      # a link is its text
    text = re.sub(r"<[^>]+>", "", text) if "`" not in text else text
    text = re.sub(r"(?<![\w])\*+|\*+(?![\w])", "", text)
    return re.sub(r"[^\w\- ]", "", text.strip().lower()).replace(" ", "-")


def anchors(page):
    """Every anchor of a page: its headings (a repeated one gets -1, -2) and its HTML ids."""
    if page not in ANCHORS:
        text = FENCE.sub("", page.read_text(encoding="utf-8"))
        found, seen = set(re.findall(r"<a (?:name|id)=\"([^\"]+)\"", text)), {}
        for m in re.finditer(r"^ {0,3}#{1,6}[ \t]+(.*?)[ \t]*#*[ \t]*$", text, re.M):
            s = slug(m.group(1))
            n = seen.get(s, 0)
            seen[s] = n + 1
            found.add(f"{s}-{n}" if n else s)
        ANCHORS[page] = found
    return ANCHORS[page]


def check(page):
    text = page.read_text(encoding="utf-8")
    # Code spans and fenced blocks hold examples, not links (the line numbers stay).
    text = FENCE.sub(lambda m: "\n" * m.group(0).count("\n"), text)
    text = re.sub(r"`[^`\n]*`", "", text)
    out = []
    targets = set()
    for m in LINK.finditer(text):
        href = m.group(1)
        if re.match(r"^[a-z][a-z0-9+.-]*:", href):
            continue
        path, _, anchor = href.partition("#")
        if not path:
            if urllib.parse.unquote(anchor) not in anchors(page):
                out.append(("anchor", text.count("\n", 0, m.start()) + 1, href))
            continue
        target = (page.parent / path).resolve()
        if "work" in target.relative_to(REPO).parts if target.is_relative_to(REPO) else False:
            continue
        line = text.count("\n", 0, m.start()) + 1
        if target.is_dir() and (target / "README.md").exists():
            out.append(("folder", line, href))
        if not target.exists():
            out.append(("broken", line, href))
            continue
        targets.add(target)
        if anchor and target.suffix == ".md" and urllib.parse.unquote(anchor) not in anchors(target):
            out.append(("anchor", line, href))
        own = counterpart(page)
        if target.suffix == ".md" and target != page and (own is None or target != own.resolve()):
            if is_ja(page) and not is_ja(target) and counterpart(target):
                out.append(("language", line, f"{href} (a Japanese page links to the English one)"))
            elif not is_ja(page) and is_ja(target) and counterpart(target):
                out.append(("language", line, f"{href} (an English page links to the Japanese one)"))
        if target.suffix == ".md" and target.exists() and target != page.resolve() and \
                (own is None or target != own.resolve()):
            if PATH_TEXT.fullmatch(m.group(0)[1:m.group(0).index("](")]):
                out.append(("pathtext", line, m.group(0)))
            ja_only = is_ja(target) and not counterpart(target)
            if not is_ja(page) and ja_only and not JA_MARK.match(text, m.end()):
                out.append(("mark", line, href))
            elif not is_ja(page) and not ja_only and STALE_MARK.match(text, m.end()):
                out.append(("mark", line, f"{href} has an English version: drop (Japanese)"))
    other = counterpart(page)
    if other and other.resolve() not in targets:
        out.append(("pair", 1, f"no link to {other.name}"))
    elif other and pair_line(page) is None:
        out.append(("pairform", 1, f"the link to {other.name} is not the line {pair_text(page)} under the title"))
    return out


PATH_TEXT = re.compile(r"[\w./-]+\.md")
JA_MARK = re.compile(r"\s*\(Japanese[);,]")
STALE_MARK = re.compile(r" \(Japanese\)")


def pair_text(page):
    other = counterpart(page)
    return f"[English]({other.name})" if is_ja(page) else f"[日本語]({other.name})"


def pair_line(page):
    """The index of the counterpart link's line when it is in its form right under the title, else None."""
    lines = page.read_text(encoding="utf-8").split("\n")
    title = next((i for i, x in enumerate(lines) if x.startswith("# ")), None)
    if title is None:
        return None
    i = title + 1
    while i < len(lines) and not lines[i].strip():
        i += 1
    return i if i < len(lines) and lines[i].strip() == pair_text(page) else None


def title_of(target):
    for x in target.read_text(encoding="utf-8").split("\n"):
        if x.startswith("# "):
            return x[2:].strip().replace("`", "")
    return None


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
        if path and target.is_dir() and (target / "README.md").exists():
            readme = "README.ja.md" if is_ja(page) and (target / "README.ja.md").exists() else "README.md"
            n += 1
            return m.group(0).replace(href, path.rstrip("/") + "/" + readme + ("#" + anchor if anchor else ""), 1)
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
    parts = [p if i % 2 else LINK.sub(lambda m: name_and_mark(page, m, p), p) for i, p in enumerate(parts)]
    parts = [p if i % 2 else drop_stale_marks(page, p) for i, p in enumerate(parts)]
    text = "".join(parts)
    text, k = pair_fix(page, text)
    n += k + NAMED[0]
    NAMED[0] = 0
    if text != page.read_text(encoding="utf-8"):
        page.write_text(text, encoding="utf-8")
    return n


NAMED = [0]


def name_and_mark(page, m, part):
    """A page link named by its file gets the page's title (same language only); an English page's link to a
    Japanese-only page gets " (Japanese)"."""
    href = m.group(1)
    if re.match(r"^[a-z][a-z0-9+.-]*:", href) or href.startswith("#"):
        return m.group(0)
    path = href.partition("#")[0]
    target = (page.parent / path).resolve()
    own = counterpart(page)
    if not path.endswith(".md") or not target.exists() or target == page.resolve() or \
            (own is not None and target == own.resolve()):
        return m.group(0)
    out = m.group(0)
    text = out[1:out.index("](")]
    if PATH_TEXT.fullmatch(text) and is_ja(page) == is_ja(target) and title_of(target):
        out = "[" + title_of(target) + out[out.index("]("):]
        NAMED[0] += 1
    if not is_ja(page) and is_ja(target) and not counterpart(target) and not JA_MARK.match(part, m.end()):
        out += " (Japanese)"
        NAMED[0] += 1
    return out


def drop_stale_marks(page, part):
    """An English page's " (Japanese)" after a link to a page that is English (or has an English version) goes."""
    if is_ja(page):
        return part

    def repl(m):
        path = m.group(1).partition("#")[0]
        if re.match(r"^[a-z][a-z0-9+.-]*:", m.group(1)) or not path.endswith(".md"):
            return m.group(0)
        target = (page.parent / path).resolve()
        if target.exists() and is_ja(target) and not counterpart(target):
            return m.group(0)
        NAMED[0] += 1
        return m.group(0)[:-len(" (Japanese)")]

    return re.sub(LINK.pattern + r" \(Japanese\)", repl, part)


PAIR_LABEL = re.compile(r"^\s*(?:>\s*)?(?:English|日本語|Japanese|英語|英語版|日本語版)\s*[:：]\s*(\[[^\]]*\]\(([^)]+)\))\s*$")


def pair_fix(page, text):
    """Put the counterpart link in its form, right under the title: a line that is only a labelled counterpart link
    ("English: [README.md](README.md)") is replaced. Lines with more on them are left for a person."""
    other = counterpart(page)
    if other is None or pair_line(page) is not None and text == page.read_text(encoding="utf-8"):
        return text, 0
    lines = text.split("\n")
    title = next((i for i, x in enumerate(lines) if x.startswith("# ")), None)
    if title is None:
        return text, 0
    found = None
    for i, x in enumerate(lines):
        mm = PAIR_LABEL.match(x)
        if (mm and mm.group(2).lstrip("./") == other.name) or x.strip() == pair_text(page):
            found = i
            break
    if found is None:
        return text, 0
    i = title + 1
    while i < len(lines) and not lines[i].strip():
        i += 1
    if found == i and lines[i].strip() == pair_text(page):
        return text, 0
    del lines[found]
    if found > 0 and found < len(lines) and not lines[found - 1].strip() and not lines[found].strip():
        del lines[found]
    lines[title + 1:title + 1] = ["", pair_text(page)]
    j = title + 3
    while j < len(lines) and not lines[j].strip():
        del lines[j]
    lines.insert(j, "")
    return "\n".join(lines), 1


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
    for kind in ("broken", "language", "pair", "pairform", "mark", "pathtext", "folder", "anchor"):
        print(f"{kind}: {counts.get(kind, 0)}")
    return 1 if counts else 0


if __name__ == "__main__":
    sys.exit(main())
