# Porting Redis 7.4.5 to QNX 8.0 — Porting Notes

This document records every change made to bring Redis 7.4.5 up on
QNX Neutrino 8.0 (x86_64, QEMU target), why each change was needed, and
the evidence that it works. The guiding rule of this port: **touch
upstream code as little as possible, isolate every QNX difference
behind `#ifdef __QNXNTO__`, and explain each change in the patch
itself.** The complete port is seven numbered patches in `patches/`
(roughly 55 added lines in total), plus build-system settings — no
changes to Redis's command, event-loop, or persistence logic. The
first six patches are the x86_64 port (§2); the seventh is an
aarch64le-only build fix (§8).

Environment used for all measurements below:

| Item | Value |
|---|---|
| OS | QNX Neutrino 8.0.0, x86_64 (`x86pc`) |
| SDK | QNX SDP 8.0 (baseline `com.qnx.qnx800 8.0.0.00141T202311271501L`), Education / non-commercial licence |
| Compiler | qcc 12.2.0 (`gcc_ntox86_64`) |
| Emulator | QEMU 8.2.2, TCG software emulation (no KVM), 1 GiB RAM, 2 vCPUs |
| Upstream | Redis 7.4.5 release tarball, SHA256 `00bb280528f5d7934bec8ab309b8125088c209131e10609cb1563b91365633bb` |

---

## 1. The epoll problem, and the qnx-ports compatibility library

### Phenomenon

Redis's event loop needs an `epoll`-class backend for production use.
QNX has no native epoll; without one, `src/config.h` falls back to
`select()`, which caps the server at `FD_SETSIZE` descriptors and is
not a credible port.

### What we used

The QNX team's own `qnx-ports` project ships an epoll compatibility
library (`qnx-ports/epoll`, recipe in `qnx-ports/build-files/ports/epoll`).
We build it unmodified for x86_64 (and aarch64le) and link Redis
against it. Redis's `src/ae_epoll.c` is used **without a single line
changed**: a source audit showed it only uses `EPOLLIN`, `EPOLLOUT`,
`EPOLLERR`, `EPOLLHUP` and the `ADD`/`MOD`/`DEL` operations, all of
which the compatibility library covers.

### Architecture of the compatibility library (source-verified)

* It is a client library plus a QNX resource-manager (resmgr)
  component. The resmgr is **not** a separate process to deploy: it
  runs as a thread inside the first process that uses the library,
  started lazily by `epoll_server_info_acquire()` →
  `_epoll_resmgr_start()` on first use. Deployment therefore means
  "link `libepoll`", nothing more.
* `epoll_ctl()` / `epoll_wait()` are implemented as `MsgSend` IPC to
  that in-process manager thread. Every event wait therefore costs an
  intra-process IPC round trip instead of a syscall — cheap compared
  to a process switch, but not free; see the benchmark caveats in §5.
* Coverage: `epoll_create`, `epoll_create1`, `epoll_ctl`
  (ADD/DEL/MOD), `epoll_wait`, event bits IN/OUT/PRI/ERR/HUP and
  friends. **Not provided:** `EPOLLET` (edge-triggered),
  `EPOLLONESHOT`, `EPOLLRDHUP`, `epoll_pwait`. Redis's backend is
  level-triggered and uses none of the missing pieces, so this subset
  is sufficient — verified by grep over `src/ae_epoll.c` (zero hits
  for the missing constants) and by the running server reporting
  `multiplexing_api:epoll` in INFO.

### Build products (measured)

`libepoll.a` 20,316 B · `libepoll.so.1` 24,304 B · `libepollS.a`
20,468 B · header `sys/epoll.h` 2,532 B, staged under
`compat/epoll/staging/`. The library's own header emits one
non-prototype-declaration warning at `sys/epoll.h:75` when compiled
with Redis's flags; that is an upstream-header issue, recorded here,
not patched by us.

---

## 2. The six patches (the x86_64 port)

Each patch is stored in `patches/` with its rationale in the patch
comment, and applies to the pristine 7.4.5 tree with zero offset and
zero fuzz (verified: applying the series in order to a clean tree
reproduces the build tree byte-for-byte for every touched file).

### 0001 — `src/config.h`: enable the epoll backend on QNX

* **Phenomenon:** `HAVE_EPOLL` is only defined under
  `#ifdef __linux__`, so a QNX build silently selects the `select()`
  backend.
* **Root cause:** upstream assumes epoll ⇔ Linux.
* **Fix:** define `HAVE_EPOLL` when `__QNXNTO__` is defined; the build
  adds the compatibility library's include path and links `libepoll`.
* **Evidence:** INFO on the target reports
  `multiplexing_api:epoll` (serial log `logs/qemu-redis-boot-2.log`).

### 0002 — `src/fmacros.h`: `_XOPEN_SOURCE` must not be empty on QNX

* **Phenomenon:** first qcc compile round fails immediately:
  QNX's `<sys/platform.h>` raises `#error` because Redis's generic
  branch defines `_XOPEN_SOURCE` to an empty value.
* **Root cause:** QNX explicitly rejects an empty `_XOPEN_SOURCE`;
  it supports `_XOPEN_SOURCE 700`.
* **Fix:** route `__QNXNTO__` through the same branch as Linux /
  OpenBSD (`_XOPEN_SOURCE 700`).
* **Evidence:** compile round 2 proceeds past every translation unit
  that died in round 1 (`logs/redis-qcc-build-1.log`,
  `logs/redis-qcc-build-2.log`).

### 0003 — `src/config.h`: define `IOV_MAX` on QNX

* **Phenomenon:** compile errors where Redis uses `IOV_MAX` as the
  `writev` batching bound.
* **Root cause:** QNX's `<limits.h>` deliberately `#undef`s
  `IOV_MAX`; the limit is only available at runtime via
  `sysconf(_SC_IOV_MAX)`.
* **Fix:** on QNX, include `<limits.h>` first (so its `#undef` cannot
  clobber us afterwards) and define `IOV_MAX 1024`, the same value as
  on Linux. Redis uses it purely as an upper bound for batching, so a
  compile-time constant is semantically safe.
* **Evidence:** build proceeds; no `writev`-limit anomalies observed
  in the smoke, persistence, or 50-connection runs.

### 0004 — `src/util.c`: `getTimeZone()` on QNX

* **Phenomenon:** `struct timezone` is unusable on QNX: its
  `<sys/time.h>` exposes the struct only under `__EXT_QNX` as a
  porting aid, and QNX `gettimeofday()` does not fill it, so the
  generic branch of `getTimeZone()` cannot work.
* **Fix:** route `__QNXNTO__` through the Linux/Solaris branch, which
  returns the BSD-style `timezone` variable that QNX provides in
  `<time.h>` with the same semantics.
* **Evidence:** build proceeds; timezone-dependent behaviour
  (e.g. log timestamps) is correct on target.

### 0005 — `src/config.h`: disambiguate `struct malloc_stats`

* **Phenomenon:** name collision: QNX's `<malloc.h>` (pulled in by
  `<stdlib.h>`) defines a deprecated `struct malloc_stats` whose
  fields have nothing in common with Redis's own
  `struct malloc_stats` in `server.h`.
* **Fix:** `config.h` is included by `server.h` before `<stdlib.h>`,
  so on QNX we pre-include `<malloc.h>` there with the system struct
  macro-renamed to `__qnx_deprecated_malloc_stats`; the header's
  include guard then preserves the renamed definition and leaves the
  plain name to Redis.
* **Evidence:** build round 4 passes the previously colliding
  translation units (`logs/redis-qcc-build-3.log`,
  `logs/redis-qcc-build-4.log`).

### 0006 — `src/lzf_c.c`: keep the LZF state off the stack (the SIGDOOM bug)

This was the one real runtime bug of the port; it is documented in
full because it is also the most instructive.

* **Phenomenon:** with a stock configuration (`rdbcompression yes`,
  the upstream default), `BGSAVE` over a mixed dataset died: the
  parent reported `Background saving terminated by signal 32`, no
  `dump.rdb` was written, and a restart recovered 0 keys. Signal 32
  on QNX is **SIGDOOM** ("target thread unable to process signal",
  `<signal.h>`). AOF persistence and small datasets worked.
* **Bisection:** 20 keys and 200 plain strings saved fine → not data
  volume. A listpack-encoded **hash** (24-byte serialised form)
  triggered it; the same hash in hashtable encoding saved fine; a
  listpack **set** (20 bytes) survived; a listpack **zset** (26
  bytes) killed even the *parent* process when `DEBUG OBJECT` walked
  the `rdbSaveObject` length-counting path — no fork involved, which
  cleared fork() of suspicion early.
* **Root cause:** `rdbSaveRawString()` calls `lzf_compress()` only
  when compression is on **and** the raw string is longer than
  20 bytes — matching the survival pattern exactly (20 B set lived,
  24 B hash and 26 B zset died). A single 100-character string value
  reproduced the kill; `CONFIG SET rdbcompression no` made every
  triggering object save successfully, and turning it back on
  reproduced the death — switch-level causality. A standalone probe
  (`tests/lzf_probe.c`) calling the same `lzf_compress()` on a
  100-byte input died on the QNX **main thread** (shell exit 139,
  memory fault), also died when built with the state table forcibly
  pre-initialised (ruling out the "uninitialised state" theory), and
  **succeeded from a pthread with an explicitly sized stack**
  (256 KiB and 8 MiB both fine). Conclusion, within what the evidence
  supports: `lzf_compress()`'s 128 KiB on-stack state array
  (`LZF_STATE htab`) is the fatal point in the QNX main-thread stack
  environment. The precise kernel-level mechanism (lazy stack
  growth / sparse touching) was not pinned down further, and we do
  not claim it.
* **Fix:** on QNX only, declare the state `static __thread` —
  thread-local storage instead of a stack array. TLS storage is
  zero-initialised, and the LZF algorithm tolerates stale entries
  because its offset-window check gates every dereference of a state
  entry, so semantics are unchanged.
* **Evidence:** the patched probe survives on the main thread and
  returns 9, identical to the pthread result. Full-system re-test
  with the **stock** configuration (compression on): 205 keys
  (200 strings, a list, a listpack hash, a set, a listpack zset, one
  100-character string) → `BGSAVE` "terminated with success",
  `dump.rdb` 3,815 B → restart → `DBSIZE` 205 with every sampled
  value correct (`logs/qemu-round5l.log`). The earlier workaround
  (shipping with `rdbcompression no`) is obsolete.

---

## 3. Build-system differences (no source changes)

* **Allocator:** `MALLOC=libc`. jemalloc is not ported to QNX; the
  libc allocator is used instead.
* **Link line:** Redis's Makefile would pick the Linux set
  (`-ldl -pthread -lrt`). QNX has no `libdl`/`librt` (those APIs live
  in libc), its socket API is in the separate `libsocket` (io-sock),
  and the epoll backend needs the compatibility library, so the
  canonical build (`qnx/build-redis.sh`) uses
  `FINAL_LIBS="-lm -lsocket -lepoll"`. The first link attempt failed
  on 17 unresolved symbols with this single root cause; with
  `libsocket` added, all six binaries (`redis-server`, `redis-cli`,
  `redis-benchmark`, `redis-sentinel`, `redis-check-rdb`,
  `redis-check-aof`) link cleanly.
* **Bundled dependencies** (hiredis, lua, linenoise, hdr_histogram,
  fpconv) compiled for QNX with **zero patches**.
* The resulting `redis-server` is an 11,042,688-byte QNX x86-64 ELF
  linked against `libepoll.so.1`.

## 4. Known differences and non-issues

* **`total_system_memory:0` in INFO.** Redis obtains total memory
  from Linux `/proc/meminfo` / `sysinfo`-style interfaces; QNX has
  no equivalent implementation behind that code path, so the field
  reads 0. Impact is limited to the INFO display and to
  percentage-based `maxmemory` configurations; nothing else uses it.
  Recorded as a known difference, deliberately not patched in this
  round. In contrast, `used_memory_rss` **does** return a sane value
  on QNX (measured 1,205,102 and 1,297,493 in two runs, same order of
  magnitude as `used_memory`) via the allocator-statistics path.
* **SOMAXCONN warning.** At startup Redis logs that it cannot raise
  the listen backlog to its preferred 511 because the kernel value
  is 128. Runtime warning only; no patch needed, no connection
  refusals observed at 50 concurrent connections.
* **The `Memory fault (core dumped)` line after sshd starts is a
  stock-image artefact.** It appears in the boot segment of the
  demo video right after `Starting sshd`: the pre-built QNX QEMU
  image's sshd crashes the same way in every boot log we captured,
  including the earliest pre-port ones (`logs/qemu-redis-boot.log`,
  lines 17–18). It is unrelated to Redis and to this port; nothing
  in the image depends on that sshd.
* **fork() is fine on QNX.** Both `BGSAVE` and `BGREWRITEAOF`
  children fork and run correctly; the persistence failure that
  initially looked like a fork problem was the LZF stack issue
  (patch 0006). AOF evidence: 101 keys written with
  `appendonly yes`, `BGREWRITEAOF` produced a 1,804-byte base RDB
  plus manifest, and after restart the log reported
  `DB loaded from append only file: 0.025 seconds` with all 101 keys
  recovered.

## 5. Benchmarks — read the caveats first

`redis-benchmark`, n=10000, c=20, server and benchmark client both
in-guest on loopback in every column:

| Test | QNX 8.0 in QEMU/TCG (rps) | Linux in the *same* QEMU/TCG (rps) | Linux native, same host (rps) |
|---|---|---|---|
| SET | 387.84 | 5,224.66 | 85,470 |
| GET | 402.35 | 4,752.85 | 92,593 |
| INCR | 409.48 | 5,047.96 | 91,743 |
| LPUSH | 395.85 | 4,466.28 | 85,470 |
| HSET | 417.45 | 4,906.77 | 68,493 |

The middle column exists because the first version of this table
compared an *emulated* QNX against a *native* Linux, which invites
the misreading that the ~200× gap is the port's fault. The Linux
guest was run under the identical emulator settings as the QNX
target (QEMU 8.2.2, `-machine accel=tcg -cpu max -m 1024 -smp 2`),
with Redis 7.4.5 built natively from the same upstream tarball
(`MALLOC=libc`) on an Ubuntu 24.04 kernel (6.8.0-155-generic,
busybox initramfs; raw capture `logs/linux-qemu-benchmark.log`).
The three columns decompose the gap:

* **Emulation alone costs ~14–20×.** Native Linux → Linux in the
  same emulator: SET 85,470 → 5,224.66 (16×), GET 92,593 → 4,752.85
  (19×), HSET 68,493 → 4,906.77 (14×). This is the price of TCG
  software emulation and applies to any guest OS.
* **The QNX side costs a further ~11–14× in this environment.**
  Linux-in-emulator → QNX-in-emulator: SET 5,224.66 → 387.84
  (13×), GET 4,752.85 → 402.35 (12×), HSET 4,906.77 → 417.45 (12×).
  The dominant identified contributor is architectural: every
  `epoll_wait` in this port is an intra-process IPC round trip to
  the compatibility library's manager thread (under load, LPUSH
  latency averaged ≈25.6 ms, p50 18.8 ms, in this emulated
  environment), and QNX's IPC-centric microkernel design is itself
  more expensive to emulate than Linux's monolithic syscalls. This
  setup cannot separate those two further, and we do not pretend
  otherwise.

**Caveats (part of the result, not fine print):** all emulated
numbers say nothing about QNX — or Linux — on real hardware; they
are a same-environment comparison only. A 50-connection run against
the QNX target (SET 376.24 rps / GET 401.70 rps, n=10000) completed
with no crashes and no refused connections.

## 6. Test evidence summary

* CLI smoke test on target, over both TCP and the unix socket:
  PING/SET/GET/INCR/LPUSH/HSET all correct; INFO shows
  `os:QNX 8.0.0 x86pc` and `multiplexing_api:epoll`.
* Persistence: RDB and AOF round trips verified end-to-end (§2,
  patch 0006; §4).
* Upstream Tcl test suite, subset on target: see §7.

## 7. Upstream Tcl test suite (subset)

### How it was run

The QNX image contains no `tclsh`, so the suite was **not** run
inside the guest. Instead it ran on the Linux host in the suite's
supported external mode — `./runtest --host 127.0.0.1 --port 7379` —
driving the real QNX target server over QEMU user networking
(`hostfwd` to guest port 6379). The test client logic therefore ran
on the host; **every command under test executed on the QNX
target**. The target server used `qnx/config/redis-tcl.conf`
(`enable-debug-command yes`, persistence off). Cross-compiling Tcl
into the image was evaluated and rejected for this round: it is a
large extra port, and several units are skipped by upstream in
external mode regardless (see below), which caps what either route
could prove. Logs: `logs/tcl-unit-type.log`,
`logs/tcl-unit-type-2.log`, `logs/tcl-unit-auth-other.log`,
`logs/tcl-unit-info.log`, `logs/tcl-integration-aof.log`.

### Results (measured counts, per file)

`unit/type` — all 11 files attempted:

| File | Passed | Failed | Ignored | Notes |
|---|---|---|---|---|
| incr | 31 | 2 | 0 | failures: §7.1 family A |
| string | 78 | 3 | 0 | failures: §7.1 family B |
| hash | 73 | 2 | 0 | failures: family A |
| set | 118 | 0 | 1 | +1 test skipped by us, §7.2 |
| list | 285 | 0 | 9 | ignores: large-memory tests |
| list-2 | 2 | 0 | 0 | |
| list-3 | 11 | 0 | 0 | |
| zset | 315 | 7 | 0 | failures: family A |
| stream | 82 | 0 | 0 | |
| stream-cgroups | 62 | 0 | 4 | ignores: external-mode blocks |
| hash-field-expire | 0 | 0 | 3 blocks | whole file `external:skip` |
| **Total** | **1057** | **14** | **17** | 1071 executed, 98.7% passed |

Other units attempted:

| Unit | Passed | Failed | Ignored | Notes |
|---|---|---|---|---|
| unit/info | 0 | 0 | 3 blocks | **entire unit tagged `external:skip` upstream — 0 tests executed** |
| unit/auth | 0 | 0 | 3 blocks | same — 0 tests executed |
| unit/other | 24 | 1 | 5 blocks | failure: family A (AOF digest) |
| integration/aof | 0 | 0 | 1 block | whole file tagged `external:skip` — 0 tests executed |

We report the zero-execution units explicitly rather than omitting
them: in external mode they prove nothing, and we do not claim
otherwise. (AOF behaviour itself is covered by the direct target
verification in §4.)

### 7.1 Failure classification — no failure implicates the port

**Family A — QNX libc floating-point string conversion (12 of 15
failures).** INCRBYFLOAT ×2, HINCRBYFLOAT ×2, ZSCORE ×2, ZMSCORE ×2,
ZSCORE-after-DEBUG-RELOAD ×2, "zset score double range" ×1
(unit/type), and "Same dataset digest if saving/reloading as AOF?"
(unit/other). All are last-digit / boundary-value disagreements in
decimal↔binary conversion, in code paths that use the platform libc
(`strtod`/`strtold` for parsing, `snprintf("%.17Lf")` for long
double replies). None of the patches touches numeric parsing,
formatting, listpack, or the bundled fpconv code. A standalone probe
(`tests/ldtest.c`, same source compiled for glibc and for QNX, run
on both) isolates the deviation:

* QNX renders the exactly representable long double
  17179869184 + 1.5 — computed from literals, no parsing involved —
  as `17179869185.499999999999` under `%.17Lf`; glibc renders
  `17179869185.5`. This is digit-for-digit the INCRBYFLOAT failure
  string, so that family is a **printf-format-side** libc
  deviation.
* ZSCORE replies are produced by Redis's bundled fpconv (not libc),
  so their 1-ulp differences must enter on the **parse side**:
  QNX `strtod` lands one ulp away from glibc on some decimal
  inputs, and the AOF-digest failure is the same effect through a
  text round trip (AOF stores fpconv strings; reload re-parses with
  `strtod`; the dataset digest then differs in the last bit, while
  the binary RDB round trip of the same dataset passes).
* The DBL_MAX boundary case (server stored/replied `inf` where
  glibc yields DBL_MAX) belongs to this same score round-trip
  family, but we did **not** isolate its exact sub-step: the probe
  shows QNX `strtod`/`strtold` of the test's 309-digit decimal
  string return DBL_MAX correctly in isolation. We record it as
  unisolated rather than guess.

**Family B — host/target clock skew in the test setup (3 of 15).**
GETEX PXAT, SET EXAT, SET PXAT (unit/type/string): the tests compute
absolute expiry timestamps on the *host* clock and assert the
resulting TTL is at most the requested span; the target returned
TTLs longer than requested by +0.78 s to +1 s — impossible unless
the target clock lags the host clock. Measured directly: the guest
`TIME` reply trailed the host clock by ~0.2–1 s, varying with TCG
emulation load. A test-harness environment artefact, not server
misbehaviour.

**Ignores** are upstream's own doing: blocks tagged
`external:skip` (they need to spawn/restart their own server), and
"large memory flag not provided" tests (they need `--large-memory`
and >4 GiB datasets; this guest has 1 GiB).

### 7.2 The one test we skipped on purpose, and an incident worth recording

* `SRANDMEMBER with a dict containing long chain` (unit/type/set)
  was skipped via `--skiptest`: it must kill the server's BGSAVE
  child by PID, and external mode has no server PID. Harness
  limitation, declared here rather than silently dropped.
* First-run incident, recorded for honesty: the first `unit/type`
  run reached that same area of set.tcl through a different test
  path and died with a harness exception (`key "pid" not known in
  dictionary`). Because the exception escaped the harness's
  config-restore step, a test-only setting
  (`rdb-key-save-delay 2147483647`, ~36 minutes of artificial delay
  per saved key) was left active on the shared target server and
  made a later `DEBUG RELOAD` appear to hang. After restarting the
  guest (verified `rdb-key-save-delay 0`), the identical
  `DEBUG RELOAD` test passed in 2,824 ms. The contamination was in
  our test setup, not in the port; the per-file counts above use
  the clean re-run for set.tcl.

## 8. aarch64le — build-level verification (patch 0007)

The x86_64 target is the port's primary target; this section records
how far the aarch64le variant gets, and exactly where it stops.

* **One extra patch was needed.** The first aarch64le cross-build
  (`qcc -Vgcc_ntoaarch64le`, same canonical flags, epoll library's
  aarch64le staging) failed in `src/config.h` with
  `#error "Undefined or invalid BYTE_ORDER"`: the endianness
  fallback block's architecture list covers `__i386__`/`__x86_64__`
  but not `__aarch64__`, and QNX's headers do not define `BYTE_ORDER`
  either (the compiler provides only the double-underscore
  `__BYTE_ORDER__`, which that block does not consult). The x86_64
  build never hit this because `__x86_64__` is in the list.
  **Patch 0007** (`src/config.h`, `__QNXNTO__ && __aarch64__` only)
  defines `LITTLE_ENDIAN`/`BIG_ENDIAN`/`BYTE_ORDER` for QNX
  aarch64le. Patch QA re-run for the full series: 0001–0007 apply
  to a pristine 7.4.5 tree with zero offset / zero fuzz, and every
  touched file reproduces the build tree byte-for-byte.
* **Build result (measured):** with 0007, all six binaries compile
  and link for aarch64le; `redis-server` is an 11,140,576-byte ARM
  aarch64 QNX ELF (`logs/redis-qcc-aarch64-build.log`).
* **Runtime smoke: not run, and why.** Building an aarch64 QEMU
  image with `mkqnximage --arch=aarch64le --type=qemu` fails in
  this SDP installation at the IFS stage: `Host file
  'startup-qemu-virt' not available`. The installed SDP (Education
  seat) ships no aarch64le boot startup binaries at all — only
  x86_64 `startup-x86`/`startup-apic` are present under
  `target/qnx/*/boot/sys/` — so no bootable aarch64 image can be
  produced here. The aarch64le variant is therefore verified at
  **build level only**; we do not claim it runs. On an SDP
  installation that includes the aarch64 QEMU BSP, the remaining
  step is the same image recipe as x86_64 with the aarch64le
  binaries and staging paths swapped in.
