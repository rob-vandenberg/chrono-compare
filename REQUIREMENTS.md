# Chrono Compare: what the program must do

Version of this document: 2, 25 November 2026. Written by the coder from the owner's decisions of 25 November 2026 and
from the public documentation of the reference software, version 5, read that day; it is kept by the coder (OR-8). It says
**what the program does**, never how it is built inside. It is an overview: when a step of `ROADMAP.md` is reached, the
documentation of its functions is read in full and this document is refined (OR-16).

## 1. What Chrono Compare is

1.1 A Linux program that compares, merges and synchronizes files and folders.

1.2 It functions identically to the current version of the reference software on Windows, in its most complete edition
(OR-1). Where this document is silent, the reference software's way is the requirement.

1.3 Three things differ: the artwork and style, the settings window (chapter 12), and what chapter 13 leaves out.

1.4 Debian and Red Hat families, X11 and Wayland. C++20, Qt 6, Qt Widgets, AGPL-3.0-only.

## 2. Windows, tabs and sessions

2.1 Every comparison is a session. Several windows, each with several tabs; a tab can move to another window.

2.2 The Home view starts a new session of any type, opens saved and auto-saved sessions, searches and manages them,
edits the defaults of new sessions, and takes dropped files and folders.

2.3 Sessions are saved, named, locked, shared and reused. A child session is a file session opened from a folder
session.

2.4 Session settings (the rules) hold for this view only or become the default; for a child session also for these
files, or all files, within the parent session.

2.5 A workspace saves the open windows and tabs; it can load at start and save at exit.

2.6 Session types: Folder Compare, Folder Merge, Folder Sync, Text Compare, Text Merge, Table Compare, Hex Compare,
Media Compare, Picture Compare; and the views Text Edit and Text Patch.

2.7 Menus, toolbars and keyboard shortcuts as in the reference software; commands can be hidden or shown and their
shortcuts changed. The shortcuts are changed in Settings > Keyboard shortcuts, as in the owner's other programs: several keys per
command, each with a x, and a + to add one (D-037).

2.8 Display filters in three toolbar layouts (dropdown, favorites, toggles) and a custom one.

## 3. Folders

3.1 Folder Compare shows two folder trees side by side, colored by the result, with the reference software's filters,
columns, alignment, alignment overrides and file operations (open, copy, move, delete, rename, exchange, attributes,
touch, new folder, merge, copy to folder, move to folder, exclude, compare contents, quick compare).

3.2 Quick tests: size, timestamp (tolerance, daylight saving, timezone), file name case, attributes as far as Linux has
them. Content tests: CRC, binary, rules-based.

3.3 Results: the same (binary or by rules), unimportant differences, important differences; orphans and newer/older.

3.4 Name filters, other filters, file masks, background scanning, archives as files or as folders.

3.5 Folder Merge: two versions, an optional common ancestor, an output folder.

3.6 Folder Sync: synchronizes by copying or deleting, with a preview of what it will do.

3.7 Snapshots save a folder's listing (optionally with CRCs) to be compared later. Find file name.

## 4. Text

4.1 Text Compare: two editable panes side by side or over-under, colors for important and unimportant differences,
word wrap, syntax highlighting, line details, thumbnail of the files, copying of lines and sections, search and
replace, next/previous difference, manual alignment, isolate, text replacements, clipboard and remote sources.

4.2 Alignment: unaligned, standard, Myers, patience; skew tolerance; never align differences; similarity.

4.3 Text Merge: left, right, optional center, editable output, automatic merge, take commands, conflicts, detached
output pane.

4.4 Text Edit: one pane, with find in files. Text Patch: shows a patch file as a comparison.

## 5. Tables, bytes, media and pictures

5.1 Table Compare: cell by cell; key columns, sorting, column handling, number and text tolerance, several sheets of a
spreadsheet (xlsx, xlsm, ods and xls, read-only), several HTML tables (read-only) (D-033, D-034).

5.2 Hex Compare: byte by byte, editable. 5.3 Media Compare: the tags of FLAC, MP3 and MP4/AAC files, with their pictures and the
figures of the sound; read-only; the sound can be played (D-031).

5.4 Picture Compare: shows the differences of two pictures, with tolerance, offset, zoom, rotation and flip. Formats:
GIF, ICO, JPEG, PNG, TIFF and BMP, and WebP. Modes: tolerance, range and blend; offset by dragging and nudging; metadata compared (D-032).

## 6. File formats

6.1 File formats decide by file mask the view, the conversion, the grammar (syntax), tab stops and line weights. The
person edits, adds and orders them. 6.2 Types: text, table, hex, picture, media and external conversion.

## 7. Archives

7.1 Opened as folders: 7z, bzip2, tar and its packed forms, deb, rpm, iso/img, gzip, cab, chm, rar, wim, xz, zip and its
relatives, and our own snapshots. Formats that can be written accept all file operations.

7.2 Reading goes as far as `decisions/D-035.md` says; zip, 7z, the tar family and single packed files are written. Encrypted ones ask
for a password. Every change makes the archive anew, checked, and puts it in place in one step.

## 8. Remote services

8.1 FTP, FTPS, SFTP, Subversion, WebDAV, Amazon S3, Dropbox and OneDrive, with the profiles dialog.

8.2 Passwords only in the desktop's password store or in memory. Certificates and host keys are checked. An interrupted transfer never
leaves a half file under the real name (D-036).

## 9. Reports

9.1 Every session type that has one in the reference software: to the printer, HTML or plain text, file or clipboard.

## 10. Automation

10.1 Scripts with the reference software's script commands. 10.2 Its command line: sessions, workspaces, pairs of
files or folders, three or four files for a merge, scripts, patches, standard input, switches and exit codes.

10.5 **The right-click menu of the file manager** (D-028), Dolphin first: "Select folder to compare" on one folder,
"Select file to compare" on one file; after that, on the same kind only, also "Compare to "<name>"", which opens
the first one left and this one right and forgets the selection at once. One selection is remembered, a file or a
folder; a restart or logout forgets it. It also works on network places: `net` and `map` (Chrono
Share), `smb`, `sftp`, `fish`, `ftp`, `nfs`, `webdav` and `webdavs`, mixed with local ones as the person likes; a place
that takes over a second to reach shows a small window with Cancel. With exactly two files selected it shows "Compare these files", with exactly two folders "Compare these folders"
(the first one left; the one remembered stays); otherwise, with several selected, nothing of ours (D-040).

10.3 Version control programs can call it and wait for it. 10.4 External programs as "Open With" items.

## 11. Keeping things

11.1 Backups before overwriting; confirmations; export and import of settings; restore of factory defaults; admin
policies, as a system-wide file. 11.2 Never lose data (OR-15).

## 12. The settings window (our own, D-006)

12.1 One single window: a sidebar of sections on the left, the content of the section on the right, as in Chrono
Viewer and Chrono Vault. It replaces the reference software's options window and holds its options.

12.2 The General section always exists and holds the language, the theme (dark, light, system) and the UI scaling
slider, copied from one of the owner's other programs.

## 13. Left out

13.1 Registry Compare, with everything about registries.

13.2 Version Compare (the version information of Windows executables).

13.3 Clipboard Compare: the reference software documents it as Windows only. Opening the clipboard in a Text Compare
stays.

13.4 Explorer integration and the Explorer context menu command; the right-click menu of 10.5 takes their place.

13.5 Source control integration through the Windows SCC interface (check in, check out, undo check out).

13.6 The display of web pages in the text views, documented as Windows only.

13.7 Windows file attributes and other options that the documentation marks as Windows only; found per step.

13.8 Licence keys, the trial and the edition split: every function is for everyone.

## 14. Open

14.1 Functions come from the documentation of version 5; menus, windows and settings of version 4.4.6 were observed in
pictures on 25 November 2026. Where they differ, version 5 holds. What was chosen, not built or not verified per step
(taken in autonomous mode) is listed in `decisions/D-011` to `D-027`.

14.2 Further libraries (archives, SFTP, spreadsheets, media tags) are asked when their step is reached (OR-6).

## 15. Languages and look

15.1 Every text goes through the translation call; only US English for now (D-007). 15.2 Noto Sans and Noto Sans Mono
are carried inside (D-009). 15.3 The window title shows the version.
