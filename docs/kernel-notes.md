# 内核问题定位记录

设备：Xiaomi 10 Pro（M2007J1SC，cmi），Android 17（API 37）
内核：`4.19.157-Fuutao-Qn_miao-gc50380e2c #0 SMP PREEMPT Wed Sep 30 08:50:45 CST 2026 aarch64`

## 现象

- 在 DSHBox 的 proot（Debian trixie，glibc 2.41）环境中，Node 24 启动即 `Assertion failed: (0) == uv_thread_create(...)`，signal 6；Python `threading.Thread(...).start()` 报 `RuntimeError: can't start new thread`。
- 主机侧（musl/bionic）线程正常。

## 系统调用行为

- `syscall(435, NULL, 0)` → `-1, errno 22 (EINVAL)`
- glibc 2.34+ `__clone_internal` 逻辑：仅当 `clone3` 返回 `ENOSYS` 才回退 `clone(2)`；`EINVAL` 被当成致命错误。

## 内核镜像反汇编（`kptools unpack` + `objdump -D -b binary -m aarch64`）

- `__arm64_sys_clone3` @ `0x316f4`
- `copy_clone_args_from_user` @ `0x31d34`

`copy_clone_args_from_user`（`kargs, uargs, usize`）关键指令：

```
31d34: cmp x2, #0x1000        ; usize > PAGE_SIZE -> -E2BIG
31d38: b.hi 0x31d8c
31d3c: cmp x2, #0x50          ; usize < 80 -> -EINVAL
31d40: b.cc 0x31d94
31d44: ldr x9, [x0, #64]      ; 读 kargs 预置的 set_tid 指针
...   access_ok 范围检查（uargs + usize）
31d7c: cbz x1, 0x31d9c        ; 失败 -> -EFAULT
31d80: str x9, [x0, #64]
31d84: mov w0, wzr
31d88: ret
```

整个函数没有任何从 `uargs`（用户态 `clone_args*`）读取/拷贝数据的 load 指令，也没有调用 `copy_from_user`/`copy_struct_from_user`。`__arm64_sys_clone3` 在返回 0 后直接读取位于栈上 `kargs`（`sp+8`）的 `flags`（`sp+8`）与 `exit_signal`（`sp+40`）并做合法性校验，随机/未初始化值大概率触发：

```
31748: mov x9, #0xfffffffe000000ff
3174c: movk x9, #0x40, lsl #16
31754: tst x8, x9
31758: b.ne 0x31724           ; -> mov x0, #-22 (EINVAL)
...
31770: tst x8, #0x18000       ; CLONE_PARENT | CLONE_THREAD
31774: b.eq 0x31788
31778: ldr w8, [sp, #40]      ; exit_signal
3177c: cbz w8, 0x31788
31780: mov x0, #0xffffffffffffffea ; -EINVAL
```

即这版 clone3 回移在参数拷贝环节就是坏的，glibc 永远拿不到可用的 clone3 语义。

## 修复策略

主线 4.19 无 `clone3`。KPM 在 `__arm64_sys_clone3` 入口用 `hook_wrap1` 跳过原函数并返回 `-ENOSYS`：

- glibc 2.34+ 立即回退 `clone(2)`，所有线程正常创建；
- Android bionic 17 的 `pthread_create` 使用 `__bionic_clone`（clone），仅显式 `clone3()` 调用方受影响，返回 ENOSYS 属 pre-5.3 内核标准行为；
- 无需重新编译/刷写内核，可随时 `disable`/`unload`。

## 已验证

- 加载前：`clone3(NULL,0)` → errno 22；加载后 → errno 38（ENOSYS）。
- `clone3ctl ctl status` 显示 `{"loaded":true,"enabled":1,"calls":0,"ret":"ENOSYS"}`。
- 内核日志：`clone3fix: init hook err=0`、`load_module_ex: [clone3fix] succeed`。
- 额外发现（供内核作者参考）：`copy_clone_args_from_user` 未实现真正的用户态拷贝，建议源码层让 `sys_clone3` 直接返回 `-ENOSYS`，或补全参数拷贝与校验。
