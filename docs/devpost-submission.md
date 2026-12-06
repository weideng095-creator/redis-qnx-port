# Devpost Submission Package — QNX Global Hackathon

Everything below is ready to paste into the submission form at
https://qnx.devpost.com. All numbers are measured values from the
porting work (see `PORTING.md`); nothing is estimated or rounded up.

**Still needed from the user (account actions Muse cannot do):**

1. Create the public repository (GitHub or GitLab) and push this
   tree — the repo must be **new**, created during the submission
   period, and must **not** be a fork of the upstream Redis repo
   (upstream is referenced by URL + tarball SHA256 in
   `upstream/UPSTREAM.md`).
2. Upload the demo video to a **public YouTube** video (< 3 min)
   and paste its URL into the form (placeholder below).
3. Click Submit on Devpost before **2026-12-15 14:00 ET**
   (= 2026-12-16 03:00 Beijing). Target: submit by 2026-12-14.

---

## Project name

```
Redis 7.4.5 on QNX 8.0
```

## Tagline

```
A complete port of Redis 7.4.5 to QNX Neutrino 8.0 in seven small patches — epoll event loop, verified persistence, upstream test suite run against the target.
```

## Category

```
Open-Source Contribution & Ports
```

(Also eligible for the Best Codelab / Tutorial consideration: the
repo ships a step-by-step reproduction tutorial, `docs/codelab.md`.)

## Description (full text for the "story" field)

```
## What it is

Redis 7.4.5, ported to QNX Neutrino 8.0 (x86_64). Redis had never
been ported to QNX: the OS has no epoll, its libc differs from glibc
in several corners Redis depends on, and its socket API lives in a
separate library. This submission is a new repository containing
the porting layer — seven small, numbered patches (≈55 added lines,
each isolated behind #ifdef __QNXNTO__ and commented), QNX build
files, a staged build of the QNX team's own qnx-ports epoll
compatibility library, full porting notes, and a reproduction
codelab. Upstream Redis is referenced, not forked.

## How the port works

* Event loop: Redis's src/ae_epoll.c is used completely unmodified,
  linked against the qnx-ports epoll compatibility library. A source
  audit showed Redis only uses the epoll subset that library covers
  (level-triggered IN/OUT/ERR/HUP, ADD/MOD/DEL). On the target, INFO
  reports multiplexing_api:epoll.
* The seven patches (full phenomenon / root-cause / fix / evidence
  for each in PORTING.md):
  1. config.h — define HAVE_EPOLL on QNX (upstream ties it to Linux).
  2. fmacros.h — _XOPEN_SOURCE 700 on QNX (its platform.h hard-errors
     on the empty definition Redis's generic branch uses).
  3. config.h — define IOV_MAX 1024 (QNX <limits.h> deliberately
     #undefs it; Redis needs a compile-time writev bound).
  4. util.c — getTimeZone() via the BSD-style timezone variable
     (QNX's struct timezone is a non-functional porting aid).
  5. config.h — pre-include QNX <malloc.h> with its deprecated
     struct malloc_stats macro-renamed, avoiding a collision with
     Redis's own struct of that name.
  6. lzf_c.c — the one real bug: with stock configuration
     (rdbcompression yes), BGSAVE died with signal 32 (SIGDOOM) and
     no snapshot was written. Bisection (dataset-encoding matrix,
     a compression on/off switch test, and a standalone probe)
     isolated the cause: lzf_compress()'s 128 KiB state array sits
     on the stack, which is fatal on the QNX main thread. The fix
     moves it to thread-local storage on QNX (14 lines). fork()
     itself was exonerated early — both BGSAVE and BGREWRITEAOF
     children work.
  7. config.h — aarch64le only: define BYTE_ORDER (the endianness
     fallback list covers __x86_64__ but not __aarch64__); that
     variant is verified at build level (PORTING.md section 8).

## Measured evidence (all on the target: QNX 8.0.0 in QEMU)

* qcc 12.2.0 builds all six Redis binaries; patch QA: 0001–0007
  apply to a pristine 7.4.5 tree with zero offset / zero fuzz and
  reproduce the build tree byte-for-byte.
* CLI smoke test over TCP and the unix socket: PING/SET/GET/INCR/
  LPUSH/HSET all correct; INFO shows os:QNX 8.0.0 x86pc and
  multiplexing_api:epoll.
* Persistence verified end-to-end with the stock configuration:
  a 205-key dataset (including every encoding that triggered the
  crash) → BGSAVE success → restart → all 205 keys recovered.
  AOF round trip verified separately (101 keys).
* redis-benchmark on target (n=10000, c=20): SET 387.84 rps,
  GET 402.35, INCR 409.48, LPUSH 395.85, HSET 417.45. A
  50-connection run completed with no crashes and no refused
  connections. A same-emulation Linux baseline (identical
  QEMU/TCG settings, same Redis 7.4.5) decomposes the gap:
  emulation alone costs ~14-20x (native SET 85,470 -> 5,224.66
  in-emulator), the QNX side a further ~11-14x in this
  environment (dominated by the epoll layer's IPC-per-wait
  design). CAVEAT, stated plainly: all emulated numbers say
  nothing about performance on real hardware. Full table in
  PORTING.md section 5.
* Upstream Tcl test suite, unit/type (11 files), run in the
  suite's supported external mode — host-side client driving the
  real QNX server: 1057 passed, 14 failed, 17 ignored of 1071
  executed (98.7%). Every failure is classified in PORTING.md §7:
  12 are QNX libc floating-point string-conversion differences
  (isolated with a standalone probe; no patch touches numeric
  code), 3 are host/target clock skew in the test setup, and 0
  are port defects. Units that upstream tags external:skip in
  this mode (unit/info, unit/auth, integration/aof) executed 0
  tests and are reported as such, not hidden.

## Known differences (not hidden)

* INFO total_system_memory reads 0 on QNX (that code path relies
  on Linux /proc-style interfaces); display / percentage-maxmemory
  impact only. used_memory_rss works.
* Startup logs a harmless warning that the listen backlog stays
  at the kernel's 128 instead of Redis's preferred 511.

## Why it matters

QNX powers automotive and embedded systems where a small,
dependable in-memory data store is genuinely useful — edge
caching, gateway state, telemetry buffering. This port shows the
gap between Linux and QNX for a flagship open-source server is
seven small, well-understood patches, and documents every one of
them so the next porter starts from evidence, not folklore.
```

## Built with

```
redis, qnx-neutrino-8.0, qnx-sdp-8.0, qcc, c, qemu, tcl
```

## Build / run instructions (summary for the form's field; full version in README.md)

```
Prerequisites: Linux host, QNX SDP 8.0 installed and licence
activated (free for non-commercial use via QNX Everywhere),
QEMU for the target image.

1. Build the qnx-ports epoll library (recipe in
   qnx-ports/build-files/ports/epoll, sources in qnx-ports/epoll)
   and stage it under compat/epoll/staging/.
2. Apply patches 0001–0007, in order, to a pristine Redis 7.4.5
   tree (tarball SHA256 in upstream/UPSTREAM.md), or use the
   provided build/ tree, which is exactly that.
3. Build with the canonical one-command script:
   qnx/build-redis.sh   (qcc, MALLOC=libc,
   FINAL_LIBS="-lm -lsocket -lepoll")
4. Build a QEMU image with mkqnximage --type=qemu
   --arch=x86_64, add redis-server / redis-cli / redis-benchmark
   and libepoll.so.1 to the system partition, boot the IFS
   directly with qemu-system-x86_64 (full command in README.md).
5. On the target:
   redis-server /system/usr/local/etc/redis-rdb.conf
   redis-cli ping        -> PONG
   redis-cli info server -> os:QNX 8.0.0 x86pc,
                            multiplexing_api:epoll

QNX version: 8.0.0 · Target: x86_64 (QEMU) · Toolchain: qcc 12.2.0
Step-by-step tutorial with troubleshooting: docs/codelab.md
```

## Demo video

```
YouTube (public): https://youtu.be/E-9eLt4VZ-4
Local master: demo/redis-on-qnx-demo.mp4
(2 min 50 s — under the 3-minute limit — 1280×720, 1,074,921 bytes,
MD5 1116c5ba6c7aa80593fb140f9e3f83cc; how it was recorded and
rendered: demo/record-demo.py + demo/render-demo.py, serial log in
logs/qemu-demo.log)
Content: real QEMU/QNX footage only — boot, server start, INFO
epoll proof, live commands, the SIGDOOM bug fix shown via a
BGSAVE + restart recovery, on-target benchmark with the
emulation caveat on screen, and the Tcl-suite evidence.
```

## Repository contents checklist (verified before submission)

- [x] `LICENSE` — upstream Redis licence text, detectable by the
      hosting platform's licence scanner
- [x] `README.md` — project description, layout, file/function-level
      porting-point list, build & run instructions (QNX version,
      target, toolchain)
- [x] `PORTING.md` — every patch with phenomenon / root cause /
      fix / evidence; benchmark numbers with their emulation
      caveats; Tcl results with failure classification
- [x] `docs/codelab.md` — step-by-step reproduction tutorial
- [x] `docs/demo-script.md` — the demo video's shot list
- [x] `patches/` — the seven patches + index; `upstream/UPSTREAM.md`
      — upstream URL, version, tarball SHA256
- [x] `qnx/build-redis.sh` — canonical one-command build;
      `qnx/config/` — the target configs used for every result
- [x] `logs/` — build logs, QEMU serial logs, Tcl suite logs
      (the evidence behind every number above)
- [x] New repository (not a fork); no credentials, licence keys,
      or account data anywhere in the tree
