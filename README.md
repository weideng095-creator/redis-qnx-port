# Redis 7.4.5 on QNX 8.0

A port of **Redis 7.4.5** to **QNX Neutrino 8.0** (x86_64), built for
the *Open-Source Contribution & Ports* category of the QNX Global
Hackathon. The port consists of **seven small patches** (roughly 55
added lines, each isolated behind `#ifdef __QNXNTO__` and commented)
plus build settings. The first six are the x86_64 port; the seventh
is an aarch64le-only build fix (that variant is verified at build
level, see `PORTING.md` §8). Redis's command, event-loop and persistence
logic is unchanged; its epoll event backend runs on the QNX team's
own `qnx-ports` epoll compatibility library.

**Status (all measured on the target, QEMU/QNX 8.0.0):**

* Builds cleanly with qcc 12.2.0; all six Redis binaries link.
* Server starts on QNX and serves commands over TCP and unix socket;
  INFO reports `os:QNX 8.0.0 x86pc`, `multiplexing_api:epoll`.
* Persistence verified end-to-end: RDB (with the upstream-default
  `rdbcompression yes`) and AOF round trips recover all data —
  including the fix for a QNX-specific crash in the RDB save path
  (patch 0006, see `PORTING.md`).
* `redis-benchmark` and a 50-connection run complete on target.
  `PORTING.md` §5 now also carries a same-emulation Linux baseline
  (Linux under the *identical* QEMU/TCG settings), which separates
  the cost of emulation (~14–20×) from the QNX-side cost (~11–14×
  in this environment).
* A subset of Redis's own Tcl test suite is run against the target
  server (counts in `PORTING.md` §7).
* aarch64le: all six binaries cross-compile and link (patch 0007);
  runtime smoke was not possible with this SDP installation, which
  ships no aarch64le boot startup — stated plainly in
  `PORTING.md` §8.

Demo video: see `demo/README.md`. Step-by-step tutorial:
`docs/codelab.md`.

## Repository layout

This repository is the publish tree of the port. It intentionally
does **not** contain the Redis sources: upstream is referenced by
URL and checksum (`upstream/UPSTREAM.md`) and the patches are the
normative form of the port.

```
README.md               this file
PORTING.md              full porting notes: every change, root cause, evidence
LICENSE                 GNU AGPL v3 — this port's licence (see Licence)
upstream/UPSTREAM.md    upstream URL, version 7.4.5, tarball SHA256
upstream/LICENSE.upstream  Redis's upstream licence texts (RSALv2 / SSPLv1 / AGPLv3)
patches/                the seven numbered patches + patch index (README.md)
compat/epoll/           build recipe of the qnx-ports epoll library
                        (copied from qnx-ports/build-files) + SOURCE.md
                        provenance note; library sources are QNX's and
                        are fetched from QNX's repositories, not vendored
qnx/build-redis.sh      canonical one-command build (see below)
qnx/config/             server configs used on the target (smoke / RDB / AOF / Tcl tests)
qnx/image/snippets/     mkqnximage local snippets used to build the QEMU
                        target image (system/post-start file lists)
tests/                  diagnostic probe sources (LZF stack investigation,
                        floating-point probe)
logs/                   the evidence logs themselves (build output,
                        QEMU serial captures, Tcl suite logs) plus
                        README.md, an index of which log backs each
                        quoted figure
demo/README.md          demo video placeholder (link added on publish)
docs/                   codelab tutorial, demo video script, and
                        images/ (demo-video stills + architecture
                        diagram for the project page)
```

Patch QA: 0001–0007 apply to a clean upstream tree with zero offset
and zero fuzz, and reproduce the author's build tree byte-for-byte
for every touched file.

## Reproduce from scratch

### Prerequisites

* Linux host with QNX SDP 8.0 installed and a licence activated
  (free for non-commercial use via QNX Everywhere / myQNX). Default
  install path assumed: `~/qnx800`.
* QEMU (`qemu-system-x86_64` 8.2.2 used here) for the target image.

### 1. Get and verify the upstream sources

```sh
curl -O https://download.redis.io/releases/redis-7.4.5.tar.gz
# expected SHA256 (see upstream/UPSTREAM.md):
# 00bb280528f5d7934bec8ab309b8125088c209131e10609cb1563b91365633bb
sha256sum redis-7.4.5.tar.gz
mkdir -p build && tar -xzf redis-7.4.5.tar.gz -C build
```

(Upstream is also at https://github.com/redis/redis — do not fork
it; this port is patch-based.)

### 2. Apply the patches, in order

```sh
cd build/redis-7.4.5
for p in ../../patches/000*.patch; do patch -p1 < "$p"; done
cd ../..
```

### 3. Build the epoll compatibility library

Clone `qnx-ports/build-files` and `qnx-ports/epoll` side by side
(the recipe in `compat/epoll/` is a copy of
`build-files/ports/epoll`, see `compat/epoll/SOURCE.md`), then:

```sh
source ~/qnx800/qnxsdp-env.sh
make -C <build-files>/ports/epoll install \
     QNX_PROJECT_ROOT=<epoll-src>/ \
     INSTALL_ROOT_nto=$PWD/compat/epoll/staging USE_INSTALL_ROOT=true
```

### 4. Build Redis

```sh
cd build/redis-7.4.5
../../qnx/build-redis.sh    # canonical invocation: qcc, MALLOC=libc,
                            # FINAL_LIBS="-lm -lsocket -lepoll"
```

`qnx/build-redis.sh` is the exact command used for all results in
this repository; it documents its own variable choices.

### 5. Run on QNX under QEMU

Build a QEMU image with `mkqnximage --type=qemu --arch=x86_64`,
adding `redis-server`, `redis-cli`, `redis-benchmark` and
`libepoll.so.1` to the system partition (the author's snippet set is
in `qnx/image/snippets/`, notably `system_files.custom` and
`post_start.custom`) plus a config from `qnx/config/`, then boot the
IFS directly (a SeaBIOS hard-disk boot stalls in the QNX boot
loader; do **not** add `-machine q35`):

```sh
qemu-system-x86_64 -m 1024 -smp 2 -cpu max \
  -drive file=output/disk-qemu.vmdk,if=ide,id=drv0 \
  -kernel output/ifs.bin \
  -netdev user,id=net0 -device virtio-net-pci,netdev=net0 \
  -object rng-random,filename=/dev/urandom,id=rng0 \
  -device virtio-rng-pci,rng=rng0 \
  -nographic -serial mon:stdio
```

On the target:

```sh
export LD_LIBRARY_PATH=/system/usr/local/lib
/system/usr/local/bin/redis-server /system/usr/local/etc/redis.conf
/system/usr/local/bin/redis-cli ping        # PONG
/system/usr/local/bin/redis-cli info server # os:QNX 8.0.0 x86pc,
                                            # multiplexing_api:epoll
```

Step-by-step, with troubleshooting: `docs/codelab.md`.

## Porting points (file / function level)

| # | File | Change |
|---|---|---|
| 0001 | `src/config.h` | Define `HAVE_EPOLL` under `__QNXNTO__` (upstream ties it to `__linux__`); selects `src/ae_epoll.c`, which is used **unmodified** against the qnx-ports epoll library |
| 0002 | `src/fmacros.h` | Route QNX through the `_XOPEN_SOURCE 700` branch; QNX's `<sys/platform.h>` hard-errors on the empty definition used by the generic branch |
| 0003 | `src/config.h` | Define `IOV_MAX 1024`; QNX `<limits.h>` deliberately `#undef`s it (runtime-only via `sysconf`) and Redis needs a compile-time writev batching bound |
| 0004 | `src/util.c` `getTimeZone()` | Use the BSD-style `timezone` variable from QNX `<time.h>`; QNX's `struct timezone` is a non-functional porting aid |
| 0005 | `src/config.h` | Pre-include QNX `<malloc.h>` with its deprecated `struct malloc_stats` macro-renamed, avoiding a collision with Redis's own struct of that name in `server.h` |
| 0006 | `src/lzf_c.c` `lzf_compress()` | Move the 128 KiB LZF state array off the stack (`static __thread`) on QNX; on the main thread the on-stack array gets the process killed (SIGDOOM/SIGSEGV) during RDB saves — full investigation in `PORTING.md` |
| 0007 | `src/config.h` | aarch64le only: define `BYTE_ORDER` (little-endian) — the endianness fallback block's arch list covers `__x86_64__` but not `__aarch64__`, and QNX headers do not define it; without this the aarch64le build fails (`PORTING.md` §8) |

Build-level differences (no source changes): `MALLOC=libc` (jemalloc
is not ported); link line `-lm -lsocket -lepoll` instead of the Linux
set (QNX has no `libdl`/`librt`; sockets live in `libsocket`, the
io-sock library). The five bundled dependencies (hiredis, lua,
linenoise, hdr_histogram, fpconv) compile with zero patches.

## Known differences

* `total_system_memory` reads 0 in INFO (Redis's total-memory code
  path relies on Linux `/proc/meminfo`-style interfaces). Display /
  percentage-`maxmemory` impact only; `used_memory_rss` works.
* Startup logs a warning that the listen backlog stays at the
  kernel's 128 instead of Redis's preferred 511 (SOMAXCONN).
  Harmless in all our runs.
* Performance numbers from QEMU/TCG emulation are not indicative of
  QNX on real hardware — see the caveats in `PORTING.md` §5 before
  quoting any benchmark figure.

## Licence

Redis 7.4 is offered by its authors under a choice of the Redis
Source Available License v2 (RSALv2), the Server Side Public License
v1 (SSPLv1), or the GNU Affero General Public License v3 (AGPLv3);
the full upstream licence texts are preserved in
`upstream/LICENSE.upstream`. This port is distributed under the
**AGPLv3** — see `LICENSE`. The QNX patches in `patches/` are likewise
offered under the AGPLv3. QNX is a trademark of BlackBerry; this is
a community port for a hackathon, not a BlackBerry product.
