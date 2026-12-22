# Changelog

## 0.8.21

- **`find` says when every match was left out by `!folder/`.** A program that exists only in build output, `<name>.exe !target/ !dist/`, answered "no name has those letters in order; these are close (typo-tolerant)" and 30 unrelated names: it read as if no such file were anywhere, when 27 copies existed, all in the folders left out. Now, when there is no match outside them, the answer says that every name like it (and how many) is in a folder the query leaves out, names those folders, and lists no close names.

## 0.8.20

- **`grep` with `Foo|Bar` and no `regex` searches the alternatives in one walk.** A literal with a regex sign that found nothing was tried again as a regex, but not after the time budget cut the first walk (0.8.11, so as not to spend a second budget). On a repository on a hard disk, `A|B|C|D` (four phrases) spent the 6 s budget on the literal text, found nothing, and the answer only said that `|` is a regex sign; `git grep` answered at once. Now plain texts joined by `|` are searched in one walk as that regex, which finds every line the literal would; the answer gives the literal's own lines when there are some, and otherwise the regex's, saying so.
- **Documents come after the code and text in a walk.** PDF and Office files, read through Windows' filters, which are slow, now wait with the files over 256 KB, so under a time budget the code, notes and data files are searched first.

## 0.8.19

- **A drive with names let go is walked again, for an index that has them.** Seek keeps up to 100,000 names made since a drive's index; past that it lets the oldest go, and a file made late in the evening was missing from a search on every drive by the next morning. Jolt reindexes on its own schedule. Now, when names were let go on a drive, Seek walks it again in the background, below normal priority, and uses that index: at most once an hour on an SSD (a drive of 2.2 million names took 22 s here), once a day on a hard disk, which takes many minutes. An index of Seek's own is now dated from when its walk began, so what is made during the walk isn't lost.
- **Below a folder, an answer with nothing says names may be missing.** With names let go on its drive, `find` with `path` still said "what was created since is watched".
- **A brace group matches at the start of a word.** `{tooth,christ,santa}` found nothing in a folder with a file whose name starts with `Toothbrush`: each choice had to be a whole word. Now, when no choice is a whole word in any name, they may start a word, as `tooth` starts `Toothbrush` and `christ` starts `Christmas`, and the answer says so; `brush` inside `Toothbrush` still doesn't match, and `{alpha,beta}` still finds `Alpha`, not `Alphabet`, when there is one. Text in quotes stays whole words.

## 0.8.18

- **`find` on every drive finds a recent file by its whole name even after its name was let go.** Seek keeps up to 100,000 names made since the index; on a PC where builds run all day, a file made a few hours before can be let go. A search for its exact name then answered "nothing is named …" and 32 names with its letters, while the same search with its folder as `path` found it. Now the folders of the names let go are remembered (far fewer than the names, and kept across restarts), and a whole file name that nothing is called is looked for on the disk in them, and in the folders where something changed lately, for 1.5 s at most.
- **Fuzzy matches no longer hide that a name may be missing.** Only an answer with nothing said that names made since the index were let go. Now one with only similar names says it too, and to give the folder as `path`.

## 0.8.17

- **`find`'s summary pages through every folder.** Asked for every folder that is a collection of STL files, `summary` gave the 8 fullest of 165, "… 165 folders in all", with no way to the others; listing the 11,537 files instead was the only other way. Now, with `summary`, `limit` says how many folders to list and `offset` where to start, the fullest first, and the answer says how to get the next page. The first page keeps the areas, extensions and drives; the later ones list only folders. (Sizes per folder were asked for too: Seek's index keeps names, not sizes, so it doesn't give them.)

## 0.8.16

- **`find`: a hyphen or an underscore typed for a space still finds the name.** `foo-bar.exe` didn't find a program called `Foo Bar.exe`: the hyphen was one more letter to find in order, and no name had it. Now a word that doesn't match as typed is tried again without its `-` and `_`, so the separators stand for one another. As typed comes first, so a name with the hyphen itself stays an exact name; without them, a word must match for real, not only by letters scattered along a name.
- **An answer with nothing no longer reads as if the name asked for were deleted.** When every name like the query that the index had was gone from the disk, `find` said "Nothing named like … still exists (the index had some that are gone)", and an agent told the user the program had been deleted. Now it says "Nothing named like …" and then that the index had N names like it that aren't on the disk any more.

## 0.8.15

- **The background process no longer holds the folder it was started from.** It kept the current folder of whoever started it (an agent's session in a project, the first call of the day), and Windows doesn't delete a folder a process holds: after the project moved to another drive, its old folder emptied but stayed, "being used by another process", for as long as Seek ran. Now the background process moves to the system folder as it starts, and Seek starts it from there. The Rust client does too, and `PROTOCOL.md` says so for other programs that start it.

## 0.8.14

- **`grep` reads files over 16 MB with `large: true`.** The description said files over 16 MB were skipped "unless ignored is true", but `ignored` never covered size: a search of 1,660 chat logs with `ignored: true` left 76 big ones out, and 6 of them had the text. `ignored` stays about `.gitignore` and dependency folders; the new `large: true` reads the big files, in parts, as a file given as the path always was. The answer naming the big files left out says how to read them, and the description says which option covers what. `seek g -a` includes them.
- **A match inside a long base64 run is left out as chance.** In logs with images embedded as base64, a short word showed up inside the encoded data, on lines of 100,000 characters. A match inside a run of 256 or more base64 characters (capitals, small letters and digits) is now left out, and the answer says how many were; a pattern of 32 characters or more is still looked for there, as it may be base64 itself.

## 0.8.13

- **Searches don't wait for the CPU while builds run.** The background process ran entirely below normal priority, so that it would never compete with the user's work. But then, while a build took every core at normal priority, the searches agents wait on starved too: a regex grep of 7 Kotlin files answered "stopped at the time budget (6 s) before finding a match, after 0 files in 13,392 ms", and a `find` in the same folder took 27 s, while ripgrep, at normal priority, answered at once. Reproduced with every core busy: 25 to 38 s for a grep of 7 files. Now the process runs at normal priority, and only its bulk work runs below normal on threads of its own (indexing, reading folders into memory, the periodic saves): the same grep under the same load takes 0.5 to 0.8 s.

## 0.8.12

- **A hidden folder left out isn't listed as one the time didn't reach.** A grep of a user's folder cut by its budget said "Not reached: …, AppData\Local, …" and, two lines below, that AppData was left out for being hidden, which read as if it would have been searched with more time. Now a folder that is hidden (or inside one) goes only in the line about hidden folders.
- **The budget holds right after the background process starts.** A grep with name globs waited up to 15 s for the indexes to load and the drives' journals to be read, whatever its budget: a 3 s grep took 18 s. Now each wait is at most half the budget.

## 0.8.11

- **`grep` with name globs on a big hard disk reads from the start, and keeps to its budget.** On the root of a 1 TB hard disk, `*.{html,js,jsx,ts,tsx,py,mjs}` answered "stopped at the time budget (60 s) before finding a match, after 0 files in 114,853 ms". Three things added up:
  - picking the 18,000 files from the index took 18 s on a cold disk, outside the budget. Now the budget is the whole call's;
  - each file's attributes were all read before the first file was searched, and on a cold disk that was the whole budget. Now each file is looked at and searched by the same thread, the big ones in a second round, so the search starts at once;
  - a pattern with capitals that found nothing was searched again ignoring case, with a budget of its own, even after the first search ran out of time. Not any more after a cut.
- **Picked from the index, the files where something changed lately come first.** Under a time budget, the folders with a change in the last 30 days are searched before the rest, the newest first, and a cut names the folders not reached, as a walk does.
- **Hidden folders left out are named.** A grep of a user's folder never reached `AppData`, a hidden folder, and didn't say so: the project looked for was there. Now the answer says "Hidden folders were left out (AppData, …): hidden: true searches them too."

## 0.8.10

- **`find` doesn't match a word inside a hash.** Looking for `cdb.exe` (a debugger that wasn't installed) answered 39 matches, nearly all Rust build scripts named like `build_script_build-9a1e767e9238dcdb.exe`, whose hex hash holds c, d and b in that order by chance. Now a word without digits isn't looked for inside a run of 12 or more hex characters with a digit among them, for names nor for close ones; a word with digits (`9238dcdb`) still finds the hash.
- **A whole file name that nothing is called is said first.** `cdb.exe` now answers "nothing is named "cdb.exe"; these have its letters in that order" before the names like `make2compdb.exe`, instead of a plain count that reads as found.

## 0.8.9

- **`grep`: an escaped dot right after a word is a regex sign.** `self\.snapped_point = None`, literal, found nothing, and wasn't tried as a regex as `a|b` is: `\.` counted only after something that isn't a letter, so that a path like `src\data` isn't taken for `\d`. Now `\.` always counts (a literal that finds nothing is the only case where it matters, and the answer says it was tried as a regex), and `\d`, `\w`, `\s`, `\b` after a letter count when a quantifier follows (`\s+`, `\d{2}`).
- **`grep` keeps each line's indentation**, matching and context lines alike, up to 40 characters. Without it, a Python method and its body all showed at column 0, so the nesting couldn't be told and the agent opened the file. The protocol's rows (`grep.rows`) give the line without it, as `PROTOCOL.md` says.

## 0.8.8

- **A `grep` cut by its time budget says where the rest is, and why.** A literal in a folder of 3,400 C++ files on a hard disk, read for the first time, stopped at the 6 s budget after 1,800 files without its match; the answer only suggested a glob. Reading those files cold took 42 s for Python too, and 0.3 s once Windows had them, so the disk was the cost, not the search. Now the answer:
  - names the folders the walk didn't reach (two levels below the path, the fullest first);
  - says, on a hard disk, that a first read is slow and a search again soon is faster;
  - says, when `ignored: true` was given for a folder that is itself in what `.gitignore` leaves out, that it is searched without `ignored` too, and then kept in memory for the next searches (with `ignored`, it isn't kept): in that folder, 6 ms from the second search on.
- The first search from a hard disk said "the next searches here come from memory"; it says now that the folder is being read into memory for them, which takes a few seconds.

## 0.8.7

- **A folder searched with name globs is kept in memory afterwards, as a walked one is.** Since 0.8.1 a grep whose globs are all names (`*.rs`) takes its files from the index, but then the folder wasn't kept in memory, so every search read the files from the disk again. On a hard disk, with builds running, a grep for a literal in 360 `.rs` files of a repository took 10 to 20 s each time the system's cache had dropped them. Now the folder is kept in memory after that first search (unless it is a drive's root, or holds more than 100,000 names besides what is ignored): the next ones answer in milliseconds. A folder already kept doesn't go to the index first at all. The first search's answer says it read from a hard disk.

## 0.8.6

- **`grep` reads 3MF files of any size.** 0.8.5 inflated each part whole and passed over a part bigger than 256 MB, saying "files over 16 MB weren't read": a 42 MB and a 223 MB project, detailed models, the ones likely to carry painting. Now a part is read from the disk and inflated a few MB at a time, and searched in pieces cut at a line's end, keeping only the 32 KB a later copy may reach back into: any size, in about 12 MB of memory. In the folder of the report, 7 parts and 125,478 matching lines, the same as Python's `zipfile`, where 0.8.5 found 3 parts. It is faster too: a folder with 2.8 GB of XML inside its projects took 8 s, now 5.

## 0.8.5

- **`grep` reads inside 3MF files.** A 3MF (a 3D printing project, Bambu Studio's and PrusaSlicer's) is a zip of XML parts, like an Office file, but Windows has no text filter for it, so an attribute such as `paint_supports=` in 1,400 projects found nothing, and the agent wrote a script to open each zip. Now grep reads the zip itself, ZIP64 included, and inflates only the text parts (meshes, settings, metadata; not the thumbnails). A match's path is the file's and then the part's (`model.3mf\3D\Objects\object_1.model`), with that part's own line numbers. Checked against Python's `zipfile` on 600 projects here: the same lines, to the last one. A mesh can be hundreds of MB of XML: it is searched a few MB at a time, and only one part that big is inflated at a time. Folders kept in memory don't keep 3MF text: it is read at each search.
- **`recent` on every drive, asked further back than Seek has watched,** says first that a folder given as `path` has its dates read from disk. It was said at the end of the answer, and easy to miss.

## 0.8.4

- **A `grep` that finds nothing no longer spends seconds suggesting names.** When the text could be a file's name, grep suggests names like it below the folder. On a drive where names made since the index were let go, that suggestion walked the folder for up to 4 s, and more than once, so a grep that searched 535 files in 0.2 s answered after 16 s. The suggestion now comes from the index only.

## 0.8.3

- **`grep` with name globs keeps to the index on a busy PC.** 0.8.1 walked the folder instead whenever names made since the index had been let go on its drive (more changes than Seek keeps, which a PC running builds all day reaches within hours). So on that PC the same grep on the root of a 1 TB hard disk still stopped at its 30 s budget after a couple of hundred files. Now, as `find` does, a small folder (up to 20,000 names) is walked, and a big one still takes its files from the index: 535 files, complete, in under a second. The answer then says that a file made since the index may be missing, and to give its folder as `path` to walk it.

## 0.8.2

- **The command line for people, three fixes found while writing its guide** (`web/notes/cli.md`):
  - `seek g text -e cpp,h` searched every file: `-e` was only read for names. Now it is `*.cpp` and `*.h`;
  - `-g` given twice kept only the last one. Now each adds a glob: `-g *.md -g !*.min.js`;
  - `seek "final draft"` looked for the two words apart, so `final big draft.md` matched too. Words given in quotes are now looked for as typed.

## 0.8.1

- **`grep` with name globs takes the files from the index, instead of walking the folder.** With ten globs that are names (`*.gradle`, `*.kts`, `Cargo.toml`, `README.md`, …) on the root of a 1 TB hard disk full of project copies, the walk stopped at a 30 s budget after 282 files. Now when every glob is a name, the files that have them come from the drive index, with what the watchers saw made since: 535 files, all of them, in 0.3 s. They are left out as a walk leaves them out (`.gitignore`, dependency folders, hidden files, private places), and the answer says the files came from the index. A folder the index doesn't have, a glob on the path, or a drive where names were let go is walked as before.
- **`find`: `path:C:\x` in the query is taken as the folder.** It was looked for as part of a name, and the answer was "Nothing named like …". Another `word:` that isn't a filter (`name:`, `dir:`) stays in the name, and the answer says it isn't one.
- **`find` says where WSL's files are.** The Linux files of a WSL distro aren't on the drives Seek indexes. An answer with nothing on every drive now names the distros and the path to look there (`\\wsl.localhost\Ubuntu\home`, walked), and the `path` parameter says so. The distros are read from the registry, so WSL isn't started for it.

## 0.8.0

- **A command line for people.** Until now a search from a terminal was `seek --cli find "{\"query\":\"report .pdf\"}"`. Now:
  - `seek report pdf` finds names, `seek g TODO src` finds text in the files below a folder, `seek r 2h` lists what changed lately, with short flags: `-p` folder, `-n` how many, `-d`/`-f` folders or files, `-e pdf,md`, `-s` counts by type and folder, `-a` ignored folders too, `-o` open the first; for grep `-i`, `-c`, `-x`, `-g *.md`, `-v`;
  - in a terminal, colors: the folder dim, the letters typed lit in the name, grep's file, line and match each in its own; paths open when clicked in Windows Terminal and VS Code. `NO_COLOR` and `--color never|always` are honored;
  - in a pipe, one full path a line (grep: `path:line:text`), and exit code 1 when nothing is found, so it goes into other commands;
  - `seek i report pdf` goes step by step: each line typed changes the search and shows it again (`-p ~/Projects`, `-n 50`, a word more, `-word` out, a flag again undoes it), Enter shows more, a number opens that result, `o`/`c` show it in its folder or copy its path, `g text` searches inside the files, `u` goes back, `?` gives the search as one command.

  It asks the background process with the commands for programs (`PROTOCOL.md`), so its answers are the same search agents get. `seek` with no arguments is still the MCP server, and `--cli`, `--call` and the rest are unchanged.

## 0.7.11

- **`find` with nothing: the index's age is the drives' own, and the note about names let go reads as one.** It gave the oldest drive's index age ("10 h ago") even when the file asked for was on a drive indexed 6 h ago, and said "what was created since is watched." right before "some names made since were let go". Now it gives the age of the drive below `path`, or the span over every drive ("from 6 h ago to 10 h ago, by drive"), and says "what was created since is watched, but more changes came than are kept, so some of those names were let go …".
- **`seek --status` doesn't make up a count of names let go.** When it only knew that some were (from a file an older Seek saved), it said "2 let go so far"; now it says "some", and saves it as unknown.

## 0.7.10

- **Names let go are found again after a restart, and a folder is walked while some are missing.** 0.7.9 let go of build output first, but two things still hid what an agent made:
  - the count of names let go lived only in the running process. After an update the new one didn't know, gave no warning, and read the change journal only from where the last run stopped, so what had been let go stayed lost. Now each drive's count is saved (`#letgo` in activity.txt) and cleared by a newer index. A start with names let go reads that drive's journal whole, from its index on, and finds again the ones still there. A file saved by an older Seek doesn't have the count, so a saved list near the limit counts as one;
  - `find` below a folder walked it only when it found nothing, so a partial answer (2 of 9 files named `bench…`) hid the rest. Now, while names are let go on that drive, a folder with up to 20,000 names in the index is walked: 9 of 9.

## 0.7.9

- **What builds make no longer pushes out the files people made.** Seek keeps up to 100,000 names made since the index; past that, the oldest went. On a PC running builds and game engines all day, about 110,000 changes came in an hour, two thirds of them build output (`target`, `incremental`, `.godot`, …), so a script an agent wrote two hours earlier was let go, and `find` answered "Nothing named like … on all drives". Now names in dependency, cache and build folders (`target`, `incremental`, `.godot`, `obj`, `build`, `deps`) go first, then the oldest.
- **When names were let go, `find` says so, and looks.** An answer with nothing on every drive says that some names made since the index were let go, and to give the folder as `path`. A `find` with `path` that finds nothing walks that folder. `seek --status` says how many were let go.

## 0.7.8

- **`grep` doesn't wait on the folders kept in memory after many changes at once.** Right after a `git checkout -f` in a kept folder, with the disk busy, greps took 5 to 22 s, past their 6 s budget: one 4 KB file took 5 s, 52 small files 22 s. Three waits added up:
  - a grep of one file first brought the whole kept folder up to date, applying every change the watchers had seen, one file at a time, and then read the file. Now a single file is just read;
  - a kept folder applied up to 20,000 changes one by one before answering. Past 500 now, it is let go and walked again, on a dozen threads;
  - a search waited up to 10 s for a folder being read into memory, and then walked on its own. Now it waits 2 s at most.

## 0.7.7

- **`find`: a name with every word typed whole comes before a name that only has their letters.** What the user did lately is worth thousands of points (changed in the last hour: +3,000), more than the matching tells a name that has the words apart from one with their letters close together. So for "Boar stl", printer profiles copied minutes before (`…-polaris-5-5.toml`, with b-o-a-r and s-t-l in them) ranked above `Boar.stl`, which came 9th. Now the names that hold every word as typed come first, and the score, what the user did included, orders each group.

## 0.7.6

- **`grep`: `(?i)` and `.?` are regex signs.** A literal pattern that finds nothing is tried as a regex when it has a regex sign, and these two weren't among the signs: `(?i)mirror.?studio` without `regex: true` answered "0 matching lines" and nothing else, in a folder where it matches. Now it is tried as a regex and found, and the answer says so. `(?:` counts too.

## 0.7.5

- **`grep` reads game engines' sidecar files after the other small files.** In Godot projects, the `.import` and `.uid` files beside each asset and script outnumber the scripts about four to one, and they are small, so 0.7.4's big-files-last order didn't put them after the scripts. Over a folder of sibling Godot repositories, the budget still ran out before reaching the one script with the word. Now `.import`, `.uid` and Unity's `.meta` are read after every other small file, and before the big ones. On a first search of 18,000 such files with a 0.5 s budget, 0.7.4 stopped with no match both times, and 0.7.5 found it both times.

## 0.7.4

- **`grep` reads big files last.** Under the time budget, a folder of sibling repositories full of big assets used it all up on the first few: an agent searching for a word in a script got "0 matching lines … Stopped at the time budget", and the script was in a repository the walk never reached. Now files over 256 KB wait until every smaller file and folder has been read, so the code comes first wherever it is. Searching all of a folder takes as long as before.
- **A `grep` cut by the budget with no match says so first:** "stopped at the time budget (6 s) before finding a match, after 4,314 files … there may be matches in the rest", instead of leading with "0 matching lines". It names the kinds of file it met most (`*.gd 800, *.gltf 47`), for a `glob`. A budget under a second is written as such ("0.5 s", not "0 s").
- `grep` skips more binary formats by name: game engines' imported and packed assets (`.ctex`, `.stex`, `.scn`, `.mesh`, `.sample`, `.oggvorbisstr`, `.pck`, `.uasset`, `.umap`) and `.wasm`.

## 0.7.3

- **Close names: two neighbouring letters swapped are half a mistake, not none.** "wolf" found `Snowflake1.png` as "close to what was typed: 100%": its "owfl" is "wolf" with two swaps, and swaps were free. Only the name typed exactly is 100% now: "wolf" is 87% in `Wlof` (one swap) and 75% in `Snowflake` (two).
- **`find`: when only names with the letters scattered along them are there, nothing is named like it.** The answer said "these have them scattered along the name (about 5,023 matches)", and a count like that reads as many real matches. Now it says "Nothing named like …", that some names have the letters scattered along them, most likely by chance, and lists the first five (`offset` for more). The rows for programs are as they were.

## 0.7.2

- **`find`: a short word's letters scattered along a name aren't a match.** Words of six letters or more already had this rule; shorter ones matched as long as their letters were in the name in order, wherever they were. So "wolf" found `WhiteOak_ShelF.png`, a two-word query found thousands of build folders with hash names, and the counts were far too high ("wolf" on every drive here: about 59,762, now 1,872). Now a short word that isn't in the name whole, with a stretch of its letters starting in the middle of a word more than two letters after the one before, matched by chance: it is counted apart and shown only when nothing better is there, under "no name has those letters together". Initials and abbreviations still match: "wolf" in `Wide_Oval_Lamp_Frame`, "tstpy" in `test.py`.

## 0.7.1

- **What a drive watcher loses is read from the drive's journal.** When too many changes come at once (a script making folders, a build, a big copy), Windows drops the watcher's batch, and before this the names in it never reached `find` until the next index: an agent found folders made before and after a burst, and none of the ones made during it. Now each lost batch is read again from the NTFS journal on a thread of its own, from where the watcher last was:
  - names made or renamed in it are known again;
  - deleted and renamed-away names go. The journal doesn't give names to programs that aren't an admin, so the folders they were in are checked against what is in them now;
  - `seek --status` says how many batches were lost on each drive and how many names were found again in them.
  - Tested with every batch dropped on purpose: 500 folders made, one renamed, all 500 known and the old name gone.
- **`find` below a folder: matches only inside a folder `.gitignore` leaves out are shown, saying so, also when that folder is walked.** A folder newer than the index is walked, and the walk didn't go into ignored folders, so their matches weren't counted and the answer was a plain "Nothing named like", with no hint that `ignored: true` would find them. Now it looks there when nothing else matched, as it already did for indexed folders.

## 0.7.0

- **The `sizes` tool is gone.** It came in 0.6.0, and the maintainer decided Seek shouldn't have it: Seek finds files and text, and what takes up a drive's space is another tool's job. Agents that called it get "unknown tool"; the other three tools are as they were.

## 0.6.1

- **`sizes`: a folder that is all one subfolder isn't a level of `depth` either.** It wasn't listed already (`Users`, when it is all `Users\me`), but it still used up a level: with `depth: 3`, a 63 GB project folder three levels below `Users\me` was left out, while the same depth reached three levels below `Windows`. Now `depth` counts only the folders that are listed, and the heading says so.

## 0.6.0

- **A fourth tool, `sizes`: what takes up the space below a folder or on a whole drive.**
  - It answers with the biggest folders a few levels down (`depth`), with their share and their files, and the biggest files.
  - Asked "the 10 heaviest folders on C:", an agent had nothing in Seek, and walked the drive in PowerShell for minutes. `sizes` reads the disk on several threads, the way Seek indexes a drive without Jolt: all of C: here, 2.2 million names, took 3.4 s.
  - On a drive it compares its total with the space in use. It says what it left out: folders it couldn't read, private places, links and junctions (not followed), files only in the cloud.
  - `time_budget_ms` caps it, 60 s by default.
  - The index keeps names, not sizes: keeping sizes in it, so that `sizes` needs no walk and `find` can sort by size, is the next step.

## 0.5.1

- **`find` finds a folder by its own dot name: `.git`, `.vscode`, `.github`.** A query like `.git` is an extension filter, and an extension never matched a folder, so a search for `.git` folders listed only the small `.git` files of worktrees, and below a repository answered "Nothing named like". Now a name that is exactly what was typed matches as a folder too, as a dotfile like `.gitignore` already did as a file. Files with that extension still match (`app.vscode`), and `type: folder` keeps only the folders. Inside a repository, `.git` is among what `find` leaves out below a folder, so it is shown from there, saying so.

## 0.5.0

Seek's protocol for programs, version 1: what any program can count on when it asks Seek through its pipe. The first step for client packages in Rust, Python and npm ([roadmap](https://github.com/SynrgStudio/seek/issues/27)).

- **[PROTOCOL.md](PROTOCOL.md)**: the whole protocol as a spec. It covers the messages, every command's arguments and rows, the error codes, how a program starts Seek or a copy of its own, and what version 1 promises to keep.
- **Stable names** for the commands for programs: `find.rows`, `grep.rows`, `recent.rows`, `status.rows` and `opened`. The names they had before (`__rows` and the like) keep working.
- **`hello`**: what a program is talking to (Seek's version, the protocol versions it speaks, the `seek.exe` running, its data folder, and whether the index is loaded), answered without touching the index.
- **`stop`**, for a program that brings a newer Seek than the one running.
- **Every reply says the protocol's version (`api`)**, and an error says its kind in `code`: `bad_args`, `not_found`, `not_a_folder`, `private`, `index_loading`, `unknown_command`, `api_too_new`, `bad_request` or `failed`. A request for a newer protocol than the daemon speaks is answered with `api_too_new`.
- **`find.rows` takes `max` inside `args` too.**
- **The installer stops a running Seek wherever it runs from**, a copy a program carries included. Before, it stopped one only when Seek was already installed.
- **Tests keep the replies' shapes** (`tests/protocol/v1.json`): a shape that changes fails the tests, old names included.

## 0.4.10

- **`__status_rows`**, for programs, through the pipe: Seek's version, and for each drive whether its index is loading, being made for the first time (with the names found so far), ready or missing, whose it is (Jolt's or Seek's own) and when it was taken. A program can say "Seek is indexing D: (812,345 names)" while the first index is made, instead of making up a percentage. README has the format.

## 0.4.9

- **`recent` right after Seek starts waits for what the last run saw.** The first call after the background process started (after an update or a reboot) could come before the saved activity was read: it answered with almost nothing, and "changes seen live since 0000-00-00". It now waits for that, as `find` does: about a second, once.

## 0.4.8

- **`recent` answers sooner, above all with `walk: false` or a `path`.** It asked whether each path it had seen change was left out by a `.gitignore`, which reads the disk, before asking whether its name was wanted at all; now the cheap questions come first, and the answers about `.gitignore` are kept for a minute between calls. Here, with a `path` and `walk: false`, from about 55 ms to under 10; with a query on every drive, about three times sooner.
- **`!folder/` on every drive costs little**: the names of the folders on the way up are compared, without making the path of every name that matches.

## 0.4.7

- **`find` below a folder leaves out what `.gitignore` leaves out there, and dependency and cache folders**, as `grep` already did: a search for notes in a Rust repository listed the files in `target` too, and in one repository here 449 of 509 `.md` files were in ignored folders. The answer says how many were left out, and `ignored: true` lists them. When a name is only in there, it is shown from there, saying so. Searches on every drive are as before.
- **`!folder/` leaves out what is in that folder** (`ext:md !target/`, `!docs/old/`). `!word` still leaves out names with the word.
- **For programs that list the answers themselves**, through the pipe: `__grep_rows` gives grep's matches one per line, with the path, line, column and text; `__recent_rows` gives recent's files with the time in Unix seconds and what happened, and `walk: false` skips reading the dates on disk; `__opened` tells Seek a program opened a file, so it ranks as used and `recent` lists it as opened. README has the details.
- **`recent` takes `walk: false`** too, and a path fragment in its query (`src/ .md`, `!target/`).
- **`grep` says when a slow first search read a hard disk**: the next ones come from memory.

## 0.4.6

- **`find` takes `{alpha,beta gamma}` as "a name with one of these in it".** A group in braces on its own was read as a wildcard that had to be the whole name, so `{report,summary} .pdf` found nothing even with both files there, and a space inside the braces split the query into words. Now a space inside braces belongs to the alternative, and braces alone match names that have one of the alternatives as typed, as whole words, like "in quotes". With the rest of a name around them (`{alpha,beta}.stl`, `*{2024,2025}*`) they are still a wildcard.

## 0.4.5

- **`find` with a folder and an extension, like `docs/ .png`, finds what is in that folder.** A part of the path was looked at only among the best 2,000 names kept, and with nothing but an extension or a common word those are the shallowest on the PC: a folder a few levels down had none of them, and the answer was "Nothing named like that" with the files right there. `src/main` listed a fraction of what it should for the same reason. Now the path is checked for every name that matches, so the list, its count and `summary` are of that folder.

## 0.4.4

- **`find` answers about three times sooner.** On a PC with 4.9 million names, a search by name went from 100–150 ms to 40–50 ms, and one with a wildcard (`*.blend`) from about 400 ms to 100 ms. Seek's window searches at every letter typed, and the wait showed. What changed: each thread reads names that are next to each other in memory instead of one in eight; scoring a match no longer asks for memory, nor twice whether the name is a program; turning the best matches into paths and ranking them by what the user did lately runs on several threads; the list of what was created since the index is made once, not at every search; and wildcards compare letters without a call for each.
- **The same search always lists equal scores in the same order**: the index's. Before, which thread had read a name could decide it.

## 0.4.3

- **`grep` takes a pattern like `var\("NAME` as a regex when the text itself isn't there.** A literal pattern with regex signs that finds nothing is tried as a regex, but a backslash right after a letter was read as a path's (`src\bin`), so `std::env::var\("ABC` answered 0 matches without saying why. A backslash before a bracket or a quantifier (`\(`, `\[`, `\{`, `\|`, `\?`, `\*`, `\+` and the closing ones) is now a sign wherever it is, and the answer says it searched as a regex.

## 0.4.2

- **A file made and then changed is still found after Seek restarts.** What was created since the index was taken is kept between runs in `activity.txt`, but that file held only each path's last change, and the newest 40,000: a file created and saved again was written down as changed, and after a restart (an update, a reboot) `find` no longer knew it until the next index, even by its exact name. On a busy day a new folder could drop off the end the same way. Now what the index lacks, and what it still has that is gone, are written down whole.

## 0.4.1

- **Rows for a program's own list.** The background process answers a new request on its pipe, `__rows`: a `find` whose answer is a count and one line per result (`D` or `F`, a tab, the path), up to as many as asked, for a program that lists the results itself. Seek's window, a search box for people in a repository of its own, is the first to use it. Nothing is read from the drive for those rows, the calls aren't written to the log or counted in `--stats`, and a program of any version is served.

## 0.4.0

- **The folders in memory come back after a restart.** The background process remembers which folders it kept for `grep` (their paths, in `kept.txt`) and reads them again when it starts, so the first search after an update or a restart is answered from memory. Before, it walked the drive again: on a folder of 10,800 files that had left the system's cache, 6 s and a partial answer, cut by the time budget.
- **`grep` runs a regex of plain texts joined by `|` as text,** without the regex engine: `foo|bar baz|x\.y`, which is how agents write most of theirs (93 of the 130 regexes with `|` in two days of calls). Files with none of the texts are passed over without being decoded, like for a literal pattern. The 93 over 10,800 files read from the drive: 183 s before, 19 s now; `ERROR|FATAL` in a log of 177 MB, 3.1 s before, 0.5 s now. And these find matches past the first 4,096 characters of a very long line, which the regex engine doesn't look at.
- **`seek --stats`** shows what agents asked, by day and tool: how many calls, the time half of them and 95 of 100 took, how many found nothing, how many were cut by the time budget, and how many failed. It is kept in `stats.txt`, past the log's rotation (the log holds about two days), so Seek can be compared over time; the first time, it starts from what the log still has. The command line and Seek's own tests and benchmark aren't counted.
- **The build on GitHub runs the tests on every push again,** and no longer publishes: releases are built, tested and published from the maintainer's PC, and the README says so. Before, each release cancelled that run, which left the README's badge failing.

## 0.3.7

- **Ready for what Jolt learns next** (Jolt's PR #146): `usage.txt` lines with a fourth column, `file`, are files opened from Jolt or chosen in its Ctrl+P. Such a file ranks higher in `find` ("opened in Jolt"), above the folder heat that applies to the others, and `recent` lists it. And `picks.txt`, what was chosen in Ctrl+P for what was typed: a `find` for the same text puts what was picked first ("picked in Jolt for this"). Lines of three columns are read as before. From a notice by Jolt's thread.

## 0.3.6

- **`find` takes "a phrase in quotes" as typed:** the name must have it, as whole words, ignoring case, so `"male 2"` finds `Male 2` and not `Female 2`, and a quoted full name finds that name only. Before, quotes only kept the words together as one fuzzy word, whose letters were found inside other names. Also in `recent`'s query. And with `path`, the header says the paths are relative to it, subfolders included. From a report.

## 0.3.5

- **`grep` takes a leading `(?i)` in a regex,** as other engines do and agents write by habit: it ignores case. `(?m)` and `(?s)` are taken too, and change nothing, since each line is searched apart. And a regex that doesn't compile says what it probably used that the engine (ECMAScript) lacks, and what to use instead: an inline flag past the start, lookbehind, named groups, `\A` and `\z`. Before, `(?i)foo|bar` answered `regex_error(error_syntax)` and nothing more. From a report.
- **A start reads only the part of the change journals it needs.** What the watchers saw is saved with where each drive's journal was, every 5 minutes and when the process stops, and the next start reads from there: the time no background process watched. Before, each start read all of the journal and looked up every name made since the index, which took about 3 s on a busy drive with an index of a few hours, and grew with its age; now the first call after a start takes under a second. Without a mark (the first start of this version, or a journal that went past it), the whole journal is read as before.

## 0.3.4

- **What was made while no background process ran is found.** At its start, the background process reads each drive's change journal (NTFS keeps one, readable without special rights) for what was made or renamed since the index was taken and is still there, the way the drive watchers would have seen it. Before, a file saved during an update, before the first agent call after logging in, or while the process was stopped, couldn't be found by name until the index was renewed. It adds about a second to the first call after a start, and `seek --status` says how many names it found. From a report: a file saved in Downloads during an update.
- **Building Seek doesn't stop the installed one:** `build.bat` stops only a background process running from `build\seek.exe` (`seek --stop here`). Before, every build stopped the user's background process too, and with it what the watchers see.

## 0.3.3

- **After an update, open sessions get the new tools without a restart.** The background process sends its version with each answer (a few bytes the agent never sees); when the session's `seek.exe` is older, it tells the client once that the tools changed, and gives it the new version's list, so new parameters and new tools can be used. Claude Code asks for the list again right away. It works from this version on: a session must already be 0.3.3 or later for a later update to reach it this way. Before, a session kept the tools it started with until it was restarted.
- **The installer puts Seek's folder on the user's PATH,** so `seek --status` and `seek --version` work in a console; `-NoPath` leaves it out. The PATH is read and written as the registry keeps it, its `%VARIABLES%` unexpanded, and new consoles have it at once.

## 0.3.2

- **`grep` shows more around a match:** `before` and `after` set each side apart, up to 200 lines, and `block` shows the whole block a match opens, up to the line that closes it, like a function's body after its signature. The block is told by indentation and brackets, so the same rule serves braces on the line (Rust, Go, JavaScript), on the next one (C#, C++), none (Python), and `end` (Ruby, Lua), up to 300 lines. Before, `context` went up to 5 lines on both sides, and reading a function found by its signature took the shell.

## 0.3.1

- **`grep` takes `without`:** the lines that also have that text are left out, like `grep -v` after the search. Literal, or a regex when `regex` is true, with the pattern's case rule. For leaving out declarations, comments or tests when the matches are many.

## 0.3.0

The second half of the review: what it suggested.

- **A session's tool calls run at the same time,** each on a thread and a connection of its own. Before, a session's calls were served one after the other, so a `find` sent during a slow `grep` waited for it ([#13](https://github.com/SynrgStudio/seek/issues/13)).
- **`find` follows a renamed folder:** what is inside is walked (with a budget) and counts as created since the index, and what the index lists under the old name is hidden. Before, after `mv old new` nothing inside `new` could be found until the index was renewed ([#16](https://github.com/SynrgStudio/seek/issues/16)).
- **A drive whose watcher couldn't start** (a BitLocker drive still locked, a drive that appears later) is tried again every five minutes. Before, its changes went unseen until the background process restarted ([#15](https://github.com/SynrgStudio/seek/issues/15)).
- **`grep` searches a file over 16 MB when it is the path given,** reading it in parts along line boundaries, with the line numbers and the context as if it were read whole. The limit stays for the files met on a walk of a folder, which are named as not read ([#8](https://github.com/SynrgStudio/seek/issues/8)).
- **`seek --status`** says how the background process is: each drive's index, its age and names; what was created and deleted since; the drive watchers and the batches they lost; the folders kept in memory for `grep`; and whether Jolt's index is used ([#14](https://github.com/SynrgStudio/seek/issues/14)).

## 0.2.2

A review of the whole code, with what it found.

- **Updating with agent sessions open:** the background process serves the sessions of an older Seek instead of stepping aside for them, so a session that was open at the update gets the new version's answers from its next call. Before, such a session made the new background process exit, then went on with the old version by itself ([#3](https://github.com/SynrgStudio/seek/issues/3)).
- **`find`:**
  - What was created since the index was taken is kept by path: a deleted file leaves it, a newer index drops what it already holds, and over 100,000 entries the oldest go, not the newest. Before, the list stopped at 50,000 and never let one go, so after that many files were created nothing new could be found until the index was renewed ([#4](https://github.com/SynrgStudio/seek/issues/4)). A file created since the index and deleted again leaves no record at all, so build churn no longer crowds out what matters.
  - `.gitignore` finds `.gitignore` ([#5](https://github.com/SynrgStudio/seek/issues/5)).
  - `src/report.pdf` looks for `report.pdf` under a `src` folder, `src/*.inl` works too, and `docs/` alone asks for a name ([#6](https://github.com/SynrgStudio/seek/issues/6)).
  - `{a,b}` in a wildcard means either ([#7](https://github.com/SynrgStudio/seek/issues/7)).
  - When the only names found have the letters scattered along them, the answer says so, the way it does for close names.
- **`grep`:**
  - `{a,b}` in a glob means either, and when a glob leaves every file out, or there is nothing to read, the answer says so ([#7](https://github.com/SynrgStudio/seek/issues/7)).
  - Files over 16 MB and files that can't be read are named, with the reason, instead of passed over in silence ([#9](https://github.com/SynrgStudio/seek/issues/9)).
  - A backslash right after a letter or a digit, as in `src\bin`, isn't taken for a regex sign ([#12](https://github.com/SynrgStudio/seek/issues/12)).
- `recent` no longer holds up the drive watchers while it filters what they saw ([#10](https://github.com/SynrgStudio/seek/issues/10)), and a watcher never waits for a folder in memory that is being brought up to date ([#11](https://github.com/SynrgStudio/seek/issues/11)).

## 0.2.1

- **`grep`:**
  - Matches close together share their context: each line is written once, a matching one with `:` even as another's context, and `--` splits the groups that don't touch, the way ripgrep does. Before, each match wrote its whole block, so the lines between two close matches came out twice or more.
  - A long line shows a window around each of its matches, up to four, with their columns, and counts the ones past those. Before, only the first match's window was shown, with no word of the others.
  - The header says how long the search took, says "read from Seek's memory, not the drive" instead of "kept in memory", and "1 file" instead of "1 files".

## 0.2.0

- **`find`:**
  - `offset` pages through the results, and each answer gives the offset of the next ones ([#1](https://github.com/SynrgStudio/seek/issues/1)). Every call ranks the same best 2,000 names, so the pages don't skip or repeat any.
  - The count is what there is to show. The same path twice, private places, deleted files and names outside a path fragment aren't counted any more, so a `limit` at the count shows them all, and "more" appears only when there is a next one ([#2](https://github.com/SynrgStudio/seek/issues/2)). When there are too many to count one by one, it says "about".
- **`grep`:** a literal pattern that finds nothing but has regex signs, like `a|b`, is tried as a regex, and the answer says so.
- `recent` leaves out what a repository's `.gitignore` leaves out, such as build outputs and generated sites, the same way it leaves out caches. The folders opened in Jolt always count, and `include_system` shows everything.
- **The installer:**
  - It finds Claude Code where its own installer puts it, `%USERPROFILE%\.local\bin`, even when that folder isn't on PATH.
  - It says what happened with each client.
  - It leaves the console's settings as they were.
  - It updates Seek while agent sessions are using it. Before, it couldn't replace `seek.exe` with any session open; now the old one is moved aside, and those sessions get the new one from their next call.

## 0.1.0

The first release, as a repository of its own. Seek began in [Jolt](https://github.com/SynrgStudio/jolt)'s repository and shares its fuzzy matching and its drive index.

- **Tools:**
  - **`find`:** names on every fixed drive in milliseconds, typo-tolerant, ranked by what the user is doing.
  - **`grep`:** text in a folder's files and in PDF and Office documents, following `.gitignore`.
  - **`recent`:** what the user changed and opened lately.
- **One background process for every agent,** reached through a named pipe only its user can open.
- **Folders kept in memory after their first search,** and kept current by the drive watchers.
- **Without Jolt,** Seek indexes the drives itself, in parallel, and walks them again once a day.
- **Private places are never searched,** and every call is written to a log the user can read.
- **MCP over stdio,** protocol versions from 2024-11-05 on, batches included.
- **The installer** downloads the release, checks its SHA-256, and adds Seek to Claude Code and Codex.
