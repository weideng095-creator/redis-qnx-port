# Codelab: Port Redis 7.4.5 to QNX 8.0 and Run It in QEMU

**Goal.** Starting from a stock Linux machine, install the QNX SDP,
build Redis 7.4.5 for QNX Neutrino 8.0 (x86_64), and watch it serve
commands inside a QEMU virtual machine — including the one runtime
bug that made this port interesting.

**Time.** About 60–90 minutes, most of it waiting for downloads and
the emulated boot. **Level:** intermediate (C, Make, command line).

What you will use:

* QNX SDP 8.0 with the free non-commercial licence (QNX Everywhere)
* qcc 12.2.0, `mkqnximage`, QEMU 8.2.2
* Redis 7.4.5 release tarball and the QNX `qnx-ports` project
* Six small patches (provided in `patches/` of this repository)

---

## Step 0 — Prerequisites

A Linux host (this codelab was produced on Ubuntu 24.04, 4 cores,
~8 GiB RAM) with `gcc`, `make`, `git`, and QEMU:

```sh
sudo apt-get install -y qemu-system-x86 qemu-utils
qemu-system-x86_64 --version    # QEMU emulator version 8.2.2
```

Create a myQNX account at <https://www.qnx.com> and claim the free
**QNX SDP 8.0 Non-Commercial** licence for your account. This step
needs you in a browser; everything after it is scriptable.

## Step 1 — Install the QNX Software Center and SDP 8.0

Download the Software Center installer from the QNX download page
(≈100 MB) and run it. Then use its command-line tool to sync your
licence, **activate** it, mirror the SDP baseline, and install it:

```sh
export CLT="$HOME/qnx/qnxsoftwarecenter/qnxsoftwarecenter_clt"
"$CLT" -myqnx.user <you> -myqnx.password <...> -syncLicenseKeys
"$CLT" -myqnx.user <you> -myqnx.password <...> -addLicenseKey <key-from-sync>
"$CLT" -mirrorBaseline qnx800
"$CLT" -installBaseline com.qnx.qnx800 -destination "$HOME/qnx800"
```

> **Gotcha 1 — activation is a separate step.** `-syncLicenseKeys`
> alone leaves the local licence list empty and the install is
> refused; you must `-addLicenseKey` and confirm with
> `-listLicenseKeys` (expect `QNX SDP 8.0 ... Activated`).
>
> **Gotcha 2 — licence location.** If the CLT runs as root, the
> licence lands in `/root/.qnx/license/`, but `qcc` looks in
> `$HOME/.qnx/license/`. Copy the `licenses` file there (mode 600)
> or every compile fails with "You don't have a valid license".

Verify the toolchain (≈3.6 GB installed, x86_64 + aarch64le targets):

```sh
source ~/qnx800/qnxsdp-env.sh
qcc -V        # 12.2.0,gcc_ntox86_64 / 12.2.0,gcc_ntoaarch64le
```

## Step 2 — Get pristine Redis 7.4.5

```sh
curl -O https://download.redis.io/releases/redis-7.4.5.tar.gz
echo "00bb280528f5d7934bec8ab309b8125088c209131e10609cb1563b91365633bb  redis-7.4.5.tar.gz" | sha256sum -c
tar xzf redis-7.4.5.tar.gz
```

Sanity check (optional, 2 minutes): `make -j4 MALLOC=libc` on Linux,
run `src/redis-cli ping` against a throwaway instance, then
`make distclean`. You now know the baseline is healthy before you
port anything.

## Step 3 — Build the qnx-ports epoll library

QNX has no native epoll. The QNX team's `qnx-ports` project provides
a compatibility library; Redis's epoll backend
(`src/ae_epoll.c`) needs no changes to use it — it only exercises
`EPOLLIN/EPOLLOUT/EPOLLERR/EPOLLHUP` with ADD/MOD/DEL, all covered.

```sh
git clone --depth 1 https://github.com/qnx-ports/build-files
git clone --depth 1 https://github.com/qnx-ports/epoll
source ~/qnx800/qnxsdp-env.sh
make -C build-files/ports/epoll install \
     QNX_PROJECT_ROOT=$PWD/epoll/ \
     INSTALL_ROOT_nto=$PWD/staging USE_INSTALL_ROOT=true
ls staging/x86_64/usr/local/lib   # libepoll.a  libepoll.so.1  libepollS.a
```

One architectural fact worth knowing before you benchmark anything:
the library's resource manager runs as a **thread inside your
process** (started lazily on first use), and every `epoll_wait` is an
intra-process `MsgSend` round trip — not a syscall. Cheap, but not
free.

## Step 4 — Apply the patches

```sh
cd redis-7.4.5
for p in /path/to/patches/000*.patch; do patch -p1 < "$p"; done
```

| Patch | File | Why QNX needs it |
|---|---|---|
| 0001 | `src/config.h` | `HAVE_EPOLL` is tied to `__linux__`; define it for `__QNXNTO__` |
| 0002 | `src/fmacros.h` | QNX `<sys/platform.h>` `#error`s on an empty `_XOPEN_SOURCE`; use 700 |
| 0003 | `src/config.h` | QNX `<limits.h>` `#undef`s `IOV_MAX`; define the Linux value 1024 |
| 0004 | `src/util.c` | QNX `struct timezone` is unusable; use the `<time.h>` `timezone` variable |
| 0005 | `src/config.h` | Rename QNX `<malloc.h>`'s deprecated `struct malloc_stats`, which collides with Redis's own |
| 0006 | `src/lzf_c.c` | Move LZF's 128 KiB state array off the stack (Step 7 explains why) |
| 0007 | `src/config.h` | aarch64le only: define `BYTE_ORDER` (no-op on x86_64; see `PORTING.md` §8) |

Every patch is guarded by `#ifdef __QNXNTO__` and carries its
rationale in a comment. Full phenomenon/root-cause/evidence write-ups
are in `PORTING.md`.

## Step 5 — Cross-compile Redis

```sh
source ~/qnx800/qnxsdp-env.sh
make -j4 MALLOC=libc \
  CC="qcc -Vgcc_ntox86_64" \
  AR=x86_64-pc-nto-qnx8.0.0-ar \
  RANLIB=x86_64-pc-nto-qnx8.0.0-ranlib \
  CFLAGS="-I<staging>/usr/include" \
  LDFLAGS="-L<staging>/x86_64/usr/local/lib" \
  FINAL_LIBS="-lm -lsocket -lepoll"
file src/redis-server   # ELF 64-bit ... QNX x86-64, interpreter /usr/lib/ldqnx-64.so.2
```

Why these flags: `MALLOC=libc` because jemalloc is not ported;
`-lsocket` because QNX's socket API lives in the io-sock library
(skip it and the link fails on 17 symbols); no `-ldl`/`-lrt` — QNX
doesn't have them. The five bundled dependencies compile untouched.
(This exact invocation is scripted as `qnx/build-redis.sh` in this
repository.)

## Step 6 — Build the QEMU image and boot QNX

```sh
mkdir qemu-img && cd qemu-img
mkqnximage --type=qemu --arch=x86_64
```

Add to `local/snippets/system_files.custom`:

```
[perms=555] usr/local/bin/redis-server=<abs path>/src/redis-server
[perms=555] usr/local/bin/redis-cli=<abs path>/src/redis-cli
[perms=555] usr/local/bin/redis-benchmark=<abs path>/src/redis-benchmark
[perms=555] usr/local/lib/libepoll.so.1=<staging>/x86_64/usr/local/lib/libepoll.so.1
[perms=444] usr/local/etc/redis.conf=<a minimal config: port 6379, save "", dir /tmp>
```

and a `local/snippets/post_start.custom` that starts the server, then
rebuild with `mkqnximage --build`. Boot the IFS directly:

```sh
qemu-system-x86_64 -m 1024 -smp 2 -cpu max \
  -drive file=output/disk-qemu.vmdk,if=ide,id=drv0 \
  -kernel output/ifs.bin \
  -netdev user,id=net0 -device virtio-net-pci,netdev=net0 \
  -object rng-random,filename=/dev/urandom,id=rng0 \
  -device virtio-rng-pci,rng=rng0 \
  -nographic -serial mon:stdio
```

> **Gotcha 3.** Boot with `-kernel output/ifs.bin`. Letting SeaBIOS
> boot the disk stalls in the QNX Boot Loader.
>
> **Gotcha 4.** Do not add `-machine q35`; the default i440FX machine
> is the one the image's disk driver set expects.
>
> **Gotcha 5.** In the running system your files live under
> `/system/usr/local/...`, not `/usr/local/...`.

Expect "Startup complete" and
`QNX noname 8.0.0 ... x86pc x86_64` after ~2–3 minutes (TCG
emulation, no KVM).

## Step 7 — Verify on the target

```sh
export LD_LIBRARY_PATH=/system/usr/local/lib
B=/system/usr/local/bin
$B/redis-cli ping                       # PONG
$B/redis-cli info server | grep -E "os:|multiplexing_api:"
# os:QNX 8.0.0 x86pc
# multiplexing_api:epoll
$B/redis-cli set k v; $B/redis-cli incr n; $B/redis-cli lpush l a b
```

Now the interesting part — persistence. Start the server with the
**stock** snapshot configuration (`rdbcompression yes` is the
upstream default) and save a dataset that includes a value longer
than 20 bytes:

```sh
$B/redis-cli set big "$(printf 'a%.0s' $(seq 100))"
$B/redis-cli bgsave        # "Background saving terminated with success"
$B/redis-cli shutdown nosave
# restart the server, then:
$B/redis-cli get big       # the 100-character value, intact
```

Without patch 0006 this `BGSAVE` kills the save child with signal 32
(**SIGDOOM**) and writes nothing: `lzf_compress()` keeps a 128 KiB
state array on the stack, and in the QNX main-thread stack
environment that is fatal — while the identical call from a pthread
with an explicitly sized stack succeeds. The patch moves the state
to thread-local storage on QNX. `PORTING.md` §2 (patch 0006) has the
full bisection, including the standalone probe in `tests/`.

## Step 8 — Go further

* **Benchmark, honestly:** run `redis-benchmark -n 10000 -c 20` on
  the target — then read the caveats in `PORTING.md` §5 before
  quoting the numbers (TCG emulation + IPC-based epoll).
* **Upstream test suite:** the image has no `tclsh`; run Redis's Tcl
  suite on the host against the target server instead:
  forward the guest port (`hostfwd=tcp::7379-:6379` on the QEMU
  `-netdev user` argument), start the target server with
  `enable-debug-command yes`, and run
  `./runtest --host 127.0.0.1 --port 7379 --single unit/type/string`
  from the Redis tree. Results from our run are in `PORTING.md` §7.
  (Note: `unit/info` is tagged `external:skip` upstream and is
  skipped wholesale in this mode.)
* **Second target:** the same recipe builds for `aarch64le`
  (`gcc_ntoaarch64le`); the epoll staging already contains both
  architectures.

## Troubleshooting

| Symptom | Cause / fix |
|---|---|
| `You don't have a valid license` from qcc | Licence file not in `$HOME/.qnx/license/` — see Gotcha 2 |
| Install refused, licence "not activated" | Run `-addLicenseKey` — see Gotcha 1 |
| Link fails: 17 undefined socket symbols | Missing `-lsocket` in `FINAL_LIBS` |
| Link fails: `ld: cannot find -ldl / -lrt` | Those libraries don't exist on QNX; remove them |
| Boot stalls at QNX Boot Loader | Boot the IFS with `-kernel` — Gotcha 3 |
| Disk partitions fail to mount | Remove `-machine q35` — Gotcha 4 |
| `redis-cli: No such file or directory` for libepoll | Set `LD_LIBRARY_PATH=/system/usr/local/lib` |
| Server warns TCP backlog is 128, not 511 | Expected (SOMAXCONN); harmless |
| INFO shows `total_system_memory:0` | Known QNX difference; see `PORTING.md` §4 |

---

*Produced for the QNX Global Hackathon (Open-Source Contribution &
Ports). All results were measured on the environment described in
Step 0–1; emulation performance figures are not representative of
QNX on real hardware.*
