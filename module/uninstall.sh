#!/system/bin/sh
MODDIR=${0%/*}
if [ -x "$MODDIR/bin/clone3ctl" ]; then
    "$MODDIR/bin/clone3ctl" unload >/dev/null 2>&1
fi
exit 0
