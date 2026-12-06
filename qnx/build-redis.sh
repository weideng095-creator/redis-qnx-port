#!/bin/sh
# Build Redis 7.4.5 for QNX 8.0 (x86_64) — canonical build invocation.
#
# Prerequisites:
#   - QNX SDP 8.0 installed (default ~/qnx800), license activated
#   - qnx-ports epoll compat library built and staged (see docs/PORTING.md):
#       source ~/qnx800/qnxsdp-env.sh
#       make -C <build-files>/ports/epoll install \
#            QNX_PROJECT_ROOT=<epoll-src>/ \
#            INSTALL_ROOT_nto=<this-repo>/compat/epoll/staging USE_INSTALL_ROOT=true
#   - Patches 0001-0006 from patches/ applied to the Redis tree
#     (this script assumes it is run from the patched tree root)
#
# Notes on the variable choices:
#   MALLOC=libc      jemalloc is not ported; libc malloc is used instead.
#   FINAL_LIBS       Redis's Makefile would pick the Linux set
#                    (-ldl -pthread -lrt); QNX has no libdl/librt (those
#                    APIs live in libc), its socket API is in libsocket,
#                    and the epoll backend needs the compat library.
set -e
PORT_ROOT=$(cd "$(dirname "$0")/.." && pwd)
. "$HOME/qnx800/qnxsdp-env.sh"
exec make -j4 \
    MALLOC=libc \
    CC="qcc -Vgcc_ntox86_64" \
    AR=x86_64-pc-nto-qnx8.0.0-ar \
    RANLIB=x86_64-pc-nto-qnx8.0.0-ranlib \
    CFLAGS="-I$PORT_ROOT/compat/epoll/staging/usr/include" \
    LDFLAGS="-L$PORT_ROOT/compat/epoll/staging/x86_64/usr/local/lib" \
    FINAL_LIBS="-lm -lsocket -lepoll" \
    "$@"
