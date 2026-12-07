# Development log

Append-only, one entry per completed task, newest last.

## 25 November 2026: version 0.0.1, the project prepared (`ROADMAP.md` step 1)

Folders, git repository (branch `main`, nothing committed), documents, D-001 to D-010, scripts and packaging, adapted
from Chrono Vault; no OpenSSL, no Qt Quick and nothing for Windows. An empty Qt Widgets window, a placeholder icon, one
unit and one integration test. The requirements come from the public documentation of the reference software, read that
day. `build-debug-release.sh` first ran with a wrong version (0.6.88, left in the `project(...)` line); that was set to
0.0.1 and those two packages were removed.
Review: round 1 found two faults in `gitpush.sh`, taken over from its original: a failed update could not be finished,
and changed code could replace a released version. Both fixed and tried against a local remote; round 2 found nothing.

## 25 November 2026: version 0.0.2, Files (`ROADMAP.md` step 6, autonomous mode)

`src/core/files/`: text files read with detection of the encoding, line endings kept per line; saving atomic, flushed,
refused when the file changed on disk or a character does not fit; block reading for bytes; backups; atomic copy;
trash and permanent removal. Review: one round, nothing real.

## 25 November 2026: version 0.0.3, Folder engine (`ROADMAP.md` step 11, autonomous mode)

`src/core/folders/`: scanning, pairing by name, quick and content tests, results per folder, filters, display filters,
structure options, sorting, statistics and the session settings. Review round 1 found two faults, fixed: a CRC
calculation cleared the merge answer, and a file could wait twice. Round 2: nothing real. The build: Qt's code generator
now runs again when a source is added.

## 25 November 2026: version 0.0.4, Comparison engine (`ROADMAP.md` step 7, autonomous mode)

`src/core/compare/`: alignment (unaligned, standard, Myers, patience), classification with importance and replacements,
sections, statistics, recompare after an edit, two- and three-way merge, byte comparison. 50,000 lines a side: 50 to 530
ms in a release build, 1.3 s in the worst file tried.

## 25 November 2026: version 0.0.5, Commands (`ROADMAP.md` step 2, autonomous mode)

`src/core/frame/`, `src/ui/frame/`, `src/ui/home/`: command tables behind menus, toolbar and shortcuts; session views that
register themselves; windows, tabs and the Home view; our own icons. Review: one round, nothing real.

## 25 November 2026: version 0.0.5, Windows and tabs (`ROADMAP.md` step 3, autonomous mode)

`src/core/frame/`, `src/ui/frame/`, `src/ui/home/`: command tables behind menus, toolbar and shortcuts; session views that
register themselves; windows, tabs and the Home view; our own icons. Review: one round, nothing real.

## 25 November 2026: version 0.0.6, File formats (`ROADMAP.md` step 9, autonomous mode)

`src/core/formats/`, `src/ui/formats/`: six kinds of formats, masks, order, store, 30 built-in formats with our own
grammars, incremental grammar classification, line weights, external conversion, the File Formats dialog. Not opened
from a menu yet. Review: one round, nothing real. The test of a failed backup was corrected (broken in 0.0.2 by the
backup names).

## 25 November 2026: version 0.0.7, File operations (`ROADMAP.md` step 13, autonomous mode)

`src/core/operations/`, `src/ui/operations/`: jobs for copy, move, delete, rename, exchange, permissions, touch, new folder
and synchronize, with questions, progress, cancel, backups and a log; the dialogs. Not wired into Folder Compare yet.
Review round 1 found one fault, fixed: "*.*" gave a name without extension a trailing period. Round 2: nothing real.

## 25 November 2026: version 0.0.8, Text pane (`ROADMAP.md` step 8, autonomous mode)

`src/core/textdocument/`, `src/ui/text/`: the document with unlimited undo, search and replace, row models with gaps and
hidden lines; the pane for hundreds of thousands of lines, find and replace panel, line details, thumbnail. Review: one
round, nothing real. Every icon of the program is named in `.gitignore`: 12 of step 9 were missing from the commits.

## 25 November 2026: version 0.0.9, Settings window (`ROADMAP.md` step 4, autonomous mode)

`src/ui/settings/`: our own window with a sidebar: General (language, theme, UI scaling), Startup, Tabs, Backups, File
Operations, Toolbars/Shortcuts/Menus and Tweaks; light and dark palettes of our own. Review: one round, nothing real.

## 25 November 2026: version 0.0.9, Sessions (`ROADMAP.md` step 5, autonomous mode)

`src/core/sessions/`, `src/ui/sessions/`: sessions.json and workspaces.json, each change made under a lock to the file as
it then is; Save, Save As, Session Settings with scopes, Locked, Clear; workspaces; one running program. Review: one
round, nothing real.

## 25 November 2026: version 0.0.10, Folder Compare (`ROADMAP.md` step 12, autonomous mode)

`src/ui/folders/`: the two-pane tree with one row model, colors and markers, path bars, filters, structure, log, status bar,
find, exclude, align with, compare contents, info, the six settings tabs. Review round 1 found one fault: too much work on
the window's thread with very many rows and a selection; fixed in the next version.

## 25 November 2026: version 0.0.11, Hex Compare (`ROADMAP.md` step 18, autonomous mode)

`src/core/hex/`, `src/ui/hex/`: sparse edit buffer, files read in blocks, comparison off the window's thread, find,
replace, go to, values, thumbnail, saving. Review round 1 found that a save asked for during a running save was dropped,
so edits could be lost on closing: the session now remembers it. Round 2: small points only.

## 25 November 2026: version 0.0.12, Text Compare (`ROADMAP.md` step 10, autonomous mode)

`src/core/textcompare/`, `src/ui/textcompare/`: the complete session, its settings tabs, the rules comparison for folders,
the settings sections Text Editing, Next Difference and Colors, Fonts: File Views, and Tools > File Formats. Review round
1 found: a cancelled encoding or format change stayed stored; the "None" encoding could show blank; a folder merge could
read the right file with the left file's grammar. Fixed in a later version.

## 25 November 2026: version 0.0.13, Folder Sync (`ROADMAP.md` step 14, autonomous mode)

`src/core/foldersync/`, `src/ui/foldersync/`: the synchronization session with its rules, preview, choices per item and
settings tabs. In the same version: the file operations wired into Folder Compare (step 13), 50,000 lines with a
selection without a stall above 100 ms (step 12; measured 33 to 94 ms), the Session Settings dialog, folder colors and
fonts. Review round 1 found three faults in the synchronization, fixed in a later version: prompts were skipped, the plan
could change after it was confirmed, and stopped reading could count as complete.

## 25 November 2026: version 0.0.14, Hex Compare joined to the sessions and settings (autonomous mode)

Session Settings, backups and next-difference options shared with the other views; the small review points of 0.0.11.
Review found the wrong settings keys for the next difference: now read by the shared loader.

## 25 November 2026: version 0.0.15, Folder Merge (`ROADMAP.md` step 16, autonomous mode)

`src/core/foldermerge/`, `src/ui/foldermerge/`: three trees into an output folder, automatic merge, confirmations. In the
same version: the synchronization faults of 0.0.13 fixed (prompts are asked, exactly the confirmed plan is done, reading
must be whole, unreadable folders are left alone), the rules comparison and the files-with-differences commands wired.
Review: one round, nothing real.

## 25 November 2026: version 0.0.16, Text Edit and Text Patch (`ROADMAP.md` step 17, autonomous mode)

`src/ui/textedit/`, `src/ui/textpatch/`, `src/core/patch/`, `src/core/textsearch/`: the single-pane editor, find in files,
patches in the unified, context and normal formats shown as a comparison. In the same version: the Text Compare faults of
0.0.12. Review round 1 found one: a wrong folder in Find in Files looked like "no matches"; fixed. Round 2: nothing real.

## 25 November 2026: version 0.0.17, Text Merge (`ROADMAP.md` step 15, autonomous mode)

`src/core/textmerge/`, `src/ui/textmerge/`: two or three versions into an editable output, takes, conflicts, filters,
navigation, a detachable output window, settings tabs; opened from Folder Merge. Review round 1 found two faults, fixed:
saving over one of the versions looked like a change by another program, and one command did not check whether the output
can be edited. Round 2: nothing real.

## 25 November 2026: version 0.0.18, the release build (autonomous mode)

The release container's g++ 12 warns of a size that cannot be negative; warnings are errors only in the development build
now, and the release build prints them (one, that one). 6 jobs in the container, for the memory. The packages were built
and tried in the four systems. Texts gathered for translation.

## 25 November 2026: version 0.0.19, the right-click menu in Dolphin (`ROADMAP.md` step 31, autonomous mode)

`src/core/sessions/first_selection`, `src/ui/sessions/file_manager_menu`, two menu files in the package. Select first,
then Compare to, by the owner's words. Tried with the KDE file library: the menu shows a selection at once (15 ms to write).
Review: one round, nothing real.

## 25 November 2026: version 0.1.20, the right-click menu on network places (`ROADMAP.md` step 31, autonomous mode)

`place_address`, `kio_fuse`, `reaching_window`: `net` and `map` by their real path, the others through `kio-fuse`. The version
was raised to 0.1.20 at the owner's word.
Review: one round, nothing real.

## 25 November 2026: version 0.1.21, two sets of icons

`art/icons-light` and `art/icons-dark` (D-029): 205 icons each. The icons of the dark theme were drawn for the light one and
vanished; they follow the theme now. Picture labels follow a change of theme too.
Review: one round, nothing real.

## 25 November 2026: version 0.1.22, toolbar buttons at least square

`src/ui/settings/scaled_style.cpp`: the least width of a toolbar's button is its height, without the arrow (D-011).
Review: one round, nothing real.

## 25 November 2026: version 0.1.23, exact UI scaling

`exact_font`, `scaled_sizes`, `program_scale`, `scaled_style` and every view with a size of its own (D-030). Found by the
pictures and fixed: tab and field icons scaled twice, tab texts cut short, headings that did not follow. No reviewers, at the
owner's word: he tests it himself.

## 25 November 2026: version 0.1.24, the toolbar's arrow and the Hex pane

An icon of our own for the toolbar that does not fit (D-029), exact columns in the Hex pane (D-030).
Review: one round, nothing real.

## 25 November 2026: version 0.2.25, Media Compare (`ROADMAP.md` step 21, autonomous mode)

`src/core/mediacompare/`, `src/ui/mediacompare/`: our own readers of FLAC, MP3 and MP4 tags, two linked trees, covers, filters.
Built before steps 19 and 20, by a worker. Review: one round, nothing real. The owner set the version to 0.2.zz.

## 25 November 2026: version 0.2.26, Picture Compare (`ROADMAP.md` step 20, autonomous mode)

`src/core/picturecompare/`, `src/ui/picturecompare/`: three panes, tolerance, range and blend, offset, turning, metadata, pixels under
the pointer. Review round 1 raised a doubt that was right: the last strip of a picture could not be scrolled to; fixed with
a test. Round 2: nothing real.

## 25 November 2026: version 0.2.27, Table Compare (`ROADMAP.md` step 19 without spreadsheets, autonomous mode)

`src/core/tablecompare/`, `src/ui/tablecompare/`. Review, four rounds: a row put beside another twice stood twice, a message named
the wrong reason, Enter in the path box of a clipboard pane threw the clipboard away; fixed with tests. Round 4: nothing real.

## 25 November 2026: version 0.2.28, libtiff in the package

For Qt's TIFF reader; approved by the owner. The package of 0.2.27 could not be built without it.

## 25 November 2026: version 0.2.29, libraries and spreadsheets (`ROADMAP.md` step 19 complete, autonomous mode)

`packaging/libraries/build_libraries.sh`, `cmake/ChronoCompareLibraries.cmake`, `spreadsheet_*`, `xls_*`. A build in this folder needs
`build-libraries/` first, made by the script. Review: one round, nothing real.

## 25 November 2026: version 0.2.30, playing sound in Media Compare (autonomous mode)

`src/core/mediaplay/`, `media_play_bar`. Review round 1: a slider dragged to the end started the sound again; fixed with a test. Round 2:
nothing real.

## 25 November 2026: version 0.2.31, archives and snapshots (`ROADMAP.md` step 22, autonomous mode)

`src/core/places/`, `src/core/snapshots/`, `src/ui/places/`. Review, three rounds: an exchange between an archive and the disk could lose the
archive's content on a full disk; deleting in an archive for good was not asked; a failing Open With said nothing; an error
without a reason. All fixed, with tests. Round 3: nothing real.

## 25 November 2026: version 0.2.32, remote services (`ROADMAP.md` step 23, autonomous mode)

`src/core/remote/`, `src/ui/remote/`. Review, six rounds; faults found and fixed, most with tests: a renamed profile lost its password, two
names that differ in capitals could overwrite each other on FTP, long Subversion uploads were cut off, half a pair of keys stayed, a message
that would have made a person give away a private key, typed proxy passwords lost, a passphrase asked once, svn+ssh without the
key file and without a reason, port ranges the wrong way round. A test left a folder in the person's cache; the tests have folders of
their own now (`tests/own_folders.h`). Round 6: nothing real.

## 25 November 2026: version 0.2.33, the details of Media Compare follow the theme

Found by looking at the pictures: they kept the old theme after a switch. `REQUIREMENTS.md` refined for steps 19 to 23.

## 28 November 2026: version 0.2.34, the color of menus and scaling up to 200%

At the owner's word: in the dark theme every menu, of the menu bar and right-click menus alike, has the background #393D40, as in Chrono
Vault (`settings/theme.cpp`, drawn by `settings/scaled_style.cpp`); the light theme keeps its menus. UI scaling goes from 50% to 200%
(`settings/program_scale.h`); a scale saved above 200% opens at 200%. Two tests in `tests/integration/test_ui_scaling.cpp`. No reviewers:
both swap one value for another (G-9.2).

## 28 November 2026: version 0.2.35, menus #35383B

At the owner's word, the dark theme's menus are #35383B (`settings/theme.cpp`).

## 28 November 2026: version 0.2.36, Table Compare in the background, Enter in a clipboard pane, FTP warning, menu texts

1. Table Compare: Find, Replace All and Sort work out their result in the background and apply it as one edit; meanwhile that table cannot
   be edited and the three are disabled; closing the tab drops the result (`src/ui/tablecompare/`, `tests/integration/test_table_background.cpp`).
2. Text Compare: Enter in the path box of a clipboard pane keeps the clipboard (`textcompare/text_side_panel.cpp`).
3. Deleting a folder over FTP or FTPS warns that some servers show links as folders (`operations/delete_dialog.cpp`, `remote/remote_profile`).
4. The right-click menu says "Select folder to compare" and "Select file to compare".
No reviewers, at the owner's word. Two workers were stopped by the owner's order after more than 10 minutes without a report; their work was
taken over and its tests pass.

## 29 November 2026: version 0.2.37, the narrowest sessions

At the owner's word, the sessions on the Home screen are never narrower than 212 pixels at 100%; the width follows the UI scale
(`home/home_view.cpp`, test in `tests/integration/test_main_window.cpp`).

## 6 December 2026: version 0.3.38, Settings > Keyboard shortcuts

At the owner's word, the version goes to 0.3. A page of its own for the keys, as in Chrono IP Scanner (D-037): a dropdown of the views,
each command under its menu (the commands in no menu under "Toolbar"), every key on its own line with a x, a + to catch a new one, several
keys per command, a question before a key is taken from another command. "Toolbars, Shortcuts, Menus" lost its shortcut parts; each page
keeps only its own part (`settings/section_shortcuts`, `settings/staged_commands`, `settings/section_commands`; tests in
`tests/integration/test_settings_and_sessions.cpp`).

## 7 December 2026: version 0.3.38, the new workflow (D-038)

Delivery now runs through `commit.sh`, `push.sh`, `build.sh` and `release.sh`, which replace `gitpush.sh`,
`build-release.sh` and `build-debug-release.sh` (D-008). `AGENTS.md`, `DECISIONS.md` and the comments of the packaging
files name the new scripts. Documents only: the version stays 0.3.38.

## 7 December 2026: version 0.4.39, long command names on Settings > Keyboard shortcuts

At the owner's word, the version goes to 0.4. In the owner's trial of 0.3.38, a long command name made the list wider
than the room it had, so the x and + went under the scrollbar or out of sight (Text Compare, Hex Compare and four more
views). A name that does not fit now ends in "…" (`settings/elided_label`), so the keys, x and + always stay in sight;
a wider window shows the whole name. Test: `every_x_and_plus_stays_inside_the_visible_list_in_every_view`.

## 7 December 2026: version 0.4.40, the Help menu, the About box and updates (D-039)

The Help menu holds what is built, always enabled: Open the support page, Keyboard shortcuts... and About... (F1); the
items not built yet are gone until they are. The About box and the whole update function (Settings > General "Check
for updates", the automatic check, the offer window, the checked download, the install through the system's software
installer, the restart) are copied from Chrono IP Scanner at the owner's order, without its Windows parts; nothing of
it waits on the window's thread (`help/`, `update/`, `core/update/`). Qt Network and its TLS plugin are added. The
builder image is made from `packaging/builder` again, where `build_libraries.sh` now lives. README.md is written for
the public; the repository is https://github.com/rob-vandenberg/chrono-compare. Tests: `test_help_menu`,
`test_about`, `test_update`, `test_release_check`.

## 7 December 2026: version 0.4.41, a neutral server name in two tests

The push scan found the name of a private server in `test_place_address` and `test_file_manager_menu`; they use
a neutral name now.

## 7 December 2026: version 0.4.42, EXAMPLEHOST in two tests

The name of 0.4.41 still matched the private word list; the two tests use "EXAMPLEHOST".

## 7 December 2026: version 0.4.43, Compare these files and Compare these folders (D-040)

Two items more in Dolphin's right-click menu, for exactly two files or exactly two folders
(`packaging/chrono-compare-these-*.desktop`); the options `--compare-these-files` and `--compare-these-folders` open
the pair, the first one left, and leave the remembered selection alone (`sessions/file_manager_menu`). Tests in
`tests/integration/test_file_manager_menu.cpp`.

## 7 December 2026: version 0.4.44, the About box's heading

The name stands at the top of the icon, the link at its bottom and the copyright exactly between them, as in Chrono
Vault, at every scale (`help/about_box.cpp`). Test: `the_three_lines_are_as_high_as_the_icon`.

## 7 December 2026: version 0.4.45, the gap under the About box's icon

13 pixels between the icon and the licence text at 100%, measured in Chrono Vault's About box (`help/about_box.cpp`).

## 7 December 2026: version 0.4.46, the About box measured in Chrono IP Scanner

15 pixels between the icon and the text, 17 between the icon and the licence text at 100%, and the icon in the middle
of the three lines, measured in the owner's screenshot of Chrono IP Scanner's About box (`help/about_box.cpp`).

## 7 December 2026: README with pictures, as in Chrono IP Scanner (0.4.46, documents only)

`README.md` laid out as Chrono IP Scanner's: seven pictures in `images/readme/` (Folder Compare dark and light, Text
Compare dark, Picture Compare light, Settings > General light, the update offer light, the About box dark), made by a
private program in `scratchpad/readme-pictures/` from made-up files in a temporary folder. New Settings section; the
lines "not released yet" and "when the first version is released" removed; Compare these files and Compare these
folders added. No code changed, no tests, no reviewers.

## 7 December 2026: version 0.4.47, the About box as in the application requirements

The About box follows section 6 of the application requirements (D-039 item 5): 18-pixel margins and gaps, an
80-pixel icon, the name bold at 1.4 times the font and following the UI scale, a 629 x 302 licence field with a
separate 18-pixel scroll bar, 36-pixel buttons with Close as default, 689 x 496 first and smallest size, the focus and
keys on the licence, the mandatory colours of both themes. The licence is only the AGPL text, read beside the drawing
thread from `/usr/share/doc/chrono-compare/LICENSE` (a development build reads the project's own); the built-in copy is
gone. New files `help/licence_text`, `help/licence_scroll_bar`, `help/about_colors.h`. Tests: `test_about` (9) and
`test_help_menu` (8) pass. Two review rounds: the installed licence path, the button states and Shift with the keys
were fixed after the first; the second found nothing real. The README's About picture taken again.

## 7 December 2026: version 0.4.48, the About box's button widths

Check for update at least 150 pixels wide and Close at least 100 at 100% (the owner); a longer label still makes a
button wider. Test: `test_about`. No reviewers (the owner).

## 7 December 2026: version 0.4.49, room around the update check's answer

12 pixels at 100% between the About box's buttons and the update check's answer beside them (the owner's
screenshot: the text touched Check for update). Test: `test_about`. No reviewers (the owner).

## 7 December 2026: version 0.4.50, the About box as the changed section 6

The whole About box in 11 pt (the name bold at 1.4 times that), following the UI scale; Check for update exactly 150
pixels wide and Close 100; the update answer 16 pixels after Check for update, in 360 pixels that wrap. Test:
`test_about`. No reviewers (the owner); the README's About picture was not taken again.
