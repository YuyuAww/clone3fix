#!/bin/sh
# Package a standard Magisk/APatch module ZIP from module/ + out/.
# Usage: sh build-local-zip.sh [output.zip]
set -eu
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
OUT_ZIP=${1:-"$DIR/clone3fix-module.zip"}
case "$OUT_ZIP" in
    /*) ;;
    *) OUT_ZIP="$(pwd)/$OUT_ZIP" ;;
esac

for f in "$DIR/out/clone3fix.kpm" "$DIR/out/clone3ctl"; do
    [ -f "$f" ] || { echo "missing $f (run build.sh first)" >&2; exit 1; }
done

STAGE=$(mktemp -d /tmp/clone3fix_stage.XXXXXX)
trap 'rm -rf "$STAGE"' EXIT INT TERM
cp -r "$DIR/module/." "$STAGE/"
mkdir -p "$STAGE/bin"
cp "$DIR/out/clone3fix.kpm" "$STAGE/clone3fix.kpm"
cp "$DIR/out/clone3ctl" "$STAGE/bin/clone3ctl"

chmod 0644 "$STAGE/module.prop" "$STAGE/clone3fix.kpm" "$STAGE/META-INF/com/google/android/updater-script"
chmod 0755 "$STAGE"/*.sh "$STAGE/bin/clone3ctl" "$STAGE/META-INF/com/google/android/update-binary"

for s in "$STAGE"/*.sh "$STAGE/META-INF/com/google/android/update-binary"; do
    sh -n "$s" || { echo "shell syntax error in $s" >&2; exit 1; }
done

rm -f "$OUT_ZIP"
(cd "$STAGE" && zip -qr "$OUT_ZIP" .)
echo "OK: $OUT_ZIP"
