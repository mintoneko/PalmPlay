#!/usr/bin/env bash
# Cross-build from the verified Electron Windows x64 ZIP and a locally installed NSIS.
set -euo pipefail
cd "$(dirname "$0")/.."
root="$PWD"
archive="$(realpath "$1")"
sha_file="$(realpath "$2")"
out="$(realpath -m "$3")"
makensis="${MAKENSIS:-makensis}"
expected="$(awk '$2=="*electron-v45.6.1-win32-x64.zip"{print $1}' "$sha_file")"
test "${#expected}" -eq 64
printf '%s  %s\n' "$expected" "$archive" | sha256sum -c
stage="$(mktemp -d)"
trap 'rm -rf "$stage"' EXIT
unzip -q "$archive" -d "$stage"
mv "$stage/electron.exe" "$stage/PalmPlay.exe"
rm -f "$stage/resources/default_app.asar"
mkdir -p "$stage/resources/app/build"
cp package.json main.cjs protocol-utils.cjs "$stage/resources/app/"
cp -r ui "$stage/resources/app/"
cp build/palmplay.* "$stage/resources/app/build/"
"$makensis" -WX -V3 "-DDISTDIR=$stage" "-DOUTFILE=$out" "-DICONFILE=$root/build/palmplay.ico" "$root/build/installer.nsi"
