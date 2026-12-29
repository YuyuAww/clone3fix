#!/system/bin/sh
MODDIR=${0%/*}
[ -f "$MODDIR/disable" ] && exit 0
"$MODDIR/bin/clone3ctl" load "$MODDIR/clone3fix.kpm" >/dev/null 2>&1
exit 0
