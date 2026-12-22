# What changed in Seek's corpus

## 2026-12-22, Seek 0.8.21

- `project.version` is 0.8.21.
- `notes/tools.md`, the query table: `!target/` says so when every match is in a folder left out.

## 2026-12-19, Seek 0.8.20

- `project.version` is 0.8.20.
- `notes/tools.md`, grep: `Foo|Bar` is searched in one walk as a regex; documents are read after the code and text.

## 2026-12-18, Seek 0.8.19

- `project.version` is 0.8.19.
- `notes/how-it-works.md`, **How much it keeps**: a drive with names let go is walked again for an index of its own.
- `notes/tools.md`, the query table: a brace group whose choices are no whole word anywhere matches at the start of a word.

## 2026-12-15, Seek 0.8.18

- `project.version` is 0.8.18.
- `notes/how-it-works.md`, **How much it keeps**: the folders of the names let go are remembered, and a whole file name not found is looked for in them.

## 2026-12-11, Seek 0.8.17

- `project.version` is 0.8.17.
- `notes/tools.md`, find's **Summary**: `limit` and `offset` page through every folder.

## 2026-12-11, Seek 0.8.16

- `project.version` is 0.8.16.
- `notes/ranking.md`: a hyphen or an underscore typed for another separator still finds the name.

## 2026-12-11, Seek 0.8.15

- `project.version` is 0.8.15. The notes don't change.

## 2026-12-04, Seek 0.8.14

- `project.version` is 0.8.14.
- `notes/tools.md`, grep's **What it skips**: `large: true` reads the files over 16 MB, and what `ignored` and `hidden` cover; a match inside a long base64 run is left out as chance.
- `notes/cli.md`: `-a` includes the files over 16 MB.

## 2026-12-04, Seek 0.8.13

- `project.version` is 0.8.13.
- `notes/how-it-works.md`: **Priority** (it said **Low priority**): searches run at normal priority, the bulk work below normal.

## 2026-12-01, Seek 0.8.12

- `project.version` is 0.8.12. The notes don't change.

## 2026-12-01, Seek 0.8.11

- `project.version` is 0.8.11.
- `notes/grep.md`, **The files**: picked from the index, the files where something changed in the last 30 days come first. New fact, read from the source: `grep_warm_days` (30), cited there.
- `notes/tools.md`, grep's **time budget**: it is the whole call's; hidden folders are left out unless `hidden` is true, and the answer names them.

## 2026-11-30, the length of a hash

- New fact, read from the source: `find_hash_min_hex` (12). `notes/ranking.md` cites it where it says what a hash is.

## 2026-11-30, Seek 0.8.10

- `project.version` is 0.8.10.
- `notes/ranking.md`: a word without digits isn't looked for inside a hash, and a whole file name that nothing is called is said first.

## 2026-11-28, Seek 0.8.9

- `project.version` is 0.8.9.
- `notes/tools.md`, grep: lines keep their indentation (the rows don't); `self\.x` among the regex signs tried when a literal finds nothing.

## 2026-11-26, Seek 0.8.8

- `project.version` is 0.8.8.
- `notes/tools.md`, grep's **time budget**: an answer cut by it names the folders it didn't reach, and says when the time went to a first read from a hard disk.

## 2026-11-26, Seek 0.8.7

- `project.version` is 0.8.7.
- `notes/grep.md`, **The files**: after a search with name globs, the folder is kept in memory as a walked one is, unless it is a drive's root or holds more than 100,000 names.
- New fact, read from the source: `grep_keep_names_max` (100,000), cited there.

## 2026-11-26, the memory a 3MF takes

- New fact, read from the source: `grep_3mf_memory_mb` (12): the inflated text's pieces plus the compressed bytes' pieces. `notes/grep.md` cites it in **3MF files**.

## 2026-11-26, Seek 0.8.6

- `project.version` is 0.8.6.
- `notes/grep.md`, **3MF files**: read and inflated a few MB at a time, so a 3MF of any size is read whole (it said only one big part was inflated at a time).

## 2026-11-26, Seek 0.8.5

- `project.version` is 0.8.5.
- `notes/grep.md`: a sixth step, **3MF files**: read as zips, ZIP64 too, only their text parts inflated, a big mesh searched a few MB at a time.
- `notes/tools.md`: grep reads inside 3MF files, and how a match's path looks. `notes/cli.md`: the same in one phrase.

## 2026-11-25, Seek 0.8.4

- `project.version` is 0.8.4. The notes don't change.

## 2026-11-25, Seek 0.8.3

- `project.version` is 0.8.3.
- `notes/grep.md`, **The files**: on a drive where names made since the index were let go, a small folder is walked and a big one still comes from the index, with a note.

## 2026-11-25, the command line's numbers

- New facts, read from the source: `cli_names_terminal` (30), `cli_text_terminal` (50), `cli_recent_terminal` (30), `cli_pipe` (1,000), `cli_pipe_text` (2,000) and `recent_default_days` (7). `notes/cli.md` cites them where it gives those numbers.

## 2026-11-25, Seek 0.8.2

- `project.version` is 0.8.2.
- New note, `notes/cli.md`: the whole guide to the command line for people. The four commands, names, text and recent, every flag, what a terminal shows and what a pipe gets, exit codes, `seek i` step by step with each command, opening results and `SEEK_EDITOR`, and what isn't there yet.
- `notes/settings.md`: points to it.

## 2026-11-25, Seek 0.8.1

- `project.version` is 0.8.1.
- `notes/grep.md`: a first step, **The files**: when every glob is a name, the files come from the index instead of a walk.
- `notes/tools.md`: the same in grep's `glob`; under find, `path:` in the query and WSL's files.

## 2026-11-24, Seek 0.8.0

- `project.version` is 0.8.0.
- `notes/settings.md`: the command line for people: `seek report pdf`, `seek g`, `seek r`, the flags, colors in a terminal and paths in a pipe, and `seek i`, step by step.

## 2026-11-23, Seek 0.7.11

- `project.version` is 0.7.11. The notes don't change.

## 2026-11-23, Seek 0.7.10

- `project.version` is 0.7.10.
- `notes/how-it-works.md`, **How much it keeps**: the count of names let go is kept across restarts, the next start reads those journals whole for the ones still there, and a `find` below a small folder walks it meanwhile.

## 2026-11-23, Seek 0.7.9

- `project.version` is 0.7.9.
- `notes/how-it-works.md`: a new point, **How much it keeps**: up to 100,000 names made since the index, what builds make goes first, and a `find` that finds nothing after names were let go walks the folder or says so.
- New fact, read from the source: `since_max` (100,000).

## 2026-11-23, Seek 0.7.8

- `project.version` is 0.7.8.
- `cache_changes_max` is 500 (was 20,000): past that many changes a kept folder is read again whole. `notes/memory.md` says why.
- New fact, read from the source: `cache_wait_s` (2), how long a search waits for a folder being read into memory. `notes/memory.md` cites it, and says a search of one file never waits.

## 2026-11-23, Seek 0.7.7

- `project.version` is 0.7.7.
- `notes/ranking.md`: names with every word typed whole in them come before the ones that only have the letters; the score orders each group.

## 2026-11-19, Seek 0.7.6

- `project.version` is 0.7.6.
- `notes/tools.md`, grep: the regex signs that make a literal pattern be tried as a regex now include `colou?r` and a leading `(?i)`.

## 2026-11-19, Seek 0.7.5

- `project.version` is 0.7.5.
- `notes/tools.md`, grep, **The time budget**: game engines' sidecar files (`.import`, `.uid`, `.meta`) are read after the other small files, before the big ones.

## 2026-11-19, Seek 0.7.4

- `project.version` is 0.7.4.
- `notes/tools.md`, grep: a new point, **The time budget**: files over 256 KB are read after the smaller ones, and an answer cut with no match says so first and suggests a glob.
- New facts, read from the source: `grep_budget_s` (6) and `grep_later_kb` (256).

## 2026-11-16, Seek 0.7.3

- `project.version` is 0.7.3.
- `notes/ranking.md`: a swap of two neighbouring letters is half a mistake (only the name typed exactly is 100%), and an answer with only scattered letters says nothing is named like it, listing a few without a count.

## 2026-11-16, Seek 0.7.2

- `project.version` is 0.7.2.
- `notes/ranking.md`: the point on scattered letters now covers short words too, with examples of what still matches.

## 2026-11-15, Seek 0.7.1

- `project.version` is 0.7.1.
- `notes/how-it-works.md`: a new point, **Lost changes**: a batch a drive watcher loses is read again from the drive's change journal.

## 2026-11-14, Seek 0.7.0

- `project.version` is 0.7.0.
- `sizes` is gone from Seek: its section in `notes/tools.md` is removed, and `notes/overview.md`, `notes/install.md` and `notes/tools.md` say three tools again. `notes/limits.md` no longer lists sizes kept in the index as next.

## 2026-11-14, Seek 0.6.1

- `project.version` is 0.6.1.
- `notes/tools.md`, sizes: a folder that is all one subfolder isn't counted as a level of `depth`.

## 2026-11-14, Seek 0.6.0

- `project.version` is 0.6.0.
- A fourth tool, `sizes`: `notes/tools.md` has a section for it, `notes/overview.md` and `notes/install.md` name it.
- `notes/limits.md`: sizes kept in the index is next.

## 2026-11-11, the Rust client's license and bundled option

- `notes/programs.md`: `seek-client` is MIT OR Apache-2.0, can be used from the repository before it is published, and has a `bundled` option that carries a Seek release inside a program.

## 2026-11-11, for the ranking, the index and grep's history

- New facts, read from the source: `rank_match_scale` (8), `rank_depth_max` (40), `rank_exact_program`, `rank_exact_name` and `rank_program`. `notes/ranking.md` now gives the score's formula: $8\,(m + r) - \min(d, 40) + \sum b$. The exact-name and program points are inside the 8, not added after it.
- New facts for the drives' sizes in the index times: `index_ssd_names_millions`, `index_ssd2_names_millions`, `index_hdd_names_millions`.
- New table `data/grep_history.json`: grep's history with the times in seconds and the files read as numbers.

## 2026-11-11, Seek 0.5.1

- `project.version` is 0.5.1.
- `notes/tools.md`: a query like `.git` also finds folders with exactly that name.

## 2026-11-11

The corpus is new, for seek.synrgs.tech built by PORTFOLIO. It holds everything the old page (`site/`) said, updated to Seek 0.5.0.

- **`facts.toml` is written by `tools/web_corpus.py`.**
  - It reads the measurements from `bench/results.json`, the version from `src/version.h`, and the design's numbers (threads, sizes, the ranking's points) from the source code.
  - Seek's tests fail when it is out of date.
  - Don't edit it by hand.
- **`data/results.json`** is a copy of `bench/results.json`, kept equal by the same script.
- **Notes**, one topic per file: `overview`, `problem`, `tools`, `method`, `results`, `published-elsewhere`, `how-it-works`, `index`, `ranking`, `grep`, `memory`, `journey`, `privacy`, `install`, `settings`, `programs`, `limits`. A number in a note has its fact's key after it, in brackets.
- **Changed from the old page:**
  - `find` scans names on up to 16 threads, not 8 (since 0.4.4): `name_scan_threads`.
  - The old page said "40× faster than ripgrep". The measurement says 45×: `text_vs_ripgrep`.
  - New since that page: `find` below a folder follows `.gitignore` (0.4.7); `!folder/` and `{a,b c}` in queries; `recent` with `walk: false` and opened files; the protocol for programs (0.5.0, `notes/programs.md`); the installer stops a Seek running from anywhere.
  - The benchmark is said to be of Seek 0.1.0, which it is (`project.bench_seek_version`).
- **Left out on purpose:**
  - The old page's "about 30 ms for a drive" for building the children lists, "from 5.2 ms" before them, "25,000 scratch files" and "0.3 ms per call" in grep's history. They were one-off observations while writing the code, not in the benchmark.
  - Seek's own search window (`rules.md`).
- **Media:** `seek-512.png`, `seek-256.png` and `seek.ico`.
