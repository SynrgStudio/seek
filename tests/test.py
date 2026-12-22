"""Seek's tests: the tools on test files in %TEMP%\\seek-test, and the MCP protocol over stdio through a background
process of their own (SEEK_HOME points it at the test folder, so the one the user's agents talk to is left alone).
Outside that folder they only read. Run: python -I tests\\test.py"""
import io, json, os, re, shutil, subprocess, sys, time, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
EXE = os.path.join(os.path.dirname(HERE), "build", "seek.exe")
TMP = os.environ["TEMP"]
ROOT = os.path.join(TMP, "seek-test")
os.environ["SEEK_HOME"] = os.path.join(TMP, "seek-test-home")  # every seek.exe started from here: its files and its daemon
os.environ["SEEK_JOLT_HOME"] = os.path.join(TMP, "seek-test-jolt")  # what Jolt learned (usage.txt, picks.txt): the tests' own
CI = bool(os.environ.get("CI"))  # GitHub's machines: no Jolt, and maybe no PDF text filter
fails = 0
sys.stdout.reconfigure(errors="replace")  # a check's detail may hold what the console can't show


def check(name, ok, detail=""):
    global fails
    print(("PASS  " if ok else "FAIL  ") + name + ("" if ok else "\n      " + detail.replace("\n", "\n      ")[:1500]))
    fails += 0 if ok else 1


def cli(tool, args, via="--cli"):
    r = subprocess.run([EXE, via, tool, json.dumps(args)], capture_output=True, timeout=120)
    return r.returncode, r.stdout.decode("utf-8", "replace")


def put(rel, data):
    p = os.path.join(ROOT, rel)
    os.makedirs(os.path.dirname(p), exist_ok=True)
    open(p, "wb").write(data if isinstance(data, bytes) else data.encode("utf-8"))
    return p


def docx(text):
    b = io.BytesIO()
    with zipfile.ZipFile(b, "w") as z:
        z.writestr("[Content_Types].xml", '<?xml version="1.0"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types">'
                   '<Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/>'
                   '<Default Extension="xml" ContentType="application/xml"/>'
                   '<Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/></Types>')
        z.writestr("_rels/.rels", '<?xml version="1.0"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
                   '<Relationship Id="r1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>')
        z.writestr("word/document.xml", '<?xml version="1.0"?><w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main">'
                   '<w:body><w:p><w:r><w:t>' + text + '</w:t></w:r></w:p></w:body></w:document>')
    return b.getvalue()


def pdf(text):
    """A one-page PDF with that text, written by hand (no library): enough for Windows' PDF filter."""
    stream = f"BT /F1 24 Tf 72 700 Td ({text}) Tj ET".encode("latin-1")
    objs = [b"<< /Type /Catalog /Pages 2 0 R >>", b"<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
            b"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Contents 4 0 R /Resources << /Font << /F1 5 0 R >> >> >>",
            b"<< /Length %d >>\nstream\n" % len(stream) + stream + b"\nendstream",
            b"<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>"]
    out = bytearray(b"%PDF-1.4\n")
    offsets = []
    for i, o in enumerate(objs, 1):
        offsets.append(len(out))
        out += b"%d 0 obj\n" % i + o + b"\nendobj\n"
    xref = len(out)
    out += b"xref\n0 %d\n0000000000 65535 f \n" % (len(objs) + 1)
    for off in offsets:
        out += b"%010d 00000 n \n" % off
    out += b"trailer\n<< /Size %d /Root 1 0 R >>\nstartxref\n%d\n%%%%EOF\n" % (len(objs) + 1, xref)
    return bytes(out)


subprocess.run([EXE, "--stop"], timeout=60)  # the test daemon of a run that stopped halfway
shutil.rmtree(ROOT, ignore_errors=True)
shutil.rmtree(os.environ["SEEK_HOME"], ignore_errors=True)
os.makedirs(os.path.join(ROOT, "repo", ".git"))
os.makedirs(os.environ["SEEK_HOME"])
put("docs/lease.pdf", pdf("The brown fox signs the lease for the burrow"))
put("repo/.gitignore", "build/\n*.log\n!keep.log\n")
put("repo/src/engine.cpp", "int Engine() {\n    // the quick brown fox\n    return 42;\n}\nvoid RenderFrame() {}\n")
put("repo/src/engine.h", "int Engine();\nvoid RenderFrame();\n")
put("repo/src/notes_utf16.txt", "﻿brown fox in utf-16\n".encode("utf-16-le"))
put("repo/src/cancion.txt", "la canción del zorro marrón\n".encode("cp1252"))
put("repo/build/out.txt", "brown fox in an ignored folder\n")
put("repo/debug.log", "brown fox in an ignored file\n")
put("repo/keep.log", "brown fox kept by a ! rule\n")
put("repo/node_modules/pkg/index.js", "brown fox in dependencies\n")
put("repo/blob.bin", b"brown fox\x00\x01\x02 in a binary")
put("repo/many.txt", "".join(f"line {i} needle\n" for i in range(60)))
put("docs/contract.docx", docx("The tenant pays the brown fox fee every month"))
put("docs/Informe Final 2026.txt", "informe\n")
put("repo/src/.gitignore", "generated.txt\n*.tmp\nscratch/\n")  # no "!" rules: looked up, not matched one by one
put("repo/src/generated.txt", "brown fox generated\n")
put("repo/src/x.tmp", "brown fox in a temp file\n")
put("repo/src/scratch/a.txt", "brown fox in a scratch folder\n")
put("repo/src/sub/scratch", "brown fox in a file named like an ignored folder\n")
put("repo/big.txt", "filler line\n" * 3000 + "the needle at the end of a long file\n")
put("repo/order/a.txt", "ordermark\n")
put("repo/order/z.txt", "ordermark\n")
put("repo/order/sub/m.txt", "ordermark\n")
put("repo/.git/info/exclude", "excluded_dir/\n")
put("repo/excluded_dir/x.txt", "brown fox left out by info/exclude\n")
put("repo/.ignore", "dotignored.txt\n")
put("repo/dotignored.txt", "brown fox left out by .ignore\n")
put("repo/table.md", "| a | b |\n|---|---|\n")
for i in range(25):
    put(f"pages/pagefile {i:02}.txt", "page\n")
put("elsewhere/pagefile 99.txt", "page\n")  # the same name outside pages: left out by "pages\ pagefile"
lines_with = lambda n, word, at: "".join(f"row {i}{' ' + word if i in at else ''}\n" for i in range(1, n + 1))
put("ctx/near.txt", lines_with(30, "marker", {13, 15}))  # closer than twice the context
put("ctx/dense.txt", lines_with(20, "tick", {5, 6, 8, 9}))  # four in five lines
put("ctx/apart.txt", lines_with(30, "spot", {3, 20}))
put("ctx/long.txt", "short\n" + "a" * 100 + ("needle7" + "b" * 263) * 6 + "\nshort\n")  # one line of 1,720 characters
RS = ["// a header", "pub fn short_one() -> u32 {", "    1", "}", "", "pub fn target_fn(", "    a: u32,", "    b: u32,", ") -> u32 {",
      "    let mut x = a + b;", "    if x > 10 {", "        x -= 1;", "    }", ""] + [f"    x += {i};" for i in range(40)] + ["    x", "}", "",
      "fn after_target() -> u32 {", "    2", "}"]
put("blocks/code.rs", "\n".join(RS) + "\n")
for n in ("Archer Male 2.txt", "Archer Female 2.txt", "Archer Male 3.txt", "deeper/Archer Male 2.txt"):
    put("phrases/" + n, "x\n")
put("jolt/a/twin_name.txt", "x\n")
put("jolt/b/twin_name.txt", "x\n")
JOLT = os.environ["SEEK_JOLT_HOME"]
shutil.rmtree(JOLT, ignore_errors=True)
os.makedirs(JOLT)
later = int(time.time()) + 5  # Jolt's times are seconds; after the files were made
with open(os.path.join(JOLT, "usage.txt"), "w", encoding="utf-8") as f:  # a folder (3 columns) and a file (4)
    f.write(f"# Jolt usage\n1\t{later}\t{os.path.join(ROOT, 'repo')}\n2\t{later}\t{os.path.join(ROOT, 'jolt', 'b', 'twin_name.txt')}\tfile\n")
with open(os.path.join(JOLT, "picks.txt"), "w", encoding="utf-8") as f:  # what was chosen in Ctrl+P for what was typed
    f.write(f"3\t{later}\ttwin\t{os.path.join(ROOT, 'jolt', 'a', 'twin_name.txt')}\n")
put("blocks/code.cpp", "int helper() { return 1; }\n\nvoid target_cpp(int a)\n{\n    if (a) {\n        a++;\n    }\n}\n\nint other() { return 2; }\n")
put("blocks/code.py", "class A:\n    def target_py(self, x):\n        y = x + 1\n\n        return y\n\n    def other(self):\n        pass\n")
put("blocks/code.rb", "def target_rb(x)\n  x + 1\nend\n\ndef other_rb\nend\n")
put("blocks/huge.rs", "fn huge_block() {\n" + "".join(f"    step({i});\n" for i in range(400)) + "}\n")
rows = ["filler"] * 2500000  # 17.5 MB: over what grep reads whole; given directly, it is read in parts of 8 MB
rows[1198370] = "needle a, the last whole line of the first part"  # line 1198371: waits for its context after
rows[1198371] = "needle b, the line the first part ends in"  # line 1198372: its bytes are in both parts
rows[1250000] = "needle c, in the middle"  # line 1250001
put("bigs/huge.log", "\n".join(rows) + "\nneedle d, at the end")  # line 2500001, with no line break after it
put("bigs/small.log", "filler\n")

S = ROOT
# ---- find, scoped to the test folder (walked: it was created after the index)
code, out = cli("find", {"query": "engine", "path": S})
check("find: by name in a folder", "repo\\src\\engine.cpp" in out and "repo\\src\\engine.h" in out, out)
code, out = cli("find", {"query": "informe final", "path": S})
check("find: two words", "Informe Final 2026.txt" in out, out)
code, out = cli("find", {"query": "engnie", "path": S})
check("find: a typo still finds it", "engine" in out and "close to what was typed" in out, out)
code, out = cli("find", {"query": ".docx", "path": S})
check("find: by extension", "contract.docx" in out and "engine" not in out, out)
code, out = cli("find", {"query": "*.cpp", "path": S, "summary": True})
check("find: summary counts", "By area" in out and "By extension" in out, out)
code, out = cli("find", {"query": "zzzqqqxxx", "path": S})
check("find: nothing says so", out.startswith("Nothing named like"), out)
for n in ("WhiteOak_Shelf.png", "Wide_Oval_Lamp_Frame.png", "Wolf_Statue.fbx"):
    put("assets/" + n, "")
code, out = cli("find", {"query": "wolf", "path": S + "\\assets"})
check("find: a short word's letters scattered along a name aren't a match", "Wolf_Statue.fbx" in out and "WhiteOak_Shelf" not in out, out)
check("find: initials still are", "Wide_Oval_Lamp_Frame.png" in out, out)
put("rank/downloads/Boar.stl", "solid x\n")
for i in range(6):
    put("rank/build/profiles/bambulab-polaris-5-5-%d.toml" % i, "x=1\n")
code, out = cli("find", {"query": "Boar stl", "path": S + "\\rank", "near": S + "\\rank\\build\\profiles", "limit": 3})
check("find: a name with every word whole comes before loose matches that what the user does lifts", out.splitlines()[1:2] and out.splitlines()[1].startswith("downloads\\Boar.stl  ")
      and "polaris" in out, out)
put("snow/Snowflake1.png", "")
put("snow/Owlf_Den.png", "")
code, out = cli("find", {"query": "wolf", "path": S + "\\snow"})
check("find: letters swapped twice are close to what was typed, not 100%", "Snowflake1.png  ·  0 B  ·  modified just now  ·  close to what was typed: 75%" in out
      and "Owlf_Den.png  ·  0 B  ·  modified just now  ·  close to what was typed: 87%" in out, out)
put("snow/q_x1z_y9q_w3k_p0j.txt", "")
code, out = cli("find", {"query": "qzyw", "path": S + "\\snow"})
check("find: with only letters scattered along names, nothing is named like it", out.startswith('Nothing named like "qzyw"') and "most likely by chance" in out
      and "q_x1z_y9q_w3k_p0j.txt" in out and "matches" not in out, out)


def names(out):  # the results of a find answer, without its header and its "more" line
    return [l.split("  ")[0] for l in out.splitlines()[1:] if l and not l.startswith("(")]


PAGES = {"query": "pages\\ pagefile", "path": S}  # the path part leaves one out: it isn't counted either
code, out = cli("find", dict(PAGES, limit=10))
page1 = names(out)
check("find: a first page says how to get the next", "25 matches, the best 10:" in out and "(15 more: offset=10 " in out and len(page1) == 10, out)
code, out = cli("find", dict(PAGES, limit=10, offset=10))
page2 = names(out)
check("find: offset gives the next page", "25 matches, 11 to 20:" in out and "offset=20 " in out and len(page2) == 10, out)
code, out = cli("find", dict(PAGES, limit=10, offset=20))
page3 = names(out)
check("find: the last page says no more", "25 matches, 21 to 25:" in out and "more" not in out and len(page3) == 5, out)
code, out = cli("find", dict(PAGES, limit=25))
check("find: the pages are the whole list, in order", page1 + page2 + page3 == names(out), out)
check("find: limit at the count shows them all, no more", out.splitlines()[0].endswith("25 matches:") and "more" not in out, out)
code, out = cli("find", dict(PAGES, offset=30))
check("find: an offset past the end says so", "offset 30 is past the last one" in out, out)
code, out = cli("find", dict(PAGES, summary=True))
check("find: summary counts what it shows", out.splitlines()[0].endswith(": 25 matches.") and "about" not in out, out)
code, out = cli("find", {"query": ".gitignore", "path": S})
check("find: a dotfile by its own name", "repo\\.gitignore" in out and "repo\\src\\.gitignore" in out, out)
put("dotfolders/proj/.vscode/settings.json", "{}")
put("dotfolders/proj/app.vscode", "")
code, out = cli("find", {"query": ".vscode", "path": S + "\\dotfolders"})
check("find: a folder by its own dot name, and files with that extension", "proj\\.vscode\\" in out and "app.vscode" in out and "2 matches" in out, out)
code, out = cli("find", {"query": ".vscode", "path": S + "\\dotfolders", "type": "folder"})
check("find: the dot folder alone, with type folder", "proj\\.vscode\\" in out and "app.vscode" not in out, out)
shutil.rmtree(os.path.join(S, "dotfolders"))
code, out = cli("find", {"query": "src/engine.cpp", "path": S})
check("find: a path with the name at its end", "repo\\src\\engine.cpp" in out and "engine.h" not in out, out)
code, out = cli("find", {"query": "src/*.h", "path": S})
check("find: a path with a wildcard at its end", "repo\\src\\engine.h" in out and "engine.cpp" not in out, out)
code, out = cli("find", {"query": "src/", "path": S})
check("find: a path alone asks for a name", code != 0 and "where to look" in out, out)
for n in ["Alpha.stl", "Beta Gamma.stl", "Delta.stl", "Alpha.txt", "Alphabet.stl"]:
    put("braces/" + n, "")
code, out = cli("find", {"query": "{Alpha,Beta Gamma} .stl", "path": S + "\\braces"})
check("find: braces alone are one of those names, spaces and all", "2 matches" in out and "Alpha.stl" in out and "Beta Gamma.stl" in out, out)
code, out = cli("find", {"query": "{alpha,delta}", "path": S + "\\braces"})
check("find: braces alone, without an extension", "3 matches" in out and "Alpha.txt" in out and "Alphabet" not in out, out)
code, out = cli("find", {"query": "{alpha,beta gamma}.stl", "path": S + "\\braces"})
check("find: braces in a whole-name wildcard can have a space", "2 matches" in out and "Beta Gamma.stl" in out, out)
shutil.rmtree(os.path.join(S, "braces"))
for i in range(2100):  # more than a search keeps, all shallower than the one asked for
    put("crowd/c%04d.qzp" % i, "")
put("crowd/deepspot/a/b/c/wanted.qzp", "")
code, out = cli("find", {"query": "deepspot/ .qzp", "path": S})
check("find: a folder and an extension finds what is deep among thousands", "deepspot\\a\\b\\c\\wanted.qzp" in out and "1 match" in out, out)
shutil.rmtree(os.path.join(S, "crowd"))
code, out = cli("find", {"query": '"Archer Male 2.txt"', "path": S + "\\phrases"})
check("find: a name in quotes is found as typed, and only that", names(out) == ["Archer Male 2.txt", "deeper\\Archer Male 2.txt"], out)
code, out = cli("find", {"query": '"male 2"', "path": S + "\\phrases"})
check("find: a phrase in quotes is whole words: not inside a longer one", "Female" not in out and "Archer Male 2.txt" in out and "Male 3" not in out, out)
code, out = cli("find", {"query": 'archer "male 3"', "path": S + "\\phrases"})
check("find: words and a phrase together", names(out) == ["Archer Male 3.txt"], out)
code, out = cli("find", {"query": '"male 4"', "path": S + "\\phrases"})
check("find: a phrase that isn't there finds nothing, not close names", out.startswith("Nothing named like"), out)
code, out = cli("find", {"query": "twin_name.txt", "path": S + "\\jolt"})
check("find: a file opened from Jolt comes first, and says so", names(out) == ["b\\twin_name.txt", "a\\twin_name.txt"] and "opened in Jolt" in out, out)
code, out = cli("find", {"query": "twin", "path": S + "\\jolt"})
check("find: what was picked in Jolt for the same text comes first", names(out)[0] == "a\\twin_name.txt" and "picked in Jolt for this" in out, out)
code, out = cli("recent", {"since": "1h", "query": "twin_name", "path": S + "\\jolt"})
check("recent: a file opened from Jolt", "b\\twin_name.txt  ·  opened in Jolt" in out, out)
code, out = cli("find", {"query": "*.{cpp,h}", "path": S})
check("find: braces in a wildcard", "engine.cpp" in out and "engine.h" in out and "notes_utf16" not in out, out)

# ---- grep
code, out = cli("grep", {"pattern": "brown fox", "path": S + "\\repo"})
check("grep: finds the text", "engine.cpp" in out and "2:     // the quick brown fox" in out, out)  # with its indentation
check("grep: other encodings", "notes_utf16.txt" in out, out)
check("grep: .gitignore folders and files", "out.txt" not in out and "debug.log" not in out, out)
check("grep: ! rule in .gitignore", "keep.log" in out, out)
check("grep: dependencies skipped", "node_modules" not in out, out)
check("grep: binaries skipped", "blob.bin" not in out, out)
code, out = cli("grep", {"pattern": "canción", "path": S + "\\repo"})
check("grep: ANSI text", "cancion.txt" in out, out)
code, out = cli("grep", {"pattern": "Engine", "path": S + "\\repo", "context": 0})
check("grep: smart case (capital = exact case)", "engine.cpp" in out and "1: int Engine() {" in out, out)
code, out = cli("grep", {"pattern": "ENGINE", "path": S + "\\repo", "case": "sensitive"})
check("grep: exact case with no match falls back to ignoring case", "ignoring case" in out and "engine.cpp" in out, out)
code, out = cli("grep", {"pattern": r"Render\w+", "path": S + "\\repo", "regex": True})
check("grep: regex", "RenderFrame" in out, out)
code, out = cli("grep", {"pattern": "Engine|RenderFrame", "path": S + "\\repo", "context": 0})
check("grep: a literal with regex signs and no match is tried as a regex", "| is a regex sign, so as a regex" in out and "5: void RenderFrame() {}" in out, out)
code, out = cli("grep", {"pattern": "zzqq|xxyy", "path": S + "\\repo"})
check("grep: nothing as a regex either says so", "Nothing as a regex either" in out, out)
put("repo/src/env.rs", 'fn main() {\n    let a = std::env::var("ABC_DEF").unwrap();\n}\n')
code, out = cli("grep", {"pattern": 'std::env::var\\("ABC', "path": S})
check("grep: an escaped parenthesis right after a word is a regex sign too", "as a regex" in out and '2:     let a = std::env::var("ABC_DEF")' in out, out)
os.remove(os.path.join(S, "repo", "src", "env.rs"))
# an escaped dot right after a word: tried as a regex too; and the lines keep their indentation, Python's nesting
put("py/tool.py", "class Tool:\n    def modal(self, context, event):\n        if event:\n            self.foo = None\n        return 1\n")
code, out = cli("grep", {"pattern": "self\\.foo = None", "path": S + "\\py\\tool.py"})
check("grep: an escaped dot right after a word is a regex sign", "\\. is a regex sign, so as a regex" in out and "4:             self.foo = None" in out, out)
code, out = cli("grep", {"pattern": "def modal", "path": S + "\\py\\tool.py", "block": True})
check("grep: matching and context lines keep their indentation", "2:     def modal(" in out and "3-         if event:" in out and "1- class Tool:" in out, out)
put("flags/a.py", 'x = "Mirror Lab"\ny = "mirror-lab"\n')
code, out = cli("grep", {"pattern": "(?i)MIRROR LAB", "path": S + "\\flags"})
check("grep: an inline (?i) is a regex sign", "(?i) is a regex sign" in out and '1: x = "Mirror Lab"' in out, out)
code, out = cli("grep", {"pattern": "(?i)mirror.?lab", "path": S + "\\flags", "context": 0})
check("grep: so is .?", "regex sign" in out and '1: x = "Mirror Lab"' in out and '2: y = "mirror-lab"' in out, out)
code, out = cli("grep", {"pattern": "(?i)ENGINE\\(\\)", "path": S + "\\repo\\src\\engine.cpp", "regex": True, "context": 0})
check("grep: a leading (?i) in a regex ignores case", "1: int Engine() {" in out, out)
code, out = cli("grep", {"pattern": "(?<=int )Engine", "path": S + "\\repo", "regex": True})
check("grep: lookbehind, not supported, says what is", code != 0 and "Lookbehind" in out and "lookahead" in out, out)
code, out = cli("grep", {"pattern": "Engine(?i)frame", "path": S + "\\repo", "regex": True})
check("grep: an inline flag past the start says where it is taken", code != 0 and "only taken at the start" in out and 'case: "insensitive"' in out, out)
code, out = cli("grep", {"pattern": "zzqq(|", "path": S + "\\repo"})
check("grep: a regex that doesn't compile says so", "Tried as a regex too" in out and "doesn't compile" in out, out)
code, out = cli("grep", {"pattern": "| a |", "path": S + "\\repo"})
check("grep: a literal | that matches stays literal", "table.md" in out and "regex sign" not in out, out)
code, out = cli("grep", {"pattern": "src\\bin", "path": S + "\\repo"})
check("grep: a backslash inside a path isn't a regex sign", "regex sign" not in out, out)
matching = lambda o: int(re.search(r": (\d+) matching line", o).group(1))
plain = cli("grep", {"pattern": "brown fox", "path": S + "\\repo", "context": 0})[1]
code, out = cli("grep", {"pattern": "brown fox", "path": S + "\\repo", "without": "//", "context": 0})
check("grep: without leaves out the lines that have that", "engine.cpp" not in out and "keep.log" in out and matching(out) == matching(plain) - 1
      and 'grep "brown fox" without "//" in' in out, out)
code, out = cli("grep", {"pattern": "brown fox", "path": S + "\\repo", "without": "utf-?16|kept", "regex": True, "context": 0})
check("grep: without as a regex", "notes_utf16" not in out and "keep.log" not in out and "engine.cpp" in out and matching(out) == matching(plain) - 2, out)
code, out = cli("grep", {"pattern": "brown fox", "path": S + "\\repo", "without": "kept(", "regex": True})
check("grep: a without regex that doesn't compile says so", code != 0 and "regex in without doesn't compile" in out, out)
code, out = cli("grep", {"pattern": "Engine", "path": S + "\\repo", "glob": "*.{cpp,h}", "context": 0})
check("grep: braces in a glob", "engine.cpp" in out and "engine.h" in out and "searched 2 files" in out, out)
code, out = cli("grep", {"pattern": "fox", "path": S + "\\repo", "glob": "*.nothing"})
check("grep: a glob that leaves every file out says so", "the glob left every file out" in out, out)
code, out = cli("grep", {"pattern": "needle", "path": S + "\\bigs\\huge.log", "context": 1})
check("grep: a file over 16 MB given directly is read in parts, the lines numbered as a whole",
      "4 matching lines in 1 file" in out and all(f"{n}: needle {w}" in out for n, w in ((1198371, "a"), (1198372, "b"), (1250001, "c"), (2500001, "d"))), out)
check("grep: and the context across the parts", "1198370- filler" in out and "1198373- filler" in out and "1250000- filler" in out and "1250002- filler" in out
      and "2500000- filler" in out, out)
code, out = cli("grep", {"pattern": "needle [ab]", "path": S + "\\bigs\\huge.log", "regex": True, "context": 0})
check("grep: a regex over a file read in parts", "2 matching lines" in out and "1198371: needle a" in out and "1198372: needle b" in out, out)
code, out = cli("grep", {"pattern": "needle", "path": S + "\\bigs"})
check("grep: a file over 16 MB met on a walk is named as not read", "wasn't read: huge.log (17 MB)" in out, out)


def numbered(out):  # the line numbers an answer writes, with ':' (a match) or '-' (context)
    return [m.groups() for m in re.finditer(r"^  (\d+)([:-]) ", out, re.M)]


code, out = cli("grep", {"pattern": "marker", "path": S + "\\ctx\\near.txt", "context": 3})
check("grep: close matches share their context, each line once",
      numbered(out) == [(str(n), ":" if n in (13, 15) else "-") for n in range(10, 19)] and "--" not in out, out)
check("grep: the header says how long it took, and 1 file", re.search(r"\(searched 1 file in \d+ ms", out) is not None, out)
code, out = cli("grep", {"pattern": "tick", "path": S + "\\ctx\\dense.txt", "context": 1})
check("grep: four matches in five lines, one block", numbered(out) == [(str(n), ":" if n in (5, 6, 8, 9) else "-") for n in range(4, 11)], out)
code, out = cli("grep", {"pattern": "spot", "path": S + "\\ctx\\apart.txt", "context": 1})
check("grep: groups that don't touch are split by --", "  4- row 4\n  --\n  19- row 19" in out, out)
code, out = cli("grep", {"pattern": "spot", "path": S + "\\ctx\\apart.txt", "context": 0})
check("grep: no -- without context", "--" not in out and len(numbered(out)) == 2, out)
B = S + "\\blocks"
sig, close = RS.index("pub fn target_fn(") + 1, len(RS) - 4  # line numbers: the signature's, and its closing brace's
code, out = cli("grep", {"pattern": "fn target_fn", "path": B + "\\code.rs", "context": 0, "block": True})
check("grep: block shows a function's whole body, signature over several lines (Rust)",
      numbered(out) == [(str(n), ":" if n == sig else "-") for n in range(sig, close + 1)] and "after_target" not in out, out)
code, out = cli("grep", {"pattern": "fn target_fn", "path": B + "\\code.rs", "before": 0, "after": 40})
check("grep: after alone, past context's 5", numbered(out) == [(str(n), ":" if n == sig else "-") for n in range(sig, sig + 41)], out)
code, out = cli("grep", {"pattern": "fn target_fn", "path": B + "\\code.rs", "before": 2, "after": 0})
check("grep: before alone", numbered(out) == [(str(sig - 2), "-"), (str(sig - 1), "-"), (str(sig), ":")], out)
code, out = cli("grep", {"pattern": "target_cpp", "path": B + "\\code.cpp", "context": 0, "block": True})
check("grep: block with the brace on the next line (C++)", [n for n, _ in numbered(out)] == [str(n) for n in range(3, 9)] and "other" not in out, out)
code, out = cli("grep", {"pattern": "helper", "path": B + "\\code.cpp", "context": 0, "block": True})
check("grep: block of a line that opens and closes it: just the line", numbered(out) == [("1", ":")], out)
code, out = cli("grep", {"pattern": "def target_py", "path": B + "\\code.py", "context": 0, "block": True})
check("grep: block by indentation (Python), blank lines inside kept, at its end left out",
      numbered(out) == [("2", ":"), ("3", "-"), ("4", "-"), ("5", "-")] and "other" not in out, out)
code, out = cli("grep", {"pattern": "def target_rb", "path": B + "\\code.rb", "context": 0, "block": True})
check("grep: block closed by end (Ruby)", numbered(out) == [("1", ":"), ("2", "-"), ("3", "-")], out)
code, out = cli("grep", {"pattern": "fn huge_block", "path": B + "\\huge.rs", "context": 0, "block": True})
check("grep: a block over 300 lines says it goes on", len(numbered(out)) == 301 and "(the block goes on past 300 lines)" in out, out)
code, out = cli("grep", {"pattern": "Engine|RenderFrame", "path": S + "\\repo\\src", "regex": True, "context": 0, "glob": "engine.*"})
check("grep: a regex of plain texts joined by | (looked for as text)", "4 matching lines in 2 files" in out and "1: int Engine() {" in out
      and "5: void RenderFrame() {}" in out and "2: void RenderFrame();" in out, out)
code, out = cli("grep", {"pattern": r"(?i)ENGINE\(\)|renderframe\(\);", "path": S + "\\repo\\src", "regex": True, "context": 0, "glob": "engine.*"})
check("grep: the same with escaped signs, ignoring case", "3 matching lines in 2 files" in out and "1: int Engine() {" in out and "2: void RenderFrame();" in out
      and "5: void RenderFrame() {}" not in out, out)
code, out = cli("grep", {"pattern": "Engine|RenderFrame", "path": S + "\\repo\\src", "regex": True, "without": r"^void\b", "context": 0, "glob": "engine.*"})
check("grep: the same with a regex in without", "2 matching lines in 2 files" in out and "RenderFrame" not in out.split("\n", 1)[1], out)
for args in ({"pattern": "needle7"}, {"pattern": r"needle\d", "regex": True}, {"pattern": "needle7|zzqq", "regex": True}):
    code, out = cli("grep", dict(args, path=S + "\\ctx\\long.txt", context=0))
    check("grep: a long line shows a window for each match, then counts the rest" + (" (regex)" if "regex" in args else ""),
          [m.group(1) for m in re.finditer(r"col (\d+): …a?b*needle7", out)] == ["371", "641", "911"] and "(2 more matches in this line)" in out
          and out.split("\n", 1)[1].count("needle7") == 4, out)
code, out = cli("grep", {"pattern": "fox", "path": S + "\\repo", "glob": "*.cpp"})
check("grep: glob include", "engine.cpp" in out and "notes_utf16" not in out, out)
code, out = cli("grep", {"pattern": "fox", "path": S + "\\repo", "glob": ["!*.txt"]})
check("grep: glob exclude", "notes_utf16" not in out and "engine.cpp" in out, out)
code, out = cli("grep", {"pattern": "needle", "path": S + "\\repo\\many.txt", "per_file": 60, "limit": 10, "context": 0})
check("grep: one file, a page", "60 matching lines" in out and "More: offset=10" in out, out)
code, out = cli("grep", {"pattern": "needle", "path": S + "\\repo\\many.txt", "per_file": 60, "limit": 10, "offset": 50, "context": 0})
check("grep: offset pages", "51: line 50 needle" in out and "More:" not in out, out)
code, out = cli("grep", {"pattern": "fox", "path": S + "\\repo", "summary": True})
check("grep: summary", "Most matches" in out, out)
code, out = cli("grep", {"pattern": "signs the lease", "path": S + "\\docs"})
pdf_ok = "lease.pdf" in out and "text taken from the document" in out
check("grep: a PDF, through Windows' text filter" + ("" if pdf_ok else " (no PDF text filter on this machine)"), pdf_ok or (CI and "couldn't be read" in out), out)
code, out = cli("grep", {"pattern": "fee every month", "path": S + "\\docs"})
docs_ok = "contract.docx" in out
check("grep: a Word document" + ("" if docs_ok else " (no .docx text filter on this PC?)"), docs_ok or "couldn't be read" in out, out)
code, out = cli("grep", {"pattern": "engine", "path": S + "\\docs"})
check("grep: no text, names hinted", "No text matches" in out or "0 matching lines" in out, out)
code, out = cli("grep", {"pattern": "brown fox", "path": S + "\\repo", "limit": 50})
check("grep: .gitignore names, *.ext and folder/ rules", "generated.txt" not in out and "x.tmp" not in out and "scratch\\a.txt" not in out
      and "sub\\scratch" in out, out)
check("grep: .git/info/exclude and .ignore", "excluded_dir" not in out and "dotignored.txt" not in out, out)
code, out = cli("grep", {"pattern": "brown fox", "path": S + "\\repo", "limit": 60, "ignored": True})
check("grep: ignored searches all of that", all(n in out for n in ("excluded_dir", "dotignored.txt", "out.txt", "debug.log", "node_modules", "generated.txt")), out)
code, out = cli("grep", {"pattern": "brown fox", "path": S + "\\repo\\excluded_dir"})
check("grep: a path inside an ignored folder is searched", "x.txt" in out, out)
code, out = cli("grep", {"pattern": "needle at the end", "path": S + "\\repo"})
check("grep: a long file, read past its start", "big.txt" in out and "3001:" in out, out)
code, out = cli("grep", {"pattern": "QUICK brown", "path": S + "\\repo", "case": "insensitive"})
check("grep: ignoring case", "engine.cpp" in out and "ignoring case" not in out, out)
code, out = cli("grep", {"pattern": "ordermark", "path": S + "\\repo\\order"})
at = [out.find(n) for n in ("a.txt", "z.txt", "sub\\m.txt")]
check("grep: walk order, a folder's files before its subfolders", -1 not in at and at == sorted(at), out)
code, out = cli("grep", {"pattern": "x", "path": os.path.join(os.environ["USERPROFILE"], ".ssh")})
check("grep: private places refused", code != 0 and ("private" in out or "Not found" in out), out)

# ---- recent: the dates on disk below a folder
code, out = cli("recent", {"path": S, "since": "1h", "limit": 100})
check("recent: dates on disk", "engine.cpp" in out and "modified" in out, out)
code, out = cli("recent", {"path": S, "since": "1h", "query": ".docx"})
check("recent: filtered by name", "contract.docx" in out and "engine.cpp" not in out, out)

# ---- MCP over stdio, through the background process
p = subprocess.Popen([EXE], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
def rpc(obj):
    p.stdin.write((json.dumps(obj) + "\n").encode("utf-8"))
    p.stdin.flush()
    if "id" not in obj:
        return None
    return json.loads(p.stdout.readline().decode("utf-8"))
r = rpc({"jsonrpc": "2.0", "id": 1, "method": "initialize", "params": {"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "seek-test", "version": "1"}}})
check("mcp: initialize", r.get("result", {}).get("serverInfo", {}).get("name") == "seek" and "instructions" in r["result"], json.dumps(r))
check("mcp: it says its tools can change (after an update)", r["result"]["capabilities"]["tools"]["listChanged"] is True, json.dumps(r))
rpc({"jsonrpc": "2.0", "method": "notifications/initialized"})
r = rpc({"jsonrpc": "2.0", "id": 2, "method": "tools/list"})
names = [t["name"] for t in r.get("result", {}).get("tools", [])]
check("mcp: tools/list", names == ["find", "grep", "recent"], json.dumps(r)[:500])
t0 = time.time()
r = rpc({"jsonrpc": "2.0", "id": 3, "method": "tools/call", "params": {"name": "find", "arguments": {"query": "engine.cpp", "path": S}}})
text = r.get("result", {}).get("content", [{}])[0].get("text", "")
check("mcp: tools/call find (starts the background process)", "engine.cpp" in text and r["result"]["isError"] is False, json.dumps(r)[:800])
print("      (first call, with the start, %.2f s)" % (time.time() - t0))
t0 = time.time()
# on all drives: with Jolt, its index is there at once; without it, the daemon walks the drives first
end = time.time() + 600
for i in range(100000):
    r = rpc({"jsonrpc": "2.0", "id": 1000 + i, "method": "tools/call", "params": {"name": "find", "arguments": {"query": "notepad.exe", "limit": 3}}})
    text = r.get("result", {}).get("content", [{}])[0].get("text", "")
    if "Still indexing" not in text or time.time() > end:
        break
    time.sleep(2)
print("      (the index of every drive ready after %.1f s)" % (time.time() - t0))
check("mcp: find on all drives, a program first", "notepad.exe" in text.lower() and "program" in text, text)
t0 = time.time()
r = rpc({"jsonrpc": "2.0", "id": 4, "method": "tools/call", "params": {"name": "find", "arguments": {"query": "notepad.exe", "limit": 3}}})
check("mcp: find on all drives, warm", "notepad.exe" in r["result"]["content"][0]["text"].lower(), json.dumps(r)[:800])
print("      (warm, %.3f s)" % (time.time() - t0))
r = rpc({"jsonrpc": "2.0", "id": 5, "method": "tools/call", "params": {"name": "grep", "arguments": {"pattern": "quick brown", "path": S + "\\repo"}}})
check("mcp: tools/call grep", "engine.cpp" in r["result"]["content"][0]["text"], json.dumps(r)[:800])
# two calls at once, the way an agent sends them: the quick one doesn't wait for the slow one
slow = {"jsonrpc": "2.0", "id": 51, "method": "tools/call", "params": {"name": "grep", "arguments": {"pattern": "zzqqxxyy", "path": os.environ["WINDIR"], "ignored": True, "time_budget_ms": 2500}}}
quick = {"jsonrpc": "2.0", "id": 52, "method": "tools/call", "params": {"name": "find", "arguments": {"query": "engine.cpp", "path": S}}}
t0 = time.time()
p.stdin.write((json.dumps(slow) + "\n" + json.dumps(quick) + "\n").encode("utf-8"))
p.stdin.flush()
first = json.loads(p.stdout.readline().decode("utf-8"))
quick_at = time.time() - t0
second = json.loads(p.stdout.readline().decode("utf-8"))
check("mcp: a call sent during a slow one is answered first", first["id"] == 52 and second["id"] == 51, "replies came as %s, %s" % (first["id"], second["id"]))
print("      (the quick one after %.2f s, the slow one after %.2f s)" % (quick_at, time.time() - t0))
# a change while the background process watches: recent sees it
time.sleep(1.0)
put("repo/src/fresh_change.cpp", "// just written\n")
time.sleep(1.5)
r = rpc({"jsonrpc": "2.0", "id": 6, "method": "tools/call", "params": {"name": "recent", "arguments": {"since": "10m", "include_system": True, "query": "fresh_change"}}})
check("mcp: recent sees a change live", "fresh_change.cpp" in r["result"]["content"][0]["text"], r["result"]["content"][0]["text"])
put("repo/build/fresh_output.txt", "made by a build\n")
put("repo/src/scratch/fresh_scratch.txt", "in a folder .gitignore leaves out\n")
time.sleep(1.5)
r = rpc({"jsonrpc": "2.0", "id": 61, "method": "tools/call", "params": {"name": "recent", "arguments": {"since": "10m", "query": "fresh", "path": S}}})
text = r["result"]["content"][0]["text"]
check("mcp: recent leaves out what .gitignore does", "fresh_change.cpp" in text and "fresh_output" not in text and "fresh_scratch" not in text, text)
r = rpc({"jsonrpc": "2.0", "id": 62, "method": "tools/call", "params": {"name": "recent", "arguments": {"since": "10m", "query": "fresh", "path": S, "include_system": True}}})
text = r["result"]["content"][0]["text"]
check("mcp: recent with include_system shows it", "fresh_output" in text and "fresh_scratch" in text, text)
r = rpc({"jsonrpc": "2.0", "id": 7, "method": "tools/call", "params": {"name": "find", "arguments": {"query": "fresh_change"}}})
check("mcp: find knows a file created after the index", "fresh_change.cpp" in r["result"]["content"][0]["text"], r["result"]["content"][0]["text"])
os.remove(os.path.join(ROOT, "repo", "src", "fresh_change.cpp"))
time.sleep(1.5)
r = rpc({"jsonrpc": "2.0", "id": 71, "method": "tools/call", "params": {"name": "find", "arguments": {"query": "fresh_change"}}})
check("mcp: and forgets it when it is deleted", "fresh_change.cpp" not in r["result"]["content"][0]["text"], r["result"]["content"][0]["text"])
put("repo/src/fresh_change.cpp", "// written again\n")
time.sleep(1.5)
r = rpc({"jsonrpc": "2.0", "id": 72, "method": "tools/call", "params": {"name": "find", "arguments": {"query": "fresh_change"}}})
check("mcp: and knows it again when it is made again, once", r["result"]["content"][0]["text"].count("fresh_change.cpp") == 1, r["result"]["content"][0]["text"])
# a folder renamed: the watchers see the folder, not what is inside; that is walked
put("repo/movable/inner/deep_moved.txt", "moved along with its folder\n")
time.sleep(1.5)
os.rename(os.path.join(ROOT, "repo", "movable"), os.path.join(ROOT, "repo", "moved_here"))
# what is inside is walked on a thread of its own: asked again until it is there, for up to 10 s (a busy PC is slower)
for attempt in range(20):
    time.sleep(0.5)
    r = rpc({"jsonrpc": "2.0", "id": 730 + attempt, "method": "tools/call", "params": {"name": "find", "arguments": {"query": "deep_moved"}}})
    text = r["result"]["content"][0]["text"]
    if "moved_here\\inner\\deep_moved.txt" in text and "movable\\" not in text:
        break
check("mcp: find follows what is inside a renamed folder", "moved_here\\inner\\deep_moved.txt" in text and "movable\\" not in text, text)
r = rpc({"jsonrpc": "2.0", "id": 8, "method": "tools/call", "params": {"name": "nope", "arguments": {}}})
check("mcp: unknown tool is a protocol error", r.get("error", {}).get("code") == -32602, json.dumps(r))
r = rpc({"jsonrpc": "2.0", "id": 9, "method": "ping"})
check("mcp: ping", r.get("result") == {}, json.dumps(r))
r = rpc({"jsonrpc": "2.0", "id": 10, "method": "resources/list"})
check("mcp: unknown method", r.get("error", {}).get("code") == -32601, json.dumps(r))
r = rpc({"jsonrpc": "2.0", "id": 11, "method": "initialize", "params": {"protocolVersion": "2024-11-05", "capabilities": {}, "clientInfo": {"name": "seek-test", "version": "1"}}})
check("mcp: an older protocol version is kept", r.get("result", {}).get("protocolVersion") == "2024-11-05", json.dumps(r))
r = rpc({"jsonrpc": "2.0", "id": 12, "method": "initialize", "params": {"protocolVersion": "1.0", "capabilities": {}, "clientInfo": {"name": "seek-test", "version": "1"}}})
check("mcp: an unknown protocol version gets Seek's latest", r.get("result", {}).get("protocolVersion", "").startswith("20"), json.dumps(r))
check("mcp: server info", r.get("result", {}).get("serverInfo", {}).get("websiteUrl") == "https://seek.synrgs.tech", json.dumps(r))
p.stdin.write((json.dumps([{"jsonrpc": "2.0", "id": 13, "method": "ping"}, {"jsonrpc": "2.0", "method": "notifications/initialized"},
                           {"jsonrpc": "2.0", "id": 14, "method": "tools/list"}]) + "\n").encode("utf-8"))
p.stdin.flush()
r = json.loads(p.stdout.readline().decode("utf-8"))
check("mcp: a batch gets one reply per request", isinstance(r, list) and [x.get("id") for x in r] == [13, 14], json.dumps(r)[:300])
r = rpc({"jsonrpc": "2.0", "id": 15, "method": "tools/list"})
annotations = [t.get("annotations", {}) for t in r["result"]["tools"]]
check("mcp: every tool only reads", all(a.get("readOnlyHint") and a.get("destructiveHint") is False for a in annotations), json.dumps(annotations))
p.stdin.close()
p.wait(timeout=10)
log = open(os.path.join(os.environ["SEEK_HOME"], "log.txt"), encoding="utf-8", errors="replace").read()
check("log: the calls are written down", "seek-test  find" in log, log[-800:])

# ---- folders kept in memory by the background process, and kept current by its watchers
put("live/a.txt", "alpha one\n")
put("live/sub/b.txt", "alpha two\n")
put("live/.gitignore", "ign/\n")
put("live/ign/c.txt", "alpha ignored\n")
put("live/mv/f.txt", "alpha moved\n")
L = os.path.join(ROOT, "live")


def g(pattern="alpha"):
    return cli("grep", {"pattern": pattern, "path": L, "limit": 50}, via="--call")[1]


def wait(pattern, cond, timeout=10):  # the watchers see a change a moment after it is made
    end = time.time() + timeout
    while True:
        out = g(pattern)
        if cond(out) or time.time() > end:
            return out
        time.sleep(0.2)


g()  # the first search walks the folder, and then it is read into memory
out = wait("alpha", lambda o: "from Seek's memory" in o)
check("cache: a folder searched again comes from memory", "from Seek's memory" in out and "a.txt" in out and "b.txt" in out and "c.txt" not in out, out)
time.sleep(0.5)
put("live/a.txt", "beta one\n")
out = wait("beta", lambda o: "a.txt" in o)
check("cache: a changed file is read again", "a.txt" in out and "from Seek's memory" in out, out)
put("live/new.txt", "alpha new\n")
out = wait("alpha", lambda o: "new.txt" in o)
check("cache: a new file is added", "new.txt" in out and "from Seek's memory" in out, out)
os.remove(os.path.join(L, "sub", "b.txt"))
out = wait("alpha", lambda o: "b.txt" not in o)
check("cache: a deleted file goes", "b.txt" not in out and "from Seek's memory" in out, out)
os.rename(os.path.join(L, "mv"), os.path.join(L, "moved"))
out = wait("alpha", lambda o: "moved\\f.txt" in o)
check("cache: a renamed folder is followed", "moved\\f.txt" in out and "mv\\f.txt" not in out and "from Seek's memory" in out, out)
put("live/ign/c2.txt", "alpha ignored too\n")
time.sleep(1)
out = g()
check("cache: what .gitignore leaves out stays out", "c2.txt" not in out and "from Seek's memory" in out, out)
put("live/.gitignore", "ign/\nnew.txt\n")
out = wait("alpha", lambda o: "new.txt" not in o)
check("cache: a changed .gitignore applies", "new.txt" not in out and "moved\\f.txt" in out, out)
out = cli("grep", {"pattern": "alpha", "path": L, "ignored": True, "limit": 50}, via="--call")[1]
check("cache: ignored still walks the folder", "c2.txt" in out and "from Seek's memory" not in out, out)


# ---- seek --status: what the background process knows
out = subprocess.run([EXE, "--status"], capture_output=True, timeout=60).stdout.decode("utf-8", "replace")
check("status: the background process answers", "background process" in out and "calls served" in out and "Index:" in out and "Drive watchers: on" in out, out)
check("status: the folders in memory are listed", "Folders in memory for grep:" in out and "\n  " + L + "  " in out and "files," in out, out)
check("status: what the start found in the change journals", CI or "Made while no background process watched" in out, out)

# ---- many changes at once in a kept folder (a checkout, a build): read again rather than applied one by one
for i in range(600):
    put("live/burst/f%03d.txt" % i, "gamma %d\n" % i)
time.sleep(1.5)
out = cli("grep", {"pattern": "beta", "path": os.path.join(L, "a.txt")}, via="--call")[1]
check("cache: one file is read, not the kept folder brought up to date first", "beta one" in out and "from Seek's memory" not in out, out)
out = cli("grep", {"pattern": "gamma 599", "path": L}, via="--call")[1]
check("cache: past 500 changes the folder is walked again", "f599.txt" in out and "from Seek's memory" not in out, out)


# ---- made and then changed while a background process watched: the next one knows it too
put("journal/made_then_changed_qz.txt", "made\n")
time.sleep(1.5)
put("journal/made_then_changed_qz.txt", "made, and changed\n")
time.sleep(1.5)

# ---- made while no background process ran (an update, a restart): found from the drive's change journal at the next start
subprocess.run([EXE, "--stop"], timeout=60)
put("journal/made_while_stopped_qz.txt", "made while nothing watched\n")
time.sleep(0.5)
code, out = cli("find", {"query": "made_while_stopped_qz"}, via="--call")
check("find: a file made while no background process ran is found at its next start", "journal\\made_while_stopped_qz.txt" in out, out)
code, out = cli("find", {"query": "made_then_changed_qz"}, via="--call")
check("find: a file made and then changed is still known after a restart", "journal\\made_then_changed_qz.txt" in out, out)
# and the folders the last one kept in memory are read again, with no search of them
end = time.time() + 20
while time.time() < end:
    out = subprocess.run([EXE, "--status"], capture_output=True, timeout=60).stdout.decode("utf-8", "replace")
    if re.search(re.escape("\n  " + L + "  ") + r"[\d,]+ files", out):
        break
    time.sleep(0.3)
check("cache: a new background process reads again the folders the last one kept", re.search(re.escape("\n  " + L + "  ") + r"[\d,]+ files", out) is not None, out)
out = g()
check("cache: so the first search after a restart comes from memory", "from Seek's memory" in out and "moved\\f.txt" in out, out)


# ---- the background process and the sessions of other builds: an older one is served, a newer one makes it step aside
def pipe_call(build, tool="find", args=None, **more):
    key = os.environ["SEEK_HOME"].replace("/", "\\").rstrip("\\").lower()  # Key(SeekHome()), hashed as InstanceTag does
    h = 2166136261
    for ch in key:
        h = ((h ^ ord(ch)) * 16777619) & 0xFFFFFFFF
    req = json.dumps({"build": build, "tool": tool, "args": args or {"query": "engine.cpp", "path": S}, "client": "test", **more}).encode()
    with open(r"\\.\pipe\seek-%s-%08x" % (os.environ["USERNAME"], h), "r+b", buffering=0) as p:
        p.write(len(req).to_bytes(4, "little") + req)
        data = b""
        while len(data) < 4 or len(data) < 4 + int.from_bytes(data[:4], "little"):
            data += p.read(65536)
        return json.loads(data[4:])


r = pipe_call("0.0.1 Jan  1 2026 00:00:00")
check("daemon: a session of an older Seek is served", "engine.cpp" in r.get("text", ""), json.dumps(r)[:300])
check("daemon: and told its version, so the session can tell its client the tools changed", r.get("version", "").count(".") == 2, json.dumps(r)[:300])
today = time.strftime("%Y-%m-%d")
stats = lambda: subprocess.run([EXE, "--stats"], capture_output=True, timeout=60).stdout.decode("utf-8", "replace")
out = stats()
rows = out.split("errors\n", 1)[-1].split("nothing: ")[0]
check("stats: an agent's call is counted by day and tool, and Seek's own tests aren't", re.search(today + r"\s+find\s+1\s", rows) is not None and "grep" not in rows, out)
r = pipe_call("0.0.0 window", "__rows", {"query": "engine", "path": S})
lines = r.get("text", "").split("\n")
check("rows: a find for a program's own list: a count, then a kind and a path on each line",
      lines[0].startswith("#rows\t") and lines[0].endswith("\t1\treal") and any(l.startswith("F\t") and l.endswith("engine.cpp") for l in lines[1:]), r.get("text", "")[:400])
r = pipe_call("0.0.0 window", "__rows", {"query": "engine", "path": S}, max=1)
check("rows: at most as many as asked", len([l for l in r.get("text", "").split("\n")[1:] if l]) == 1, r.get("text", "")[:400])
r = pipe_call("0.0.0 window", "__rows", {"query": "zzqqxxnothing", "path": S})
check("rows: none is a count of 0, not a sentence", r.get("text", "").startswith("#rows\t0\t"), r.get("text", "")[:400])
# what Slate asks for: folders left out, grep and recent as rows, a file opened
REPO = S + "\\slate\\repo"
put("slate/repo/.git/HEAD", "ref: refs/heads/main\n")
put("slate/repo/.gitignore", "/target\n*.log\n")
put("slate/repo/notes/plan.md", "# plan\n- [ ] ship the qzk feature\n")
put("slate/repo/target/doc/plan.md", "generated qzk\n")
put("slate/repo/node_modules/pkg/readme.md", "qzk\n")
put("slate/repo/build.log", "qzk\n")
put("slate/repo/gen/old.md", "")
code, out = cli("find", {"query": "ext:md", "path": REPO})
check("find: below a folder, what .gitignore leaves out and dependency folders aren't listed", "plan.md" in out and "old.md" in out and "target" not in out and "node_modules" not in out, out)
code, out = cli("find", {"query": "ext:md", "path": REPO, "ignored": True})
check("find: ignored=true lists them too", "target\\doc\\plan.md" in out, out)
code, out = cli("find", {"query": "ext:md !gen/", "path": REPO})
check("find: !folder/ leaves out what is in that folder", "plan.md" in out and "old.md" not in out, out)
code, out = cli("find", {"query": "build.log", "path": REPO})
check("find: what is only where .gitignore leaves things out is shown, saying so", "Nothing outside what .gitignore leaves out" in out and "build.log" in out, out)
put("slate/repo/target/qzv-notes/a.md", "")
code, out = cli("find", {"query": "qzv-notes", "path": REPO})
check("find: also when it is inside a folder .gitignore leaves out", "Nothing outside what .gitignore leaves out" in out and "qzv-notes" in out, out)
r = pipe_call("0.0.0 slate", "__rows", {"query": "ext:md !gen/", "path": REPO})
check("rows: !folder/ too", "plan.md" in r.get("text", "") and "old.md" not in r.get("text", ""), r.get("text", "")[:400])
r = pipe_call("0.0.0 slate", "__grep_rows", {"pattern": "qzk", "path": REPO})
t = r.get("text", "")
check("grep rows: a count, then path, line, column and text, tab-separated", t.startswith("#rows\t1\t1\t0\tasked\n") and (REPO + "\\notes\\plan.md\t2\t16\t- [ ] ship the qzk feature") in t, t[:400])
r = pipe_call("0.0.0 slate", "grep.rows", {"pattern": "self.foo", "path": S + "\\py\\tool.py"})
check("grep rows: the line without its indentation, as the protocol says", "\t4\t13\tself.foo = None\n" in r.get("text", ""), r.get("text", "")[:400])
r = pipe_call("0.0.0 slate", "__opened", {"path": REPO + "\\notes\\plan.md"})
check("opened: a program says it opened a file", r.get("text") == "ok" and not r.get("error"), json.dumps(r)[:300])
r = pipe_call("0.0.0 slate", "__opened", {"path": REPO + "\\notes\\nothere.md"})
check("opened: a file that isn't there is an error", r.get("error") is True, json.dumps(r)[:300])
r = pipe_call("0.0.0 slate", "__recent_rows", {"path": REPO, "walk": False})
t = r.get("text", "")
check("recent rows: a count, then kind, path, Unix time and what happened; a file opened is opened",
      t.startswith("#rows\t") and re.search(r"F\t" + re.escape(REPO + "\\notes\\plan.md") + r"\t1[0-9]{9}\topened", t) is not None, t[:400])
shutil.rmtree(os.path.join(S, "slate"))
r = pipe_call("0.0.0 slate", "__status_rows")
t = r.get("text", "").split("\n")
check("status rows: the version, then a drive per line with its state, names, source and time",
      t[0].startswith("#rows\t" + r.get("version", "?") + "\t") and int(t[0].split("\t")[2]) == len([l for l in t[1:] if l]) >= 1 and
      all(re.fullmatch(r"[A-Z]\t(loading|indexing|ready|none)\t[0-9]+\t(jolt|own)\t[0-9]+", l) for l in t[1:] if l), r.get("text", "")[:400])
# the protocol for programs, version 1 (PROTOCOL.md)
r = pipe_call("0.0.0 test", "hello")
check("protocol: hello says the protocol, the version, the exe and the data folder, without the index",
      r.get("api") == 1 and r.get("apis") == [1] and r.get("version", "").count(".") == 2 and r.get("exe", "").lower().endswith("seek.exe") and
      r.get("data", "").lower() == os.environ["SEEK_HOME"].lower() and isinstance(r.get("ready"), bool) and r.get("pid", 0) > 0, json.dumps(r)[:400])
a = pipe_call("0.0.0 test", "find.rows", {"query": "engine", "path": S})
b = pipe_call("0.0.0 test", "__rows", {"query": "engine", "path": S})
check("protocol: find.rows is __rows by its stable name, with the protocol's version", a.get("text") == b.get("text") and a.get("api") == 1 and a.get("error") is False,
      json.dumps(a)[:300])
r = pipe_call("0.0.0 test", "grep.rows", {"path": S})
check("protocol: an error has a code: bad_args", r.get("error") is True and r.get("code") == "bad_args", json.dumps(r)[:300])
r = pipe_call("0.0.0 test", "find.rows", {"query": "engine", "path": S + "\\nothere"})
check("protocol: an error has a code: not_found", r.get("error") is True and r.get("code") == "not_found", json.dumps(r)[:300])
r = pipe_call("0.0.0 test", "opened", {"path": S + "\\nothere.txt"})
check("protocol: opened a file that isn't there: not_found", r.get("error") is True and r.get("code") == "not_found", json.dumps(r)[:300])
r = pipe_call("0.0.0 test", "nothing.rows", {"query": "x"})
check("protocol: an unknown command: unknown_command", r.get("error") is True and r.get("code") == "unknown_command", json.dumps(r)[:300])
r = pipe_call("0.0.0 test", "find.rows", {"query": "engine", "path": S}, api=2)
check("protocol: a newer protocol than the daemon's: api_too_new, and the version it speaks", r.get("code") == "api_too_new" and r.get("api") == 1, json.dumps(r)[:300])
# Every reply of the protocol for programs keeps its shape (tests/protocol/v1.json): a client of version 1 must work
# with every later Seek. A shape that has to change is a new version of the protocol, not an edit of that file.
def protocol_raw(payload):
    key = os.environ["SEEK_HOME"].replace("/", "\\").rstrip("\\").lower()
    h = 2166136261
    for ch in key:
        h = ((h ^ ord(ch)) * 16777619) & 0xFFFFFFFF
    with open(r"\\.\pipe\seek-%s-%08x" % (os.environ["USERNAME"], h), "r+b", buffering=0) as p:
        p.write(len(payload).to_bytes(4, "little") + payload)
        data = b""
        while len(data) < 4 or len(data) < 4 + int.from_bytes(data[:4], "little"):
            data += p.read(65536)
        return json.loads(data[4:])


def protocol_fill(v):
    if isinstance(v, str):
        return v.replace("{S}", S)
    if isinstance(v, dict):
        return {k: protocol_fill(x) for k, x in v.items()}
    return v


KINDS = {"int": int, "str": str, "bool": bool, "list": list}
spec = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "protocol", "v1.json"), encoding="utf-8"))
for case in spec["cases"]:
    if "raw" in case:
        r = protocol_raw(case["raw"].encode())
    else:
        more = {"api": case["api"]} if "api" in case else {}
        r = pipe_call("0.0.0 protocol test", case["tool"], protocol_fill(case["args"]), **more)
    problems = []
    for k, kind in (case.get("fields") or spec["every_reply"]).items():
        if not isinstance(r.get(k), KINDS[kind]) or (kind == "int" and isinstance(r.get(k), bool)):
            problems.append("%s isn't %s" % (k, kind))
    if "code" in case:
        if r.get("error") is not True or r.get("code") != case["code"]:
            problems.append("not error %s" % case["code"])
    elif "fields" not in case and r.get("error") is not False:
        problems.append("an error")
    if "text" in case and r.get("text") != case["text"]:
        problems.append("text isn't %r" % case["text"])
    if "header" in case:
        lines = r.get("text", "").split("\n")
        rows = [l for l in lines[1:] if l]
        if not re.fullmatch(case["header"], lines[0]):
            problems.append("header %r" % lines[0])
        bad = [l for l in rows if not re.fullmatch(case.get("row", "(?!)"), l)]
        if bad:
            problems.append("row %r" % bad[0])
        if len(rows) < case.get("min_rows", 0) or len(rows) > case.get("max_rows", 10 ** 9):
            problems.append("%d rows" % len(rows))
    check("protocol v1: " + case["name"], not problems, "; ".join(problems) + "  " + json.dumps(r)[:300])
out = stats()
check("rows: a program's own searches aren't counted as an agent's", re.search(today + r"\s+find\s+1\s", out) is not None, out)
r = pipe_call("0.0.1 Jan  1 2026 00:00:00", "__tools")
check("daemon: gives an older session its tools", [t["name"] for t in r.get("tools", [])] == ["find", "grep", "recent"], json.dumps(r)[:300])
r = pipe_call("99.0.0 Jan  1 2030 00:00:00")
check("daemon: a session of a newer Seek makes it step aside", r.get("restart") is True, json.dumps(r)[:300])
time.sleep(0.5)
code, out = cli("find", {"query": "engine.cpp", "path": S}, via="--call")
check("daemon: and the next call starts it again", "engine.cpp" in out, out)
out = stats()
check("stats: kept from one background process to the next", re.search(today + r"\s+find\s+1\s", out) is not None, out)
subprocess.run([EXE, "--stop"], timeout=60)
out = stats()
check("stats: read from its file without a background process", re.search(today + r"\s+find\s+1\s", out) is not None, out)
r = subprocess.run([EXE, "--status"], capture_output=True, timeout=60)
check("status: without the background process, it says so", r.returncode == 1 and "isn't running" in r.stdout.decode("utf-8", "replace"), r.stdout.decode("utf-8", "replace"))


# ---- the command line for people: seek engine -p repo, seek g text folder, seek i (step by step). From the test folder,
# so its paths show from there. Never a number in a step, nor -o: those open files.
def human(*args, stdin=None):
    r = subprocess.run([EXE, *args], capture_output=True, timeout=120, input=stdin.encode("utf-8") if stdin else None, cwd=ROOT)
    return r.returncode, r.stdout.decode("utf-8", "replace")


ENG = [os.path.join(ROOT, "repo", "src", n).lower() for n in ("engine.cpp", "engine.h")]
code, out = human("engine", "-p", "repo")
check("people: names in a pipe, one full path a line", code == 0 and sorted(l.lower() for l in out.split()) == ENG, out)
code, out = human("engine", "-p", "repo", "-e", "cpp")
check("people: -e, the extension", code == 0 and [l.lower() for l in out.split()] == ENG[:1], out)
code, out = human("g", "brown fox", "repo", "-e", "txt")
check("people: grep -e, the extension", code == 0 and "notes_utf16.txt" in out and "engine.cpp" not in out, out)
code, out = human("g", "brown fox", "repo", "-g", "*.txt", "-g", "*.cpp")
check("people: grep -g twice, both globs", "notes_utf16.txt" in out and "engine.cpp" in out, out)
put("phrase/final draft.md", "x")
put("phrase/final big draft.md", "x")
code, out = human("final draft", "-p", "phrase")
check("people: words given in quotes are looked for as typed", [os.path.basename(l) for l in out.split("\n") if l] == ["final draft.md"], out)
code, out = human("engine", "-p", "repo", "--color", "always")
check("people: --color always, the name's letters lit and the count", "\x1b[1;33mengine\x1b[0m" in out and "2 found" in out and "repo\\src\\" in out, out)
code, out = human("engine", "-p", "repo", "-s")
check("people: -s, counts by type and folder", code == 0 and "2 found" in out and ".cpp" in out and "by folder" in out, out)
code, out = human("g", "quick brown", "repo")
check("people: grep in a pipe, path:line:text", code == 0 and out.strip().lower() == ENG[0] + ":2:// the quick brown fox", out)
code, out = human("g", "quick brown", "repo", "--color", "always")
check("people: grep's match lit", "\x1b[1;31mquick brown\x1b[0m" in out and "1 line in 1 file" in out, out)
code, out = human("g", "QUICK", "repo", "-c")
check("people: grep -c, this case only", code == 1 and out == "", out)

# grep inside a 3MF: a zip of XML parts, deflated (and one written as ZIP64, as slicers do); a thumbnail isn't read
os.makedirs(os.path.join(ROOT, "pkg"), exist_ok=True)
tris = "\n".join('<triangle v1="%d" v2="%d" v3="%d"%s/>' % (i, i + 1, i + 2, ' paint_supports="4"' if i == 700 else "") for i in range(3000))
for name, z64 in (("bracket.3mf", False), ("wide64.3mf", True)):
    with zipfile.ZipFile(os.path.join(ROOT, "pkg", name), "w", zipfile.ZIP_DEFLATED) as z:
        with z.open("3D/3dmodel.model", "w", force_zip64=z64) as f:
            f.write(('<?xml version="1.0"?>\n<model>\n<triangles>\n' + tris + "\n</triangles>\n</model>\n").encode())
        z.writestr("Metadata/model_settings.config", '<config>\n<metadata key="name" value="qzbracket"/>\n</config>\n')
        z.writestr("Metadata/plate_1.png", b"\x89PNG paint_supports in a thumbnail", compress_type=zipfile.ZIP_STORED)
code, out = cli("grep", {"pattern": "paint_supports", "path": os.path.join(ROOT, "pkg"), "context": 0})
check("grep: inside a 3MF's parts, deflated and ZIP64, with the part's own line numbers",
      "bracket.3mf\\3D\\3dmodel.model" in out and "wide64.3mf\\3D\\3dmodel.model" in out and out.count('704: <triangle v1="700"') == 2
      and "plate_1.png" not in out and "inside the package" in out, out)
code, out = cli("grep", {"pattern": "qzbracket", "path": os.path.join(ROOT, "pkg")})
check("grep: and its settings", "bracket.3mf\\Metadata\\model_settings.config" in out, out)
# a mesh bigger than the pieces it is inflated in (8 MB): matches at its start, across, and at its end, with their lines
os.makedirs(os.path.join(ROOT, "pkgbig"), exist_ok=True)
marks = (3, 151234, 389999)
with zipfile.ZipFile(os.path.join(ROOT, "pkgbig", "detailed.3mf"), "w", zipfile.ZIP_DEFLATED) as z:
    z.writestr("3D/Objects/object_1.model", '<?xml version="1.0"?>\n<model>\n<triangles>\n' + "\n".join(
        '<triangle v1="%d" v2="%d" v3="%d"%s/>' % (i, i + 1, i + 2, ' paint_supports="8"' if i in marks else "") for i in range(390000)) + "\n</triangles>\n</model>\n")
code, out = cli("grep", {"pattern": "paint_supports", "path": os.path.join(ROOT, "pkgbig"), "context": 0, "time_budget_ms": 30000})
check("grep: a mesh bigger than the pieces it is read in, every match with its line",
      all('%d: <triangle v1="%d"' % (i + 4, i) in out for i in marks) and "3 matching lines" in out and "weren't read" not in out, out)

# files over 16 MB: left out by default and named, with the way in; large: true reads them, in parts. And a match inside
# a long base64 run (an image embedded in a chat log) is left out as chance, and counted
import base64 as b64mod, random as rnd
rnd.seed(7)
os.makedirs(os.path.join(ROOT, "biglog"), exist_ok=True)
with open(os.path.join(ROOT, "biglog", "session.jsonl"), "w") as f:
    filler = '{"role":"user","text":"nothing to see here, just filler for size"}\n'
    for i in range(380000):
        f.write(filler if i != 200000 else '{"role":"user","text":"wiring qzesp32 boards"}\n')
blob = b64mod.b64encode(bytes(rnd.getrandbits(8) for _ in range(600))).decode()
blob = blob[:300] + "qzesp32" + blob[300:]
put("biglog/small.jsonl", '{"image":"data:image/png;base64,' + blob + '"}\n{"text":"talk about qzesp32 boards"}\n')
code, out = cli("grep", {"pattern": "qzesp32", "path": os.path.join(ROOT, "biglog")})
check("grep: a file over 16 MB is named, with large: true to read it", "large: true reads them" in out and "session.jsonl" in out
      and "1 matching line" in out, out)
check("grep: a match inside a long base64 run is left out, and counted", "talk about qzesp32" in out and "1 match was inside long base64 runs" in out, out)
code, out = cli("grep", {"pattern": "qzesp32", "path": os.path.join(ROOT, "biglog"), "large": True, "time_budget_ms": 30000})
check("grep: large: true reads it, in parts", "200001: {\"role\":\"user\",\"text\":\"wiring qzesp32 boards\"}" in out and "2 matching lines" in out, out)

# hidden folders left out are named, with the way in (AppData in a user's folder)
put("hidfold/shown/a.txt", "qzhidden fox\n")
put("hidfold/Stash/b.txt", "qzhidden fox\n")
subprocess.run(["attrib", "+h", os.path.join(ROOT, "hidfold", "Stash")], timeout=30)
code, out = cli("grep", {"pattern": "qzhidden", "path": os.path.join(ROOT, "hidfold")})
check("grep: hidden folders left out are named", "Hidden folders were left out (Stash): hidden: true searches them too." in out and "b.txt" not in out, out)
code, out = cli("grep", {"pattern": "qzhidden", "path": os.path.join(ROOT, "hidfold"), "hidden": True})
check("grep: and hidden: true searches them", "b.txt" in out and "Hidden folders were left out" not in out, out)

# find's summary pages through every folder: limit says how many, offset where to start, the fullest first
for i in range(12):
    for k in range(i + 1):
        put("sumfold/set%02d/part%02d.qzstl" % (i, k), "x")
code, out = cli("find", {"query": ".qzstl", "path": os.path.join(ROOT, "sumfold"), "summary": True})
check("find: the summary shows 8 folders and how to see the rest", "Most in one folder (1 to 8 of 12):" in out and "set11" in out
      and "4 more folders: offset=8" in out, out)
code, out = cli("find", {"query": ".qzstl", "path": os.path.join(ROOT, "sumfold"), "summary": True, "offset": 8, "limit": 8})
check("find: and the next page has the rest, only the folders", "Most in one folder (9 to 12 of 12):" in out and "set00" in out
      and "By area" not in out and "more folders" not in out, out)
code, out = cli("find", {"query": ".qzstl", "path": os.path.join(ROOT, "sumfold"), "summary": True, "limit": 50})
check("find: or all of them at once", "Most in one folder:" in out and "set00" in out and "set11" in out, out)

# a literal with | between plain texts: one walk as their regex; the literal's own lines when there are some
put("alt/a.md", "the qzfoo plan\nnothing here\n")
put("alt/b.md", "a qzbar idea\n")
code, out = cli("grep", {"pattern": "qzfoo|qzbar", "path": os.path.join(ROOT, "alt"), "context": 0})
check("grep: a|b found in one walk as a regex, and said so", "as a regex" in out and "the qzfoo plan" in out and "a qzbar idea" in out, out)
put("alt/c.md", "| qzcol|qzrow |\n")
code, out = cli("grep", {"pattern": "qzcol|qzrow", "path": os.path.join(ROOT, "alt"), "context": 0})
put("alt/d.md", "just qzcol alone\n")
code, out = cli("grep", {"pattern": "qzcol|qzrow", "path": os.path.join(ROOT, "alt"), "context": 0})
check("grep: but the literal's own lines when the literal is there", "| qzcol|qzrow |" in out and "just qzcol alone" not in out and "as a regex" not in out, out)

# every match left out by !folder/: said as that, not as nothing found with close names after it
put("notf/target/release/qzrmenu.exe", "MZ")
put("notf/dist/qzrmenu-v1/qzrmenu.exe", "MZ")
code, out = cli("find", {"query": "qzrmenu.exe !target/ !dist/", "path": os.path.join(ROOT, "notf")})
check("find: every match in a folder left out is said so", "(2 of them) is in a folder the query leaves out: !target/, !dist/" in out
      and "close" not in out, out)

# a brace group matches at the start of a word: "tooth" finds "Toothbrush", not "brush" inside it
put("brace/Toothbrush_Qz.stl", "x")
put("brace/Wintery_Qz.stl", "x")
code, out = cli("find", {"query": "{tooth,christ}", "path": os.path.join(ROOT, "brace")})
check("find: a brace group at the start of a word", "Toothbrush_Qz.stl" in out and "Wintery" not in out, out)
code, out = cli("find", {"query": "{brush,qzzz}", "path": os.path.join(ROOT, "brace")})
check("find: but not inside a word", code == 0 and "Toothbrush_Qz.stl" not in out, out)

# a hyphen or underscore typed for another separator: "qzfoo-qzbar.exe" finds "Qzfoo Qzbar.exe"; a name with the
# hyphen itself stays an exact name
put("hyph/Qzfoo Qzbar.exe", "MZ")
put("hyph/qzfoo-qzbaz.md", "x")
code, out = cli("find", {"query": "qzfoo-qzbar.exe", "path": os.path.join(ROOT, "hyph")})
check("find: a hyphen typed for a space", "Qzfoo Qzbar.exe" in out and "close to what was typed" not in out, out)
code, out = cli("find", {"query": "qzfoo_qzbar.exe", "path": os.path.join(ROOT, "hyph")})
check("find: an underscore typed for a space", "Qzfoo Qzbar.exe" in out and "close to what was typed" not in out, out)
code, out = cli("find", {"query": "qzfoo-qzbaz.md", "path": os.path.join(ROOT, "hyph")})
check("find: a name with the hyphen itself is still exact", "qzfoo-qzbaz.md" in out and "exact name" in out, out)

# a word without digits isn't looked for inside a hash (cargo's build scripts), and a whole file name that nothing is
# called is said first; a word with digits still finds the hash
H = os.path.join(ROOT, "hashy")
put("hashy/build/qzlib-4f1e767e9238dcdb/build_script_build-4f1e767e9238dcdb.exe", "x")
put("hashy/build/qzarr-d6e6cdbeffbb1cdb/build_script_build-d6e6cdbeffbb1cdb.exe", "x")
put("hashy/tools/make2compdb.exe", "x")
code, out = cli("find", {"query": "cdb.exe", "path": H})
check("find: no match inside a hash, and nothing named so is said first",
      'nothing is named "cdb.exe"' in out and "make2compdb.exe" in out and "build_script_build" not in out, out)
code, out = cli("find", {"query": "9238dcdb", "path": H})
check("find: a word with digits finds the hash", "build_script_build-4f1e767e9238dcdb.exe" in out, out)
put("hashy/tools/cdb.exe", "x")
code, out = cli("find", {"query": "cdb.exe", "path": H})
check("find: with a file of that name, no such note", "nothing is named" not in out and "cdb.exe" in out, out)

# a walk the time budget ends says which folders it didn't reach (a big folder, the shortest budget: when this PC is
# fast enough to search all of it in time, there is nothing to say)
code, out = cli("grep", {"pattern": "qzqz never there", "path": os.environ["SystemRoot"], "time_budget_ms": 500, "documents": False}, via="--call")
check("grep: stopped at the time budget, it names folders it didn't reach",
      "stopped at the time budget" not in out or re.search(r"Not reached: [^.]+\.", out) is not None, out)

# recent on every drive, further back than Seek has watched: the answer says first how to reach the rest
code, out = cli("recent", {"query": "qqzzvvxxnothing", "since": "26w"}, via="--call")
check("recent: asked before Seek watched, it says to give a folder as path", "Seek has watched the drives since" in out and "give a folder as path" in out, out)
code, out = human("qqzzxxkkvv", "-p", "repo")
check("people: nothing found, exit code 1 and nothing printed", code == 1 and out == "", out)
code, out = human("engine", "-zz")
check("people: an unknown flag, exit code 2", code == 2 and "-zz" in out, out)
code, out = human("-h")
check("people: -h", code == 0 and "seek i report pdf" in out and "seek --cli" in out, out)
code, out = human("r", "1h", "-p", "repo")
check("people: recent", code == 0 and ENG[0] in out.lower(), out)
code, out = human("i", "engine", stdin="-p repo\n.h\n?\nu\n-d\nu\nr 1h\nq\n")
steps = out.split(" › ")
check("people: step by step, each line changes the search",
      len(steps) == 9 and "2 found" in steps[1] and "  1  repo\\src\\engine.h" in steps[2] and "1 found" in steps[2]
      and "seek engine .h -p repo" in steps[3] and "2 found" in steps[4] and "Nothing found" in steps[5] and "2 found" in steps[6]
      and "recent 1h" in steps[7], out)

# grep with globs that are all names: the files come from the index, not from a walk, and they are the same ones (a glob
# on the path, which never matches, makes the same search walk; it goes last, since a walk keeps the folder in memory,
# and memory answers before the index). A folder the index has: this repository. What is made in its build folder
# (which .gitignore leaves out) comes from the watchers, and a hidden file is left out unless hidden is true.
R = os.path.dirname(HERE)


def grep_files(args, pattern="brown fox"):
    r = pipe_call("0.0.0 test", "grep.rows", {"pattern": pattern, "path": R, **args})
    return sorted({l.split("\t")[0].lower()[len(R) + 1:] for l in r.get("text", "").split("\n")[1:] if l}), r.get("text", "")


if not CI:
    fresh, hid = os.path.join(R, "build", "pick_fresh.cfg"), os.path.join(R, "build", "pick_hidden.cfg")
    try:
        for f in (fresh, hid):
            open(f, "w").write("pick zebra\n")
        subprocess.run(["attrib", "+h", hid], timeout=30)
        for _ in range(50):  # the watchers see them a moment later
            every, _ = grep_files({"glob": ["*.cfg"], "ignored": True, "hidden": True}, "pick zebra")
            if len(every) >= 2:
                break
            time.sleep(0.2)
        check("grep: name globs pick the files from the index and what was made since, hidden ones with hidden",
              every == [r"build\pick_fresh.cfg", r"build\pick_hidden.cfg"], str(every))
        some, _ = grep_files({"glob": ["*.cfg"], "ignored": True}, "pick zebra")
        check("grep: without hidden, not the hidden one", some == [r"build\pick_fresh.cfg"], str(some))
        # the first search without ignored: picked from the index, and then the folder is kept in memory, as a walk keeps it
        code, out = cli("grep", {"pattern": "brown fox", "path": R, "glob": ["*.py", "*.inl"]}, via="--call")
        # (a small folder on a drive where names made since the index were let go is walked instead: right too)
        check("grep: and the answer says so", "named like the globs, from the index" in out or ("tests\\test.py" in out and "from Seek's memory" not in out), out)
        picked, _ = grep_files({"glob": ["*.py", "*.inl"]})
        for _ in range(100):
            code, out = cli("grep", {"pattern": "brown fox", "path": R, "glob": ["*.py", "*.inl"]}, via="--call")
            if "from Seek's memory" in out:
                break
            time.sleep(0.2)
        check("grep: after a search picked from the index, the folder is kept in memory", "from Seek's memory" in out, out)
        none, _ = grep_files({"glob": ["*.cfg"]}, "pick zebra")
        check("grep: without ignored, nothing in an ignored folder", none == [], str(none))
        walked, _ = grep_files({"glob": ["*.py", "*.inl", r"never\there.x"]})
        check("grep: the same files a walk finds", walked == picked and r"tests\test.py" in picked, "picked %s\nwalked %s" % (picked, walked))
    finally:
        subprocess.run(["attrib", "-h", hid], timeout=30)
        for f in (fresh, hid):
            if os.path.exists(f):
                os.remove(f)

# find: "path:" in the query is the folder; another "word:" isn't a filter, and the answer says so
code, out = cli("find", {"query": "engine path:" + S + "\\repo\\src"}, via="--call")
check("find: path: in the query is taken as path", "engine.cpp" in out and "taken as path" in out, out)
code, out = cli("find", {"query": "engine name:x", "path": S}, via="--call")
check("find: an unknown word: in the query is said not to be a filter", "\"name:\" in the query isn't a filter" in out, out)
code, out = cli("find", {"query": "path:" + S}, via="--call")
check("find: path: alone asks for a name", code == 1 and "add what to look for" in out, out)
if not CI:
    import winreg
    try:
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r"Software\Microsoft\Windows\CurrentVersion\Lxss") as k:
            distros = [winreg.QueryValueEx(winreg.OpenKey(k, winreg.EnumKey(k, i)), "DistributionName")[0] for i in range(winreg.QueryInfoKey(k)[0])]
    except OSError:
        distros = []
    distros = [d for d in distros if not d.lower().startswith("docker-desktop")]
    if distros:
        code, out = cli("find", {"query": "qqzzvvxxnothing"}, via="--call")
        check("find: nothing on every drive says WSL's files aren't on them, and how to look there", "\\\\wsl.localhost\\" + distros[0] in out, out)
subprocess.run([EXE, "--stop"], timeout=60)  # the background process these started

# the background process doesn't hold the folder it was started from: that folder can be deleted while it runs
CWD = os.path.join(TMP, "seek-test-cwd")
shutil.rmtree(CWD, ignore_errors=True)
os.makedirs(CWD)
subprocess.run([EXE, "--call", "find", json.dumps({"query": "engine.cpp", "path": S})], cwd=CWD, capture_output=True, timeout=120)
try:
    os.rmdir(CWD)
    gone = True
except OSError as e:
    gone = str(e)
check("daemon: the folder it was started from can be deleted while it runs", gone is True, str(gone))
subprocess.run([EXE, "--stop"], timeout=60)
# ---- a watcher that loses every batch of changes (too many at once): what was made, renamed and deleted comes from the
# drive's journal instead. An instance of its own, as the setting is read once.
if not CI:
    home0 = os.environ["SEEK_HOME"]
    os.environ["SEEK_HOME"] = os.path.join(TMP, "seek-test-home-lost")
    os.environ["SEEK_TEST_LOSE_BATCHES"] = "1"
    shutil.rmtree(os.environ["SEEK_HOME"], ignore_errors=True)
    subprocess.run(["powershell", "-NoProfile", "-Command", "Start-Process -FilePath '%s' -ArgumentList '--daemon' -WindowStyle Hidden" % EXE], timeout=60)
    for _ in range(300):
        try:
            if "ready" in pipe_call("0.0.0 test", "__status_rows", {}).get("text", ""):
                break
        except OSError:
            pass
        time.sleep(0.3)
    lost = os.path.join(ROOT, "lost")
    os.makedirs(lost)
    for i in range(40):
        os.makedirs(os.path.join(lost, "qzlost_%02d" % i))
        open(os.path.join(lost, "qzlost_%02d" % i, "f.txt"), "w").write("x")
    time.sleep(1)  # the first ones known, as they were made
    os.rename(os.path.join(lost, "qzlost_00"), os.path.join(lost, "qzlost_renamed"))
    shutil.rmtree(os.path.join(lost, "qzlost_01"))
    want = sorted(os.listdir(lost))
    for _ in range(40):
        t = pipe_call("0.0.0 test", "__rows", {"query": "qzlost", "path": lost, "type": "folder"}).get("text", "")
        got = sorted(os.path.basename(l.split("\t")[1]) for l in t.split("\n")[1:] if l)
        if got == want:
            break
        time.sleep(0.5)
    r = subprocess.run([EXE, "--status"], capture_output=True, timeout=60).stdout.decode("utf-8", "replace")
    check("watchers: with every batch lost, the journal gives what was made, renamed and deleted", got == want and "batches of changes lost" in r,
          "known but not there: %s; there but not known: %s\n%s" % (sorted(set(got) - set(want)), sorted(set(want) - set(got)), r))
    subprocess.run([EXE, "--stop"], timeout=60)
    shutil.rmtree(os.environ["SEEK_HOME"], ignore_errors=True)
    del os.environ["SEEK_TEST_LOSE_BATCHES"]

    # ---- more names made since the index than are kept: what builds make goes first, then the oldest, and an answer
    # with nothing says that some were let go
    os.environ["SEEK_HOME"] = os.path.join(TMP, "seek-test-home-since")
    os.environ["SEEK_TEST_SINCE_MAX"] = "200"
    shutil.rmtree(os.environ["SEEK_HOME"], ignore_errors=True)
    subprocess.run(["powershell", "-NoProfile", "-Command", "Start-Process -FilePath '%s' -ArgumentList '--daemon' -WindowStyle Hidden" % EXE], timeout=60)
    for _ in range(300):
        try:
            if "ready" in pipe_call("0.0.0 test", "__status_rows", {}).get("text", ""):
                break
        except OSError:
            pass
        time.sleep(0.3)
    # (which ones go first isn't checked here: the whole drive's changes come in too, more than 200 on a busy PC)
    put("since/notes/keep_me_qz.ps1", "x\n")
    time.sleep(1)
    for i in range(300):
        put("since/plain/p%03d.txt" % i, "x")
    time.sleep(2)
    t = pipe_call("0.0.0 test", "find", {"query": "keep_me_qz"}).get("text", "")
    check("since: then the oldest, and an answer with nothing says names were let go", t.startswith("Nothing named like") and "were let go" in t, t)
    # a whole file name is looked for on the disk, in the folders of the names let go: found, and first
    t = pipe_call("0.0.0 test", "find", {"query": "keep_me_qz.ps1"}).get("text", "")
    check("since: a whole file name let go is found again where it was", "keep_me_qz.ps1" in t.split("\n", 1)[-1] and "exact name" in t, t)
    t = pipe_call("0.0.0 test", "find", {"query": "da_qz.json"}).get("text", "")
    check("since: one that isn't anywhere says a recent file may be missing", "made since may be missing" in t or "were let go" in t, t)
    # grep with name globs below a big folder still takes the files from the index, and says what may be missing
    # (a text that could be a name: grep then suggests names like it, from the index only, without a walk of seconds;
    # timed once the start has read the drives' journals, which a search waits for)
    for _ in range(120):
        if "Catching up" not in subprocess.run([EXE, "--status"], capture_output=True, timeout=60).stdout.decode("utf-8", "replace"):
            break
        time.sleep(0.5)
    ask = {"pattern": "qzqznever", "path": os.environ["SystemRoot"], "glob": "*.qzqznone"}
    pipe_call("0.0.0 test", "grep", ask)  # the first one may still wait for the journals: the second is timed
    t0 = time.time()
    t = pipe_call("0.0.0 test", "grep", ask).get("text", "")
    took = time.time() - t0
    check("since: grep with name globs on a big folder keeps to the index, and says names made since may be missing",
          "from the index" in t and "may be missing" in t and took < 8, "%.1f s\n%s" % (took, t))
    subprocess.run([EXE, "--stop"], timeout=60)
    subprocess.run(["powershell", "-NoProfile", "-Command", "Start-Process -FilePath '%s' -ArgumentList '--daemon' -WindowStyle Hidden" % EXE], timeout=60)
    for _ in range(300):
        try:
            if "ready" in pipe_call("0.0.0 test", "__status_rows", {}).get("text", ""):
                break
        except OSError:
            pass
        time.sleep(0.3)
    for _ in range(360):  # the start reads the journals before it says what it found there (whole: minutes, on a busy PC)
        r = subprocess.run([EXE, "--status"], capture_output=True, timeout=60).stdout.decode("utf-8", "replace")
        if "Catching up" not in r:
            break
        time.sleep(0.5)
    # (whether keep_me_qz comes back isn't checked: at 200 names, the journal read whole brings more than that)
    check("since: the next start knows names were let go, and reads the journal whole", "let go so far" in r and "all of its journal" in r, r)
    subprocess.run([EXE, "--stop"], timeout=60)
    shutil.rmtree(os.environ["SEEK_HOME"], ignore_errors=True)
    del os.environ["SEEK_TEST_SINCE_MAX"]
    os.environ["SEEK_HOME"] = home0
shutil.rmtree(ROOT, ignore_errors=True)
shutil.rmtree(os.environ["SEEK_HOME"], ignore_errors=True)
shutil.rmtree(JOLT, ignore_errors=True)
# The website's corpus (web/) says what the code, the version and the benchmark say. Not on GitHub's machines: their
# shallow clone has no history to date the facts by.
if not CI:
    r = subprocess.run([sys.executable, "-I", os.path.join(os.path.dirname(HERE), "tools", "web_corpus.py"), "--check"], capture_output=True, timeout=120)
    check("web: the corpus is what tools/web_corpus.py writes from the code, the version and bench/results.json", r.returncode == 0,
          (r.stdout + r.stderr).decode("utf-8", "replace"))
print("\n%s" % ("all passed" if not fails else "%d failed" % fails))
sys.exit(1 if fails else 0)
