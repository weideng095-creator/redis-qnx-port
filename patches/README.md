# 补丁序列

每处 QNX 相关改动保存为一个编号补丁，补丁内必须有注释说明「为什么 QNX 需要这样改」，并与 `PORTING.md` 对应章节双向引用。

| 编号 | 文件 | 一句话说明 | 状态 |
|---|---|---|---|
| 0001 | `src/config.h` | QNX 目标下定义 HAVE_EPOLL（现被 `__linux__` 锁死），接入 qnx-ports epoll 兼容层 | ✅ 已落（2026-12-06，见简报续报四；`patches/0001-config-h-qnx-epoll.patch`） |
| 0002 | `src/fmacros.h` | QNX 下 `_XOPEN_SOURCE` 被定义为空值，触发 QNX `<sys/platform.h>` 的 #error；改为与 Linux 同路定义 700 | ✅ 已落（2026-12-06，首编顺手修复；`patches/0002-fmacros-h-qnx-xopen-source.patch`） |
| 0003 | `src/config.h` | QNX `<limits.h>` 主动 `#undef IOV_MAX`（仅 sysconf 可得）；在 QNX 下按 Linux 同值 1024 补定义（Redis 仅用作 writev 批量上限） | ✅ 已落（2026-12-06，首编第二轮顺手修复；`patches/0003-config-h-qnx-iov-max.patch`） |
| 0004 | `src/util.c` | QNX 无可用 `struct timezone`（头文件仅 __EXT_QNX 下作移植辅助暴露且 gettimeofday 不填充）；getTimeZone 的 QNX 分支改走 `<time.h>` 的 `timezone` 变量 | ✅ 已落（2026-12-06，首编第二轮顺手修复；`patches/0004-util-c-qnx-timezone.patch`） |
| 0005 | `src/config.h` | QNX `<malloc.h>` 的废弃 `struct malloc_stats` 与 Redis server.h 同名结构冲突；在 config.h 中以改名宏预包含 `<malloc.h>`，把系统定义改名为 `__qnx_deprecated_malloc_stats` | ✅ 已落（2026-12-06，首编第三轮顺手修复；`patches/0005-config-h-qnx-malloc-stats.patch`） |
| 0006 | `src/lzf_c.c` | LZF 压缩状态 `htab` 为 128 KiB 栈数组，Redis 在主线程调用 `lzf_compress()` 时在 QNX 上使保存进程被 SIGDOOM 杀死；QNX 下改用 `static __thread` 线程本地存储，移出栈外 | ✅ 已落（2026-12-06，持久化故障定位后修复；`patches/0006-lzf-c-qnx-state-off-stack.patch`） |
| 0007 | `src/config.h` | aarch64le 构建时 `BYTE_ORDER` 未定义（回退架构清单含 `__x86_64__` 不含 `__aarch64__`，QNX 头文件亦不定义）；QNX+`__aarch64__` 下补定义 LITTLE_ENDIAN/BIG_ENDIAN/BYTE_ORDER（小端）。x86_64 不受影响 | ✅ 已落（2026-12-06，aarch64le 构建验证时新增；`patches/0007-config-h-qnx-aarch64-byte-order.patch`；补丁 QA：0001–0007 顺序应用零偏移、四文件逐字节一致） |
