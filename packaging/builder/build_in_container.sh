#!/usr/bin/env bash
#
# SPDX-License-Identifier: AGPL-3.0-only
#
# Chrono Compare, a program that compares and merges files and folders.
# Copyright (C) 2026 Rob Vandenberg
#
# --- Version ------------------------------------------------------------
# build_in_container.sh 0.4.40
#
# --- Version history ----------------------------------------------------
# v0.4.40: Qt's TLS plugin, for the update function
# v0.2.29: The libraries linked statically, and their licences
# v0.2.28: libtiff, for Qt's TIFF reader
# v0.2.26: Qt's GIF, TIFF and WebP readers
# v0.0.18: Warnings are printed, not errors; 6 jobs, for the memory
# v0.0.1: Initial release
#
# Runs inside the builder image, started by build.sh. /src is the project, read only; /out receives the
# program folder; /cache keeps the compiler's cache between builds.
#
# It builds the program in Release against our own Qt and makes the program folder: the program,
# qt.conf, lib/ with every library of Qt it needs, plugins/ with Qt's plugins, icons/ made from art/chrono-compare.svg,
# and licences/ with the terms of everything that ships. Every
# library and plugin looks beside itself, and the folder is checked: nothing in it may need a library that is
# neither in it nor on this old system.
set -euo pipefail

QT=/opt/qt/6.10.2/gcc_64
LIBRARIES=/opt/libraries
OUT=/out/chrono-compare
export PATH="/opt/tools/bin:$PATH"
export CCACHE_DIR=/cache/ccache

stop() {
    echo "STOPPED: $1" >&2
    exit 1
}

# Only what a build needs is copied in, never the whole folder.
rm -rf /work
mkdir -p /work
tar -C /src -cf - CMakeLists.txt LICENSE cmake src style art fonts packaging translations | tar -C /work -xf -

cmake -S /work -B /work/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCHRONO_COMPARE_BUILD_TESTS=OFF -DCHRONO_COMPARE_WARNINGS_AS_ERRORS=OFF \
    -DCMAKE_PREFIX_PATH="$QT" -DCHRONO_COMPARE_LIBRARIES="$LIBRARIES" -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
    -DCMAKE_INSTALL_PREFIX="$OUT" >/dev/null
cmake --build /work/build -j6
rm -rf "$OUT"
cmake --install /work/build >/dev/null
cp /work/packaging/qt.conf "$OUT/qt.conf"
mkdir -p "$OUT/icons"
cp /work/build/icons/chrono-compare-*.png "$OUT/icons/"

# --- Qt's plugins: what Chrono Compare on X11 or Wayland needs -----------------------------------------------------
copy_plugins() {
    local kind="$1"
    shift
    mkdir -p "$OUT/plugins/$kind"
    local wanted
    for wanted in "$@"; do
        cp -a "$QT/plugins/$kind/"$wanted "$OUT/plugins/$kind/"
    done
}
copy_plugins platforms 'libqxcb.so' 'libqwayland*.so' 'libqoffscreen.so'
copy_plugins platforminputcontexts '*.so'
copy_plugins platformthemes 'libqxdgdesktopportal.so'
copy_plugins xcbglintegrations '*.so'
copy_plugins imageformats 'libqsvg.so' 'libqico.so' 'libqjpeg.so' 'libqgif.so' 'libqtiff.so' 'libqwebp.so'
copy_plugins iconengines 'libqsvgicon.so'
copy_plugins tls 'libqopensslbackend.so'
for kind in "$QT"/plugins/wayland-*; do
    copy_plugins "$(basename "$kind")" '*.so'
done

# --- Every library the program and its plugins need from our Qt ----------------------
mkdir -p "$OUT/lib"
export LD_LIBRARY_PATH="$QT/lib"
gather() {
    local added=1 file needed name
    while [[ $added -eq 1 ]]; do
        added=0
        while IFS= read -r file; do
            while IFS= read -r needed; do
                name="$(basename "$needed")"
                if [[ "$needed" == "$QT"/lib/* ]]; then
                    if [[ ! -e "$OUT/lib/$name" ]]; then
                        cp -L "$needed" "$OUT/lib/$name"
                        added=1
                    fi
                fi
            done < <(ldd "$file" | awk '/=> \// { print $3 }')
        done < <(find "$OUT" -type f \( -name '*.so*' -o -name chrono-compare \))
    done
}
gather
unset LD_LIBRARY_PATH

# --- libtiff, which Qt's TIFF reader needs and newer systems have in another version -------
# What libtiff needs goes under names of our own: a library of the system that is loaded into the program later
# must find its own version of them, not ours.
TIFF_LIBRARIES="libwebp.so.7 libzstd.so.1 liblzma.so.5 libjbig.so.0 libjpeg.so.8 libdeflate.so.0"
SYSTEM=/usr/lib/x86_64-linux-gnu
TIFF="libchrono-libtiff.so.5"
cp -L "$SYSTEM/libtiff.so.5" "$OUT/lib/$TIFF"
patchelf --set-soname "$TIFF" "$OUT/lib/$TIFF"
patchelf --replace-needed libtiff.so.5 "$TIFF" "$OUT/plugins/imageformats/libqtiff.so"
for library in $TIFF_LIBRARIES; do
    cp -L "$SYSTEM/$library" "$OUT/lib/libchrono-$library"
    patchelf --set-soname "libchrono-$library" "$OUT/lib/libchrono-$library"
    patchelf --replace-needed "$library" "libchrono-$library" "$OUT/lib/$TIFF"
done

# Every library and plugin looks beside itself: lib/ for a library, the right number of folders up for a plugin.
for library in "$OUT"/lib/*.so*; do
    patchelf --set-rpath '$ORIGIN' "$library"
done
while IFS= read -r plugin; do
    relative="$(realpath --relative-to="$(dirname "$plugin")" "$OUT/lib")"
    patchelf --set-rpath "\$ORIGIN/$relative" "$plugin"
done < <(find "$OUT/plugins" -type f -name '*.so')
patchelf --set-rpath '$ORIGIN/lib' "$OUT/chrono-compare"

MISSING="$(find "$OUT" -type f \( -name '*.so*' -o -name chrono-compare \) -exec ldd {} + 2>/dev/null | grep 'not found' | sort -u || true)"
[[ -z "$MISSING" ]] || stop "a library is missing from the program folder:
$MISSING"

# --- The licences: the terms of everything that ships, beside the program, in every package ---------------------
LICENCES="$OUT/licences"
rm -rf "$LICENCES"
licence() {
    local into="$1" file
    shift
    mkdir -p "$LICENCES/$into"
    for file in "$@"; do
        [[ -f "$file" ]] || stop "a licence text is missing: $file."
        cp -L "$file" "$LICENCES/$into/"
    done
}
licence qt /work/packaging/licences/LGPL-3.0.txt /work/packaging/licences/GPL-3.0.txt \
    /work/packaging/licences/GPL-2.0.txt "$QT"/sbom/*.spdx*
licence noto-fonts /work/fonts/OFL.txt
for package in libtiff5 libwebp7 libzstd1 liblzma5 libjbig0 libjpeg-turbo8 libdeflate0; do
    licence "$package" "/usr/share/doc/$package/copyright"
done
for folder in "$LIBRARIES"/licences/*; do
    licence "$(basename "$folder")" "$folder"/*
done
find "$LICENCES" -type f -exec chmod 0644 {} +

# The program starts here, with no screen, and keeps running: a first check before the packages.
QT_QPA_PLATFORM=offscreen timeout 5 "$OUT/chrono-compare" >/dev/null 2>&1 && RESULT=0 || RESULT=$?
[[ $RESULT -eq 124 ]] || stop "the built program stopped at once (exit $RESULT)."

echo "Program folder ready: $(du -sh "$OUT" | cut -f1)."
