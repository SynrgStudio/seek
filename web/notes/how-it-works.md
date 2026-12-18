---
title: How it works: one process for every agent
status: stable
updated: 2026-12-15
---

```
Claude Code ─┐
Codex ───────┼─ MCP over stdio ─→ seek.exe (one per session) ─┐
Cursor, any ─┘                                                ├─ named pipe, this user only ─→ seek.exe --daemon (one for everyone)
Any program (find.rows, grep.rows…) ──────────────────────────┘                                   ├─ the index of every drive (copied from Jolt, or its own)
                                                                                                  ├─ drive watchers
                                                                                                  ├─ folders kept in memory for grep
                                                                                                  ├─ what changed, kept between runs
                                                                                                  └─ the log of every call (%LOCALAPPDATA%\Seek)
```

**The path of a call:**

- The agent starts `seek.exe` as a stdio MCP server, as with any other.
- That process doesn't search. It passes each tool call through a named pipe to `seek.exe --daemon`, starting it the first time.
- The daemon outlives the session and serves every agent and program on the PC. Everything expensive to build is built there, once.

**The details:**

- **The pipe** carries a security descriptor that admits only the user and SYSTEM, and rejects remote clients.
- **The connection stays open** for the whole session. The trip from client to answer and back takes 0.1 ms [overhead_ms].
- **Calls run at once.** Each call of a session goes on a connection of its own, so the calls an agent sends at once run at once.
- **Priority.** A search an agent waits on runs at normal priority, as the user's own programs do; the bulk work (indexing, reading folders into memory, saving what it saw) runs below normal, so it yields to the user's work. Until 0.8.13 the whole daemon ran below normal, and while builds took every core a search of a few files waited 10 to 40 s for its turn.
- **Updates.**
  - A daemon from an older build makes way for a newer one: the first call from a newer `seek.exe` makes it save and exit.
  - Sessions opened before an update keep working, and get the new version's tools from their next call.
  - Seek's installer stops the running daemon before it installs, whatever folder that one runs from.
- **If the daemon can't be reached,** the call runs inside the session's own `seek.exe`.
- **Saving.** What it saw change is saved every 5 minutes [activity_save_min]. After a restart, it reads the drives' change journals to catch what changed while no daemon watched.
- **Lost changes.** When too many changes come at once, Windows drops a batch of what a drive watcher sees. That batch is read again from the drive's change journal, on a thread of its own: what was made or renamed in it is known again, and the folders where something was deleted or renamed away are checked against what they hold now. `seek --status` counts the lost batches on each drive.
- **How much it keeps.** Up to 100,000 [since_max] names made since the index, and as many deleted. Past that, what builds and engines make goes first (in dependency and cache folders, `target`, `.godot`, `obj`, `build`), then the oldest. Seek remembers how many it let go on each drive, and its next start reads those drives' change journals whole, from their index on, for the ones still there. Meanwhile a `find` below a small folder walks it, one below a big folder that finds nothing walks it too, and one on every drive says names were let go. The folders of the names let go are remembered too, except the ones builds fill: a whole file name (`data.jsonl`) that nothing on the drives is called is looked for on the disk in those folders, and in the ones where something changed lately. If it isn't there either, the answer says that a recent file may be missing. And a drive with names let go is walked again, below normal priority, for an index of its own that has them: within the hour on an SSD, once a day on a hard disk, which takes many minutes.
