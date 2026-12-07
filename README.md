# Chrono Compare

Chrono Compare compares, merges and synchronizes files and folders. It shows two folders or two files side by side,
colours what differs, and lets you copy, merge and edit until both sides are as you want them.

It runs on Linux, in a dark or a light theme, and scales from 50% to 200%.

**In development, not released yet.** See [ROADMAP.md](ROADMAP.md) for what is done and what follows.

## What it does

1. **Folder Compare:** two folder trees side by side, coloured by the result: the same, unimportant differences,
   important differences, newer, older and orphans. Compare by size and time, or by content (CRC, binary or by
   rules), with name filters and file masks. Copy, move, delete, rename, exchange, touch and merge files from the
   tree.
2. **Folder Sync** copies and deletes to make two folders alike, with a preview of what it will do. **Folder Merge**
   merges two versions of a folder, with an optional common ancestor, into an output folder.
3. **Text Compare:** two editable panes, side by side or over and under, with syntax highlighting, word wrap, a
   thumbnail of both files, search and replace, manual alignment and several alignment methods. **Text Merge**
   merges two or three files into an editable output, automatically where it can, with the conflicts marked.
4. **Table Compare:** CSV files and spreadsheets (xlsx, xlsm, ods, xls) and HTML tables, cell by cell, with key
   columns, sorting and tolerances for numbers and text.
5. **Hex Compare:** two files byte by byte, editable.
6. **Picture Compare:** the differences between two pictures (GIF, ICO, JPEG, PNG, TIFF, BMP, WebP), with tolerance,
   offset, zoom, rotation and flip.
7. **Media Compare:** the tags, pictures and sound details of FLAC, MP3 and MP4/AAC files, and the sound itself.
8. **Archives as folders:** zip, 7z, tar and its packed forms, deb, rpm, iso, rar and more open like folders; zip,
   7z and the tar family can be written.
9. **Remote places as folders:** FTP, FTPS, SFTP, WebDAV, Subversion, Amazon S3, Dropbox and OneDrive. Passwords are
   kept only in your desktop's password store.
10. **Snapshots** keep a folder's listing, to compare with later.
11. **Sessions and workspaces:** every comparison can be saved with its settings and opened again; a workspace keeps
    your open windows and tabs.
12. **In your file manager:** in Dolphin, right-click a file or folder, choose "Select file to compare", then
    right-click another and choose "Compare to".
13. **Never loses your data:** every file is written to a new file first and put in place only when it is whole.
14. **Updates itself:** it finds a newer version on GitHub, downloads it, checks it against GitHub's SHA-256
    fingerprint and installs it, after you agree.

## Installing

When the first version is released, the packages will be on the
[releases page](https://github.com/rob-vandenberg/chrono-compare/releases):

| System | Package |
|---|---|
| Debian, Ubuntu, Linux Mint and others | `chrono-compare-<version>-amd64.deb` |
| Fedora, openSUSE and others | `chrono-compare-<version>-x86_64.rpm` |

Open the package with your software installer, or install it from a terminal, for example:

```bash
sudo apt install ./chrono-compare-0.4.40-amd64.deb
```

The package brings everything the program itself needs.

## Updates

Chrono Compare looks for a newer version on GitHub by itself, as often as Settings > General says (daily at first),
and whenever you click **Check for update** in the About box (Help > About..., or F1).

1. **Download** saves the new package in your Downloads folder, shows its progress and can be stopped. The file is
   checked against GitHub's SHA-256 fingerprint; a file that does not match is thrown away.
2. **Install** hands the package to your system's software installer, which asks for your password.
3. **Restart** closes the program and starts the new version.
4. **Skip this update** stops the automatic check from offering this version again.

The requests to GitHub carry only the program's name and version. A copy that was not installed from a package
cannot update itself, and says so.

## Building from source

You need a C++20 compiler, CMake 3.21 or newer and Qt 6.8 or newer (Core, Concurrent, DBus, Gui, Network, Svg,
Widgets, Test and LinguistTools). The libraries for archives, spreadsheets and media tags are built once, at fixed
versions, by a script:

```bash
packaging/builder/build_libraries.sh "$PWD/build-libraries"
```

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCHRONO_COMPARE_LIBRARIES="$PWD/build-libraries"
```

```bash
cmake --build build
```

The program is `build/src/app/chrono-compare`.

## Licence

Copyright © 2026 Rob Vandenberg.

Chrono Compare is free software under the [GNU Affero General Public License, version 3](LICENSE). It includes the
Noto fonts, under the SIL Open Font License: see [fonts/OFL.txt](fonts/OFL.txt).
