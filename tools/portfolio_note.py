"""The message for PORTFOLIO after a release: whether the corpus changed (with web/CHANGELOG.md's entry), and the
release itself, with its date, its link and its notes as GitHub published them. Prints it; the SEEK thread sends it.
Run: python -I tools/portfolio_note.py [X.Y.Z]   (the version in src/version.h by default)"""
import json, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def run(*args):
    r = subprocess.run(args, cwd=ROOT, capture_output=True, text=True, encoding="utf-8")
    if r.returncode:
        raise SystemExit(f"{' '.join(args)}: {r.stderr.strip()}")
    return r.stdout.strip()


version = sys.argv[1] if len(sys.argv) > 1 else re.search(r'SEEK_VERSION "([\d.]+)"', open(os.path.join(ROOT, "src", "version.h"), encoding="utf-8").read()).group(1)
tag = "v" + version
rel = json.loads(run("gh", "release", "view", tag, "--repo", "SynrgStudio/seek", "--json", "body,publishedAt,url"))
tags = run("git", "tag", "--list", "v*", "--sort=-v:refname").split()
before = tags[tags.index(tag) + 1] if tag in tags and tags.index(tag) + 1 < len(tags) else None
head = run("git", "rev-parse", "--short", "HEAD")
# the corpus: what web/ got since the release before, and the entry web/CHANGELOG.md wrote for it
changed = run("git", "diff", "--name-only", f"{before}..HEAD", "--", "web") if before else "web"
corpus = ""
if changed:
    log = open(os.path.join(ROOT, "web", "CHANGELOG.md"), encoding="utf-8").read().replace("\r\n", "\n")
    entry = re.search(r"\n(## .+?)(?=\n## |\Z)", log, re.S)
    corpus = f"corpus seek actualizado · commit {head} · cambió:\n{entry.group(1).strip() if entry else '(see web/CHANGELOG.md)'}\n\n"
else:
    corpus = f"corpus seek sin cambios en esta versión (commit {head})\n\n"
sys.stdout.reconfigure(encoding="utf-8")
print(corpus + f"release seek {version} · {rel['publishedAt'][:10]} · {rel['url']}\n\n{rel['body'].strip()}")
