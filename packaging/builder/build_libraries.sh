#!/usr/bin/env bash
#
# SPDX-License-Identifier: AGPL-3.0-only
#
# Chrono Compare, a program that compares and merges files and folders.
# Copyright (C) 2026 Rob Vandenberg
#
# --- Version ------------------------------------------------------------
# build_libraries.sh 0.2.29
#
# --- Version history ----------------------------------------------------
# v0.2.29: Initial release
#
# build_libraries.sh <prefix>: builds the libraries Chrono Compare links statically, each at a fixed version, fetched
# from its makers over https and refused when its SHA-256 differs from the one written here. It runs as an ordinary
# person, changes nothing outside <prefix>, and builds only what <prefix> does not have yet. Afterwards <prefix> holds
# include/, lib/ and licences/. Needs curl, tar, xz, perl, make, cmake, binutils, gcc and g++.
#
# Where a checksum comes from stands above it: (maker) was published by the makers, (taken) was taken from the first
# download over https, on 25 November 2026, because they publish none.
set -euo pipefail

[[ $# -eq 1 && -n "$1" ]] || { echo "Usage: build_libraries.sh <prefix>" >&2; exit 1; }
mkdir -p "$1"
PREFIX="$(cd "$1" && pwd)"
JOBS=4
# Flags the environment sets for something else do not belong in here.
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS MAKEFLAGS PKG_CONFIG_PATH
export CC="${CC:-gcc}" CXX="${CXX:-g++}"
COMPILE="-O2 -fPIC -fvisibility=hidden -fstack-protector-strong -D_FORTIFY_SOURCE=2"

mkdir -p "$PREFIX/include" "$PREFIX/lib" "$PREFIX/licences" "$PREFIX/built"
WORK="$(mktemp -d "$PREFIX/work.XXXXXX")"
trap 'rm -rf "${WORK:?}"' EXIT

stop() {
    echo "STOPPED: $1" >&2
    exit 1
}

for tool in curl tar xz perl make cmake "$CC" "$CXX"; do
    command -v "$tool" >/dev/null || stop "$tool is not installed."
done

# fetch <name> <address> <SHA-256>: SOURCE becomes the folder it was unpacked into. What is fetched is data: every
# archive goes into a new empty folder of its own.
fetch() {
    local archive="$WORK/$1.archive" folder="$WORK/$1" sum
    curl --fail --silent --show-error --location --proto '=https' --proto-redir '=https' --max-time 300 \
        --retry 2 --output "$archive" "$2" || stop "$1 could not be fetched from $2."
    sum="$(sha256sum "$archive" | cut -d' ' -f1)"
    [[ "$sum" == "$3" ]] || stop "$1 is not the file it should be: its SHA-256 is $sum, not $3."
    mkdir "$folder"
    case "$2" in
        *.tar.xz) tar --extract --xz --no-same-owner --file "$archive" --directory "$folder" ;;
        *) tar --extract --gzip --no-same-owner --file "$archive" --directory "$folder" ;;
    esac
    local entries=("$folder"/*)
    SOURCE="$folder"
    if [[ ${#entries[@]} -eq 1 && -d "${entries[0]}" ]]; then
        SOURCE="${entries[0]}"
    fi
}

licence() {
    local name="$1"
    shift
    mkdir -p "$PREFIX/licences/$name" && cp "$@" "$PREFIX/licences/$name/"
}

# library <name> <version> <address> <SHA-256>: fetches it and runs build_<name> in its folder, unless it is there.
library() {
    local stamp="$PREFIX/built/$1-$2" log="$WORK/$1.log"
    if [[ -e "$stamp" ]]; then
        echo "$1 $2: already built"
        return
    fi
    echo "$1 $2: building"
    fetch "$1" "$3" "$4"
    if ! (cd "$SOURCE" && "build_$1") >"$log" 2>&1; then
        tail -40 "$log" >&2
        stop "$1 could not be built."
    fi
    touch "$stamp"
}

with_cmake() {
    cmake -S . -B build-here -DCMAKE_BUILD_TYPE=None -DCMAKE_INSTALL_PREFIX="$PREFIX" \
        -DCMAKE_INSTALL_LIBDIR=lib -DCMAKE_PREFIX_PATH="$PREFIX" -DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF \
        -DCMAKE_C_FLAGS="$COMPILE" -DCMAKE_CXX_FLAGS="$COMPILE" -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
        -DBUILD_SHARED_LIBS=OFF "$@" \
        && cmake --build build-here -j"$JOBS" && cmake --install build-here
}

# --- The libraries ------------------------------------------------------------------------------------------------

build_zlib() {
    CFLAGS="$COMPILE" ./configure --static --prefix="$PREFIX" \
        && make -j"$JOBS" libz.a \
        && cp libz.a "$PREFIX/lib/" && cp zlib.h zconf.h "$PREFIX/include/" && licence zlib LICENSE
}

build_bzip2() {
    make -j"$JOBS" libbz2.a CC="$CC" CFLAGS="$COMPILE -D_FILE_OFFSET_BITS=64" \
        && cp libbz2.a "$PREFIX/lib/" && cp bzlib.h "$PREFIX/include/" && licence bzip2 LICENSE
}

build_xz() {
    CFLAGS="$COMPILE" ./configure --prefix="$PREFIX" --libdir="$PREFIX/lib" --disable-shared --enable-static \
        --disable-xz --disable-xzdec --disable-lzmadec --disable-lzmainfo --disable-scripts --disable-doc \
        --disable-nls --disable-dependency-tracking --with-pic \
        && make -j"$JOBS" && make install && licence xz COPYING COPYING.0BSD
}

build_zstd() {
    make -C lib -j"$JOBS" libzstd.a CC="$CC" CFLAGS="$COMPILE" ZSTD_LEGACY_SUPPORT=0 ZSTD_NO_ASM=1 \
        ZSTD_LIB_DICTBUILDER=0 ZSTD_LIB_DEPRECATED=0 \
        && cp lib/libzstd.a "$PREFIX/lib/" && cp lib/zstd.h lib/zstd_errors.h "$PREFIX/include/" \
        && licence zstd LICENSE
}

# One build for everybody. It reads no settings file of the system: what that names is made for the system's own
# OpenSSL.
build_openssl() {
    perl ./Configure linux-x86_64 --prefix="$PREFIX" --libdir=lib --openssldir=/etc/ssl \
        no-shared no-module no-tests no-apps no-docs no-autoload-config no-ui-console no-comp \
        -fPIC -fvisibility=hidden \
        && make -j"$JOBS" build_libs && make install_dev && licence openssl LICENSE.txt
}

build_libarchive() {
    with_cmake -DENABLE_OPENSSL=ON -DOPENSSL_USE_STATIC_LIBS=ON -DOPENSSL_ROOT_DIR="$PREFIX" \
        -DENABLE_ZLIB=ON -DZLIB_INCLUDE_DIR="$PREFIX/include" -DZLIB_LIBRARY="$PREFIX/lib/libz.a" \
        -DENABLE_BZip2=ON -DBZIP2_INCLUDE_DIR="$PREFIX/include" -DBZIP2_LIBRARIES="$PREFIX/lib/libbz2.a" \
        -DENABLE_LZMA=ON -DLIBLZMA_INCLUDE_DIR="$PREFIX/include" -DLIBLZMA_LIBRARY="$PREFIX/lib/liblzma.a" \
        -DENABLE_ZSTD=ON -DZSTD_INCLUDE_DIR="$PREFIX/include" -DZSTD_LIBRARY="$PREFIX/lib/libzstd.a" \
        -DENABLE_NETTLE=OFF -DENABLE_MBEDTLS=OFF -DENABLE_LIBB2=OFF -DENABLE_LZ4=OFF -DENABLE_LZO=OFF \
        -DENABLE_LIBXML2=OFF -DENABLE_EXPAT=OFF -DENABLE_PCREPOSIX=OFF -DENABLE_PCRE2POSIX=OFF \
        -DENABLE_ICONV=ON -DENABLE_ACL=OFF -DENABLE_TAR=OFF -DENABLE_CPIO=OFF -DENABLE_CAT=OFF -DENABLE_UNZIP=OFF \
        -DENABLE_TEST=OFF -DENABLE_WERROR=OFF -DENABLE_INSTALL=ON \
        && licence libarchive COPYING
}

# Under the LGPL 2.1 or newer, which holds without libntfs-3g.
build_wimlib() {
    CFLAGS="$COMPILE" ./configure --prefix="$PREFIX" --libdir="$PREFIX/lib" --disable-shared --enable-static \
        --without-ntfs-3g --without-fuse --disable-dependency-tracking --with-pic \
        && make -j"$JOBS" libwim.la && cp .libs/libwim.a "$PREFIX/lib/" && cp include/wimlib.h "$PREFIX/include/" \
        && licence wimlib COPYING COPYING.LGPL COPYING.GPLv3
}

# Its last release as a file, 0.40a, is no longer where its maker put it; this is the maker's own repository as it
# was left in 2009. Its own build needs tools that are gone, and it is two files.
build_chmlib() {
    local file
    for file in chm_lib lzx; do
        # shellcheck disable=SC2086
        "$CC" -std=gnu99 $COMPILE -D_GNU_SOURCE -D_FILE_OFFSET_BITS=64 -DCHM_MT -DCHM_USE_PREAD -DCHM_USE_IO64 -w \
            -c "src/$file.c" -o "$file.o" || return 1
    done
    ar rcs "$PREFIX/lib/libchm.a" chm_lib.o lzx.o && cp src/chm_lib.h "$PREFIX/include/" \
        && licence chmlib COPYING AUTHORS
}

build_libssh2() {
    with_cmake -DCRYPTO_BACKEND=OpenSSL -DOPENSSL_USE_STATIC_LIBS=ON -DOPENSSL_ROOT_DIR="$PREFIX" \
        -DENABLE_ZLIB_COMPRESSION=ON -DZLIB_INCLUDE_DIR="$PREFIX/include" -DZLIB_LIBRARY="$PREFIX/lib/libz.a" \
        -DBUILD_STATIC_LIBS=ON -DBUILD_EXAMPLES=OFF -DBUILD_TESTING=OFF -DENABLE_WERROR=OFF \
        && licence libssh2 COPYING
}

# No certificates are built in, because every distribution keeps them elsewhere: the program names the file, and
# otherwise OpenSSL's own place is looked in.
build_curl() {
    with_cmake -DBUILD_CURL_EXE=OFF -DBUILD_STATIC_LIBS=ON -DBUILD_LIBCURL_DOCS=OFF -DBUILD_MISC_DOCS=OFF \
        -DENABLE_CURL_MANUAL=OFF -DBUILD_TESTING=OFF -DBUILD_EXAMPLES=OFF -DCURL_USE_PKGCONFIG=OFF \
        -DCURL_ENABLE_SSL=ON -DCURL_USE_OPENSSL=ON -DOPENSSL_USE_STATIC_LIBS=ON -DOPENSSL_ROOT_DIR="$PREFIX" \
        -DCURL_USE_LIBSSH2=ON -DLIBSSH2_INCLUDE_DIR="$PREFIX/include" -DLIBSSH2_LIBRARY="$PREFIX/lib/libssh2.a" \
        -DCURL_ZLIB=ON -DZLIB_INCLUDE_DIR="$PREFIX/include" -DZLIB_LIBRARY="$PREFIX/lib/libz.a" \
        -DCURL_BROTLI=OFF -DCURL_ZSTD=OFF -DUSE_NGHTTP2=OFF -DUSE_LIBIDN2=OFF -DCURL_USE_LIBPSL=OFF \
        -DCURL_USE_GSSAPI=OFF -DCURL_CA_BUNDLE=none -DCURL_CA_PATH=none -DCURL_CA_FALLBACK=ON \
        -DCURL_DISABLE_DICT=ON -DCURL_DISABLE_FILE=ON -DCURL_DISABLE_GOPHER=ON -DCURL_DISABLE_IMAP=ON \
        -DCURL_DISABLE_LDAP=ON -DCURL_DISABLE_LDAPS=ON -DCURL_DISABLE_MQTT=ON -DCURL_DISABLE_POP3=ON \
        -DCURL_DISABLE_RTSP=ON -DCURL_DISABLE_SMB=ON -DCURL_DISABLE_SMTP=ON -DCURL_DISABLE_TELNET=ON \
        -DCURL_DISABLE_TFTP=ON -DCURL_DISABLE_WEBSOCKETS=ON -DCURL_DISABLE_IPFS=ON \
        && licence curl COPYING
}

# What plays MP3 and FLAC, and the sound output, which it loads from the system while it runs. Who includes
# miniaudio.h has to have the same MA_ definitions: cmake/ChronoCompareLibraries.cmake gives them.
build_miniaudio() {
    # shellcheck disable=SC2086
    "$CC" $COMPILE -DMA_NO_ENCODING -DMA_NO_WAV -DMA_NO_GENERATION -DMA_NO_RESOURCE_MANAGER -DMA_NO_NODE_GRAPH \
        -DMA_NO_ENGINE -DMA_ENABLE_ONLY_SPECIFIC_BACKENDS -DMA_ENABLE_PULSEAUDIO -DMA_ENABLE_ALSA -DMA_ENABLE_NULL \
        -c miniaudio.c -o miniaudio.o \
        && ar rcs "$PREFIX/lib/libminiaudio.a" miniaudio.o && cp miniaudio.h "$PREFIX/include/" \
        && licence miniaudio LICENSE
}

build_faad2() {
    with_cmake -DFAAD_BUILD_CLI=OFF -DFAAD_BUNDLED_MODE=OFF \
        && licence faad2 COPYING AUTHORS
}

build_libxls() {
    CFLAGS="$COMPILE" CXXFLAGS="$COMPILE" ./configure --prefix="$PREFIX" --disable-shared --enable-static --with-pic \
        --disable-dependency-tracking \
        && make -j"$JOBS" libxlsreader.la && cp .libs/libxlsreader.a "$PREFIX/lib/" \
        && mkdir -p "$PREFIX/include/libxls" && cp include/xls.h "$PREFIX/include/" \
        && cp include/libxls/*.h "$PREFIX/include/libxls/" && licence libxls LICENSE
}

# Only the 7z archives, with the methods found in them and AES: what its makers build their small 7z program from,
# without the command line, with the other methods 7z archives hold, and with the way in of their library. Nothing
# of the unRAR code is built or copied.
build_sevenzip() {
    local leave=" BenchCon ConsoleClose ExtractCallbackConsole HashCon List Main MainAr OpenCallbackConsole"
    leave+=" PercentPrinter UpdateCallbackConsole UserInputUtils ArchiveCommandLine ArchiveExtractCallback"
    leave+=" ArchiveOpenCallback Bench DefaultName EnumDirItems Extract ExtractingFilePath HashCalc LoadCodecs"
    leave+=" OpenArchive PropIDUtils SetProperties SortUtils TempFiles Update UpdateAction UpdateCallback UpdatePair"
    leave+=" UpdateProduce CommandLineParser StdInStream StdOutStream ListFileUtils LzmaHandler SplitHandler XzHandler"
    leave+=" FileSystem Registry MemoryLock DLL DllSecur resource SystemInfo "
    local top="$PWD" objects=() name
    cd CPP/7zip/Bundles/Alone7z || return 1
    for name in $(sed -n 's/^  \$O\/\([A-Za-z0-9]*\)\.o.*/\1/p' makefile.gcc | sort -u) \
        ArchiveExports CodecExports DllExports2 LzOutWindow BitlDecoder HuffmanDecoder \
        PpmdDecoder PpmdEncoder PpmdRegister Ppmd7 Ppmd7Dec Ppmd7aDec Ppmd7Enc \
        BZip2Crc BZip2Decoder BZip2Encoder BZip2Register DeflateDecoder DeflateEncoder DeflateRegister \
        Deflate64Register BwtSort HuffEnc Sort; do
        case "$leave" in *" $name "*) continue ;; esac
        # Not every name is a file of its own in every version.
        [[ -n "$(find "$top" -name "$name.c" -o -name "$name.cpp")" ]] || continue
        objects+=("o/$name.o")
    done
    mkdir -p o
    make -f makefile.gcc -j"$JOBS" O=o CC="$CC" CXX="$CXX" CFLAGS_WARN_WALL= CFLAGS_WARN= CXX_WARN_FLAGS= \
        FLAGS_BASE="-fvisibility=hidden -fstack-protector-strong" "${objects[@]}" || return 1
    # Its formats and methods make themselves known when the program starts, which they do only when they are linked:
    # so all of it is one object, and only the functions of its library can be seen from outside.
    ld -r --force-group-allocation -o sevenzip-all.o "${objects[@]}" || return 1
    objcopy --keep-global-symbol=CreateObject --keep-global-symbol=CreateDecoder --keep-global-symbol=CreateEncoder \
        --keep-global-symbol=GetNumberOfFormats --keep-global-symbol=GetHandlerProperty \
        --keep-global-symbol=GetHandlerProperty2 --keep-global-symbol=GetNumberOfMethods \
        --keep-global-symbol=GetMethodProperty --keep-global-symbol=GetIsArc sevenzip-all.o sevenzip.o || return 1
    rm -f "$PREFIX/lib/libsevenzip.a"
    ar rcs "$PREFIX/lib/libsevenzip.a" sevenzip.o || return 1
    cd "$top" && mkdir -p "$PREFIX/include/sevenzip" || return 1
    find C CPP/Common CPP/Windows CPP/7zip -maxdepth 2 -name '*.h' ! -name 'Rar*' ! -path '*/UI/*' \
        ! -path '*/Bundles/*' -exec cp --parents {} "$PREFIX/include/sevenzip/" \; || return 1
    licence sevenzip DOC/License.txt DOC/copying.txt
}

# (maker): on its page
library zlib 1.4 https://zlib.net/zlib-1.4.tar.xz \
    4f11c512053d7bab8d9e9b89bde3575add3e4c50a383b42ef6cb837035fc5a7c
# (taken), from the file whose SHA-512 is the one in the makers' sha512.sum
library bzip2 1.0.8 https://sourceware.org/pub/bzip2/bzip2-1.0.8.tar.gz \
    ab5a03176ee106d3f0fa90e381da478ddae405918153cca248e682cd0c4a2269
# (maker): on its release page
library xz 5.8.4 https://github.com/tukaani-project/xz/releases/download/v5.8.4/xz-5.8.4.tar.xz \
    4ce24038fd4221e0d13bc1a2de7a4db56e90b92b3bf75321f6c14be73f65de4b
# (maker): on its release page
library zstd 1.6.0 https://github.com/facebook/zstd/releases/download/v1.6.0/zstd-1.6.0.tar.gz \
    2ba599ae2a257976278e7e71e998433a387bfd18aa7b78678229fd5d84f5e9b8
# (maker): the .sha256 beside it
library openssl 4.1.0 https://github.com/openssl/openssl/releases/download/openssl-4.1.0/openssl-4.1.0.tar.gz \
    50c17baf54cb008f6ce42d50deb4b28050a1aad711636cabd4b241c7e90cc2fd
# (maker): on its release page
library libarchive 3.8.11 https://libarchive.org/downloads/libarchive-3.8.11.tar.xz \
    a3dc0872b1b39da34dc18ef1b944f0f11ffd37425d70ae04be679279f1cf43d2
# (taken)
library wimlib 1.14.5 https://wimlib.net/downloads/wimlib-1.14.5.tar.gz \
    84221a3abd5b91228f15f8e6065c335a336237b5738197b75bf419eea561a194
# (taken)
library chmlib 0.40a-2bef8d0 \
    https://github.com/jedwing/CHMLib/archive/2bef8d063ec7d88a8de6fd9f0513ea42ac0fa21f.tar.gz \
    c6a6e0cc46d0597045e82972347f95744bb2da6c1db7afc6db303051b37b1ca7
# (taken)
library libssh2 1.11.1 https://libssh2.org/download/libssh2-1.11.1.tar.xz \
    9954cb54c4f548198a7cbebad248bdc87dd64bd26185708a294b2b50771e3769
# (maker): on its release page
library curl 8.23.0 https://curl.se/download/curl-8.23.0.tar.xz \
    8dadd7d2536a314f982ad05a651b713f426bf7d02cc2c76cffb9796f2218e6c5
# (taken)
library miniaudio 0.11.26 https://github.com/mackron/miniaudio/archive/refs/tags/0.11.26.tar.gz \
    838ba55a21c9142adf7b76bdc4351e5cd8b7ae128f46b25ec25f94ae9969c600
# (taken)
library faad2 2.11.4 https://github.com/knik0/faad2/archive/refs/tags/2.11.4.tar.gz \
    ee479ccbae4a8387ab696e6f21a481bd83fe3881471cafa81b4ae59d7d3aed43
# (maker): on its release page
library libxls 1.6.4 https://github.com/libxls/libxls/releases/download/v1.6.4/libxls-1.6.4.tar.gz \
    064ee1da6cf3d481d8af4a936e0e0ce0190114e468fb7dfef5a81610746081e0
# (maker): on its release page
library sevenzip 26.06 https://github.com/ip7z/7zip/releases/download/26.06/7z2606-src.tar.xz \
    a4e374c8f864f51df48c2cfd0e1413ec3b2ea030deae852d6a655402ebb61ac4

echo "Libraries ready in $PREFIX: $(du -sh "$PREFIX/lib" | cut -f1)."
