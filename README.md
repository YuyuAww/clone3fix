# clone3fix

一个 **KernelPatch Module (KPM)**：把 `__arm64_sys_clone3`（系统调用 435）在内核层直接返回 `-ENOSYS`，让 glibc 2.34+ 恢复对 `clone(2)` 的自动回退，修复在「新 Android + 老 4.19 内核回移 clone3」设备上，所有 glibc 程序（Node、Python 线程等）无法创建线程的问题。

- 对应问题：[WSK-build/DSHBox#54](https://github.com/WSK-build/DSHBox/issues/54)
- 适用环境：KernelPatch / APatch / FolkPatch，ARM64 Linux 4.19（已验证：Xiaomi 10 Pro / M2007J1SC，Android 17，`4.19.157-Fuutao-Qn_miao-gc50380e2c`）
- 作者：YuyuAww · License：GPL-2.0

## 原理

部分第三方移植 ROM 为了在 4.19 内核上跑 Android 17，把 5.x 的 `clone3` 系统调用回移了进来，但实现有缺陷：glibc 2.34+ 的 `__clone_internal` 只有在 `clone3` 返回 `ENOSYS` 时才会回退到 `clone(2)`；如果返回 `EINVAL` 等其他错误，glibc 会把它当作致命错误，导致 `pthread_create` 失败，Node 启动即在 `uv_thread_create` 断言崩溃。

本机内核逆向确认（详见 [docs/kernel-notes.md](docs/kernel-notes.md)）：`copy_clone_args_from_user`（偏移 `0x31d34`）只检查了 size（80–4096）和用户态地址范围，**并未真正从用户态拷贝 `clone_args`**，随后的 `__arm64_sys_clone3` 直接读取未初始化栈字段，导致合法的 glibc 调用也稳定返回 `EINVAL`。

主线 Linux 4.19 本来就没有 `clone3`，返回 `ENOSYS` 正是内核应有的兼容语义。因此本模块不修改参数、不模拟线程创建，只做一件事：

```c
before_clone3() {
    fargs->skip_origin = 1;
    fargs->ret = -ENOSYS;   /* -38 */
}
```

对 Android 本身无影响：Android 17 bionic 的 `pthread_create` 走的是 `clone`（`__bionic_clone`），`clone3()` 仅是显式调用方使用的公开入口，返回 ENOSYS 是 pre-5.3 内核的正常行为。

## 目录结构

```
.
├── kpm/
│   ├── clone3fix.c        # KPM 源码：inline hook __arm64_sys_clone3
│   ├── clone3ctl.c        # 静态 ARM64 控制工具（load/unload/ctl）
│   └── kpm.lds            # KPM 链接脚本
├── module/                # Magisk / APatch 模块模板
│   ├── module.prop
│   ├── post-fs-data.sh    # 开机自动加载 KPM
│   ├── uninstall.sh       # 卸载时 unload KPM
│   ├── customize.sh
│   └── META-INF/...
├── docs/kernel-notes.md   # 内核问题定位记录
├── build.sh               # 编译 KPM + clone3ctl 到 out/
├── build-local-zip.sh     # 打包模块 ZIP
└── .github/workflows/build.yml
```

## 构建

依赖：

- aarch64 GCC（`aarch64-linux-gnu-gcc` 或 `aarch64-alpine-linux-musl-gcc`）
- KernelPatch 源码（提供 KPM 头文件）

```sh
git clone --depth 1 https://github.com/bmax121/KernelPatch.git /tmp/KP
sh build.sh
# 产物：out/clone3fix.kpm、out/clone3ctl
```

可选环境变量：`KP_DIR=/path/to/KernelPatch`、`CC=aarch64-linux-gnu-gcc`。

打包成标准 Magisk/APatch 模块 ZIP（开机自动加载）：

```sh
sh build-local-zip.sh
# 产物：clone3fix-module.zip
```

## 安装与使用

1. 在 APatch / KernelPatch 管理器里刷入 `clone3fix-module.zip`，重启即可（`post-fs-data.sh` 会自动 `load`）。
2. 也可手动加载/控制（需要 root）：

```sh
clone3ctl load   /path/to/clone3fix.kpm   # 加载
clone3ctl loaded                          # 是否已加载
clone3ctl ctl status                      # {"loaded":true,"enabled":1,"calls":N,"ret":"ENOSYS"}
clone3ctl ctl disable                     # 暂停拦截，恢复原始 clone3 行为
clone3ctl ctl enable                      # 重新启用
clone3ctl ctl reset                       # 清零调用计数
clone3ctl unload                          # 立即卸载并复原 hook
clone3ctl list                            # 列出已加载 KPM
```

## 验证

```sh
# 修复前：clone3(NULL, 0) -> -1 errno 22 (EINVAL)（glibc 会失败）
# 修复后：clone3(NULL, 0) -> -1 errno 38 (ENOSYS)（glibc 自动回退 clone(2)）
python3 -c 'import ctypes; l=ctypes.CDLL(None,use_errno=True); print(l.syscall(435,None,0), ctypes.get_errno())'

# DSHBox / proot 内：
node -e 'console.log(1)'
python3 -c "import threading; threading.Thread(target=lambda: None).start()"
```

## 回滚

- 临时：`clone3ctl unload`（或 `ctl disable` 只停用不卸载）
- 永久：卸载模块并重启，或在 `/data/adb/modules/clone3fix/` 放置 `disable` 文件后重启。

## 备注

- 本模块针对的是「clone3 回移实现损坏、必须返回 ENOSYS」的场景。如果你的内核 `clone3` 工作正常，不需要也不应该安装它。
- 更彻底的修复应由 ROM/内核作者在源码层把 `sys_clone3` 恢复为主线语义（返回 ENOSYS）或补全 `copy_clone_args_from_user`。本模块提供一个无需重编/刷写 boot 的内核层临时修正。
