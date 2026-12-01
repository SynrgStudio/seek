---
title: How grep reads a folder
status: stable
updated: 2026-11-26
---

1. **The files.** When every `glob` is a name (`*.gradle`, `Cargo.toml`, `capacitor.config.*`), the files come from the drive index, with what the watchers saw made since, instead of a walk: a whole drive's few hundred matching names in milliseconds. They are left out as a walk leaves them out (`.gitignore`, dependency folders, hidden files, private places), and the ones in folders where something changed in the last 30 [grep_warm_days] days come first, the newest first: under a time budget, what the user worked on lately is searched before the rest. A folder the index doesn't have, or a glob on the path, is walked. On a drive where names made since the index were let go (more changes than are kept), a small folder is walked, and a big one still comes from the index, with a note that a file made since may be missing. Afterwards the folder is kept in memory as a walked one is (`memory.md`), unless it is a drive's root or holds more than 100,000 [grep_keep_names_max] names: the next searches there don't touch the disk.
1. **The walk.** One pool of up to 12 [grep_threads] threads both lists folders and takes files, files first, so the queue stays short. Results are sorted back into the order a single walk gives: a folder's files, then its subfolders, by name.
2. **The rules.**
   - At the root of each repository Seek adds the user's global excludes and `.git\info\exclude`, then each folder's `.gitignore` and `.ignore`.
   - Without any `!` rule, plain names and `*.ext` rules are looked up in a set instead of matched one by one.
   - Dependency and cache folders are skipped by name. So are private places (`privacy.md`), checked once per folder on the way down.
3. **The bytes.**
   - A file's first 8 KB [binary_probe_kb] tell whether it is binary; then the rest is never read.
   - For a literal pattern in ASCII, Seek looks for its bytes before decoding anything, since those bytes are the same in UTF-8 and in the system code page. A regex that is only plain texts joined by `|` gets the same first look.
   - The search starts at the pattern's rarest character, with `memchr`, and compares around it, folding case on the fly when needed. Most files end here.
4. **The text.** Only a file that may match is decoded: from UTF-16 by its mark, from UTF-8, or from the system code page. Then each matching line gets its line number, its column, and its context.
5. **Documents** go through the text filter Windows has for their type. The PDF filter that comes with Windows only accepts a stream, which the classic `LoadIFilter` can't give it, so Seek creates the filter itself and hands it one.
6. **3MF files** are zips of XML, and Windows has no text filter for them, nor for the deflate inside: Seek reads the zip itself (ZIP64 too) and inflates only the text parts, not the thumbnails. A mesh can be hundreds of MB of XML: it is read from the disk and inflated a few MB at a time, and searched in pieces that end at a line's end, each first looked at as bytes. So a 3MF of any size is read whole, in about 12 MB [grep_3mf_memory_mb] of memory.

**Limits of the reading:**

- A folder's files over 16 MB [grep_file_max_mb] aren't read, and the answer names them. A file given as the path is read whatever its size, in parts.
- `regex` uses the C++ standard library's engine. It looks at the first 4,096 [regex_line_chars] characters of a very long line.

**After the first search** the folder's text stays in memory: `memory.md`.
