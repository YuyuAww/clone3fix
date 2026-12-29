#!/system/bin/sh
if [ "$(uname -m)" != "aarch64" ]; then
    abort "! Unsupported architecture: $(uname -m) (arm64 required)"
fi
set_perm_recursive "$MODPATH/bin" 0 0 0755 0755
set_perm "$MODPATH/clone3fix.kpm" 0 0 0644
set_perm "$MODPATH/module.prop" 0 0 0644
