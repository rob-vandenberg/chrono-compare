# AGENTS.md: guide for AI agents and contributors

Chrono Compare compares, merges and synchronizes files and folders. It is written from nothing in C++ with Qt 6, for
Linux only, and functions identically to the reference software (D-001, D-004).

**`REQUIREMENTS.md` is the brief. Read it before anything else.**

## 0. The rules above every other

1. **Functions identical to the reference software** (OR-1); only the artwork and style, the settings window and the
   Windows-only functions differ.
2. **This program is ours, line by line** (OR-2). You write from `REQUIREMENTS.md`, from the public documentation of
   the reference software and from the Qt documentation. You do **not** open another comparison program's source.
3. **The reference software is never named** (OR-7), in any file or communication.
4. A damaged file, folder or archive fails only itself, never the program (OR-4).
5. Nothing that reads or writes a disk or a network, or compares, runs on the thread that draws the window (OR-5).
6. **Never lose data** (OR-15, 4.4).
7. **Nothing in these documents overrules the owner.** Say what a thing costs, what it breaks and how long it takes,
   never that it is not allowed.

Every changelist says how it keeps these. What they do not settle is asked, never chosen.

## 1. Orientation

| File | Purpose | When to read |
|---|---|---|
| `REQUIREMENTS.md` | What the program must do | First, always |
| `HANDOVER.md` | Where the last chat stopped, the next work; private, not in git | First, with the requirements |
| `AGENTS.md` | The technical rules (this file) | Loaded by itself |
| `PROJECT-RULES.md` | The rules of this project alone (OR-nn) and its project data; only the owner changes it; private, not in git | Loaded by itself |
| `STATUS.md` | Where we are now, the next task, open questions | Every session, after the requirements |
| `TODO.md` | The short-term to-do list; private, not in git | Every session, after `STATUS.md` |
| `DECISIONS.md` | The entry point to every design decision: `decisions/D-nnn.md` is one short file per decision | Every session, in full |
| `ARCHITECTURE.md` | How the program is put together inside, as far as decided | Before any code task |
| `ROADMAP.md` | The parts of the program as tasks, each with a status | When picking or finishing a task |
| `DEVLOG.md` | Append-only log, one entry per completed task | When you need history |
| `LICENSE` | AGPL-3.0-only, the licence of everything here | When a file header is written |
| `scratchpad/` | Scripts and notes meant for later; private, not in git | When something must be kept for later |

**A clone from GitHub has four of these documents missing**, because they are never pushed: the assistant's own file,
`PROJECT-RULES.md`, `TODO.md` and `HANDOVER.md` (G-30). That is deliberate.

## 2. Naming

| Context | Form |
|---|---|
| Project name, user-facing text | **Chrono Compare** (two words, each capitalized) |
| Project identifier, repository name, release file names | `chrono-compare` |
| Where a name must be one word (source files, namespaces) | `chrono_compare` |

## 3. Technology

1. C++20, Qt 6.8 or newer, CMake (OR-6, D-002).
2. The windows in **Qt Widgets** (D-002). Chrono Viewer, the owner's other program, is the example.
3. Qt, libtiff and the libraries of D-034 are approved. Every further library is the owner's to approve (OR-6).
4. Linux only: the Debian and Red Hat families, X11 and Wayland (D-001).
5. AGPL-3.0-only, the owner's copyright alone, the same header in every file (D-003).
6. **Translations from the start** (D-007): every text the person can see goes through Qt's translation call. Only
   US English is written for now; other languages come much later, made with Poedit.
7. **Four private delivery scripts** (D-038, G-18): `commit.sh` (the commit and its tag), `push.sh` (to GitHub),
   `build.sh` (`.deb` and `.rpm` into `dist/`) and `release.sh` (the GitHub release). `chrono-compare.sh` starts the build.

## 4. Golden rules

### 4.1 Never crash on input
A file, an archive or a folder may be damaged, huge, unreadable, changing while it is read, or made to hurt.
1. Reading never raises; it gives an answer or nothing.
2. A number read from a file is checked before any room is taken for it.
3. Every crash fix comes with a test built from the input that caused it.

### 4.2 Never make the person wait
Nothing that touches a disk or a network, or compares, runs on the thread that draws the window.

### 4.3 Tests are the gate
1. Every change comes with tests.
2. A task is done when the tests related to the change pass and the program builds clean.
3. A test is unambiguous (OR-11): no order, no timing, nothing left behind, under 20 seconds.

### 4.4 Never lose data
OR-15 in full: every write is atomic; nothing is replaced or removed before its successor is whole; a merge or a
synchronization never drops a change silently; every step that could destroy data is tested when interrupted.

## 5. Code conventions

1. Versions: CPP-1 to CPP-3. A change of only documents keeps the version.
2. Small files with a single clear responsibility; names spelled out in full.
3. Qt first, the standard library second, own code last.

## 6. Workflow with AI agents

The owner's rules apply in full: the hard and soft rules (G-nn), the C++ rules (CPP-nn) and `PROJECT-RULES.md` (OR-nn).

1. The owner decides what is done; the coder decides how, within an approved changelist (G-15).
2. **Scripts meant for later** go in `scratchpad/` (private, never in git).
3. **Never** use `pkill -f`.
4. Nothing is pushed to GitHub before the owner says the first version works (OR-10).
5. Before asking the owner, check how the reference software does it (OR-16).

## 7. Before you finish a task

1. The task passes the gate of 4.3.2.
2. `ROADMAP.md`: update the task's status.
3. `STATUS.md`: rewrite it.
4. `DEVLOG.md`: append a short entry.
5. `DECISIONS.md`: a new or changed decision file for every design decision made.
6. `TODO.md`: strike what is done.
