# Roadmap

The steps of Chrono Compare in the order of development. Estimates are the coder's judgement, in person-weeks without
AI. Steps 1 to 18 are built in one autonomous session (the owner, 25 November 2026).

| # | Step | What it delivers | Estimate | Status |
|---|---|---|---|---|
| 1 | Project prepared | Documents, scripts, packaging, an empty window | 1 | done, 0.0.1 |
| | **The frame** | | | |
| 2 | Commands | One list of commands behind the menus, toolbars and shortcuts | 3 | done, 0.0.5 |
| 3 | Windows and tabs | Several windows, tabs that move between them, the Home view | 3 | done, 0.0.5 |
| 4 | Settings window | Sidebar and sections; General with language, theme, UI scaling | 2 | done, 0.0.9 |
| 5 | Sessions | Saved and locked sessions, defaults, scope of settings, workspaces | 3 | done, 0.0.9 |
| | **Text** | | | |
| 6 | Files | Reading, encodings, line endings, safe saving, backups | 3 | done, 0.0.2 |
| 7 | Comparison engine | The four alignments, line details, important and unimportant | 5 | done, 0.0.4 |
| 8 | Text pane | Our own editor pane: large files, colors, word wrap, undo | 6 | done, 0.0.8 |
| 9 | File formats | Formats by file mask, grammars, conversion, syntax colors | 4 | done, 0.0.6 |
| 10 | Text Compare | The complete session: editing, copying, search, replacements, settings | 5 | done, 0.0.12 |
| | **Folders** | | | |
| 11 | Folder engine | Scanning, filters, alignment, quick tests, content tests | 4 | done, 0.0.3 |
| 12 | Folder Compare | The complete display: columns, colors, display filters, settings | 5 | done, 0.0.13 |
| 13 | File operations | Copy, move, delete, rename, exchange, attributes, touch | 4 | done, 0.0.13 |
| 14 | Folder Sync | Preview and synchronization | 3 | done, 0.0.13 |
| | **Merging and editing** | | | |
| 15 | Text Merge | Two or three sources, automatic merge, conflicts, output | 5 | done, 0.0.17 |
| 16 | Folder Merge | Two or three folder trees into an output folder | 4 | done, 0.0.15 |
| 17 | Text Edit and Text Patch | Single-pane editor, find in files, patch files | 3 | done, 0.0.16 |
| | **Other file types** | | | |
| 18 | Hex Compare | Byte by byte, editable | 3 | done, 0.0.11 |
| 19 | Table Compare | Cells, keys, sorting, tolerances, sheets, HTML tables | 6 | done, 0.2.29 |
| 20 | Picture Compare | Differences, tolerance, offset, zoom, rotation | 4 | done, 0.2.26 |
| 21 | Media Compare | Tags of FLAC, MP3 and MP4/AAC files | 2 | done, 0.2.25 |
| | **Places** | | | |
| 22 | Archives and snapshots | Archives opened as folders, snapshots | 5 | done, 0.2.31 |
| 23 | Remote services | FTP, FTPS, SFTP, WebDAV, Subversion, S3, Dropbox, OneDrive | 8 | done, 0.2.32; Dropbox and OneDrive wait for a registration |
| | **Output and automation** | | | |
| 24 | Reports | Printer, HTML and plain text, for every session type | 4 | open |
| 25 | Command line | Switches, exit codes, use by version control programs, Open With | 2 | open |
| 26 | Scripts | The script commands | 3 | open |
| | **Finishing** | | | |
| 27 | Remaining settings | All options, export and import, factory defaults, admin policies | 4 | open |
| 28 | Help | Help, About, update check | 3 | partly done: support page, Keyboard shortcuts..., About, updates (0.4.40, D-039); help pages open |
| 29 | Whole comparison | Every window and command held against the reference; first release | 4 | open |
| 30 | Other languages | Translations with Poedit | 2 | open |
| | **File managers** | | | |
| 31 | Right-click menu in Dolphin | Select first, then Compare to; local and network places | 2 | done, 0.1.20 |
| 32 | Right-click menu elsewhere | Nautilus, Nemo, Thunar, Caja, PCManFM-Qt | 3 | open |

**Why this order**

1. The frame comes first, because every session lives in it.
2. Text comes before folders, because the rules-based test of folders uses the text engine and the file formats.
3. Remote services come late, because they plug into finished folder and file sessions.
4. Steps 19, 21, 22 and 23 may need further libraries: asked when reached (OR-6).
5. Commands that need a later step are shown disabled until then.
