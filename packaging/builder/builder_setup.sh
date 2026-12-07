#!/usr/bin/env bash
#
# SPDX-License-Identifier: AGPL-3.0-only
#
# Chrono Compare, a program that compares and merges files and folders.
# Copyright (C) 2026 Rob Vandenberg
#
# --- Version ------------------------------------------------------------
# builder_setup.sh 0.2.29
#
# --- Version history ----------------------------------------------------
# v0.2.29: curl and perl, for the libraries
# v0.2.28: libtiff, for Qt's TIFF reader
# v0.2.26: Qt's GIF, TIFF and WebP readers
# v0.0.1: Initial release
#
# Runs once, while the builder image is made (packaging/builder/Containerfile). It puts into Ubuntu 22.04 what a
# release build needs and the system does not have:
#   1. a g++ new enough for C++20, Ninja, patchelf and ccache, from Ubuntu itself;
#   2. a Python virtual environment holding aqtinstall and a recent CMake;
#   3. Qt, installed by aqtinstall; the system's own Qt is never used.
set -euo pipefail
export DEBIAN_FRONTEND=noninteractive

QT_VERSION=6.10.2

# 1. From Ubuntu itself, with the system libraries Qt needs to run here.
apt-get update
apt-get install -y --no-install-recommends \
    ca-certificates xz-utils file curl perl \
    g++-12 make ninja-build patchelf ccache pkg-config python3 python3-venv \
    libgl-dev libegl-dev libopengl-dev libxkbcommon-dev \
    libfontconfig1 libfreetype6 libdbus-1-3 libglib2.0-0 libgssapi-krb5-2 \
    libx11-6 libx11-xcb1 libxkbcommon-x11-0 libxcb1 libxcb-cursor0 libxcb-icccm4 libxcb-image0 libxcb-keysyms1 \
    libxcb-randr0 libxcb-render0 libxcb-render-util0 libxcb-shape0 libxcb-shm0 libxcb-sync1 libxcb-xfixes0 \
    libxcb-xinput0 libxcb-xkb1 libxcb-util1 libtiff5 libwayland-client0 libwayland-cursor0 libwayland-egl1
update-alternatives --install /usr/bin/gcc gcc /usr/bin/gcc-12 100
update-alternatives --install /usr/bin/g++ g++ /usr/bin/g++-12 100
update-alternatives --install /usr/bin/cc cc /usr/bin/gcc-12 100
update-alternatives --install /usr/bin/c++ c++ /usr/bin/g++-12 100
rm -rf /var/lib/apt/lists/*

# 2. The tools, in a virtual environment of their own, at fixed versions.
python3 -m venv /opt/tools
/opt/tools/bin/pip install --quiet --no-cache-dir aqtinstall==3.3.0 cmake==3.31.6
export PATH="/opt/tools/bin:$PATH"

# 3. Qt; its base brings Qt's own SVG, the translation tools and Wayland.
aqt install-qt linux desktop "$QT_VERSION" linux_gcc_64 --modules qtimageformats --outputdir /opt/qt
QT="/opt/qt/$QT_VERSION/gcc_64"
for library in Core Gui Widgets Svg; do
    test -f "$QT/lib/libQt6$library.so.6" || { echo "Qt's $library is missing from the install." >&2; exit 1; }
done

echo "Builder image ready: Qt $QT_VERSION in $QT."
