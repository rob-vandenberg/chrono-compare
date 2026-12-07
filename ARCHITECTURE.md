# Architecture

How Chrono Compare is put together inside. **Only what is decided is written here as fact.**

## 1. The source layout (D-010)

| Folder | What belongs in it |
|---|---|
| `src/core/` | The core: plain C++ with Qt Core only, no window code, tested without a screen |
| `src/ui/` | The windows in Qt Widgets; they only call the core |
| `src/app/` | `main.cpp`, which starts the program |
| `src/tools/` | Tools of the build, never shipped |
| `style/` | Kept for the program's own style; empty so far |
| `tests/unit/` | Tests of one class each, Qt Test under CTest |
| `tests/integration/` | Tests of pieces together, run without a screen |
| `cmake/` | Build settings: warnings as errors, the sanitizer build, translations |
| `packaging/` | The builder image, the package recipe, the start menu entry, licence texts |

The version lives only in the `project(...)` line of `CMakeLists.txt` (CPP-2); the core reports it.

Sources are picked up by themselves (`chrono_compare_sources` in `cmake/ChronoCompareBuild.cmake`); every
`tests/*/test_*.cpp` is one test. Every image the program uses has its own line in
`.gitignore`; the icons stand in `art/icons-light` and `art/icons-dark`, under the same names (D-029).

## 2. The parts

| Core (`src/core/`) | Windows (`src/ui/`) | What |
|---|---|---|
| `frame` | `frame`, `home` | Command tables, session views that register themselves, windows, tabs, Home |
| `sessions` | `sessions`, `settings` | Saved sessions, workspaces, one running program; settings window; exact UI scaling (D-030); the right-click menu of the file manager (D-028), also on network places, through Qt D-Bus |
| `files` | | Reading, encodings, atomic saving, backups, copy, trash |
| `compare` | | Alignment, importance, merge, bytes |
| `textdocument` | `text` | The document and the pane all text views share |
| `formats` | `formats` | File formats, grammars, conversion |
| `textcompare` | `textcompare` | Text Compare; the rules comparison for folders |
| `textmerge` | `textmerge` | Text Merge |
| `patch`, `textsearch` | `textedit`, `textpatch` | Text Edit, Find in Files, Text Patch |
| `folders` | `folders` | Scanning, pairing, tests, filters; Folder Compare |
| `operations` | `operations` | File operations as jobs, their dialogs |
| `foldersync`, `foldermerge` | `foldersync`, `foldermerge` | Folder Sync, Folder Merge (on the Folder Compare tree) |
| `hex` | `hex` | Hex Compare |
| `tablecompare` | `tablecompare` | Tables of text and web pages, compared cell by cell (D-033) |
| `places`, `snapshots` | `places` | Archives and snapshots as folder trees (D-035) |
| `remote` | `remote` | FTP, SFTP, WebDAV, S3, Subversion and clouds as places; passwords in the desktop's store (D-036) |
| `mediaplay` | `mediacompare` | Decoding in a child process and playing of sound (D-031) |
| `mediacompare` | `mediacompare` | Tags and pictures of FLAC, MP3 and MP4 files, compared (D-031) |
| `picturecompare` | `picturecompare` | Two pictures and their differences (D-032) |

Disk, comparing and scanning run on worker threads; a result is handed to the window's thread. A session type adds its
view, its commands, its settings tabs and its settings sections from its own files, without editing the frame. Paths of
a merge stand as left, right, center, output.

## 3. Not yet decided

The parts of `ROADMAP.md` from step 19.
