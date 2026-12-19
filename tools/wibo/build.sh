#!/bin/sh
# Builds the wibo that GPT subagents use to run the Win32 compiler inside
# Codex's Linux sandbox (docs/subagents.md): wibo's own source, pinned by the
# SHA-256 of its release archive, with tools/wibo/no-dump.patch applied. Run
# as root in the gow-decomp distro, from the repository root:
#
#   wsl -d gow-decomp -u root -- env GOW_CPUS=0-3 sh tools/limit.sh sh tools/wibo/build.sh
#
# Needs the apt packages docs/subagents.md lists. Installs
# $GOW_WIBO_PREFIX/wibo-x86_64 (default /opt/wibo/1.2.0-gow) and prints its
# SHA-256. The configure step fetches mimalloc and liburing at the commits
# wibo's CMakeLists pins, and the build installs its own code generator's
# Python packages; the network is needed for both.
set -eu

VERSION=1.2.0
ARCHIVE_URL=https://github.com/decompals/wibo/archive/refs/tags/$VERSION.tar.gz
ARCHIVE_SHA256=2ad80a68f6dfff93b27fe1b417c0bb3c0f1dae280bbf3a374a050e59bee7bea0
PREFIX=${GOW_WIBO_PREFIX:-/opt/wibo/$VERSION-gow}
PATCH=$(cd "$(dirname "$0")" && pwd)/no-dump.patch

src=$(mktemp -d)
trap 'rm -rf "$src"' EXIT
curl -fsSL -o "$src/wibo.tar.gz" "$ARCHIVE_URL"
echo "$ARCHIVE_SHA256  $src/wibo.tar.gz" | sha256sum -c --quiet -
tar -xzf "$src/wibo.tar.gz" -C "$src" --strip-components=1
patch -p1 --forward -d "$src" <"$PATCH"
# The release64 (gcc) preset does not link with Ubuntu 24.04's GNU ld, which
# has no --image-base; wibo's own Ubuntu build uses clang and lld too.
cmake -S "$src" --preset release64-clang \
    -DCMAKE_AR:PATH=/usr/bin/llvm-ar -DCMAKE_RANLIB:PATH=/usr/bin/llvm-ranlib \
    -DWIBO_VERSION:STRING=$VERSION-gow -DWIBO_ENABLE_FIXTURE_TESTS=OFF >/dev/null
LIBCLANG_PATH=/usr/lib/llvm-18/lib cmake --build "$src/build/release64-clang" \
    -j "${GOW_JOBS:-2}" >/dev/null
strip -g "$src/build/release64-clang/wibo"
mkdir -p "$PREFIX"
install -m 755 "$src/build/release64-clang/wibo" "$PREFIX/wibo-x86_64"
install -m 644 "$PATCH" "$PREFIX/no-dump.patch"
sha256sum "$PREFIX/wibo-x86_64"
