# Evidence index

The logs behind every number quoted in `README.md` and `PORTING.md`
are vendored in this directory (~760 KB of build output, QEMU serial
captures and test-suite logs). This file indexes them and the
headline result each log supports; the codelab in `docs/codelab.md`
reproduces all of them.

| Log | What it evidences |
|---|---|
| `epoll-build.log` | qnx-ports epoll recipe build for x86_64 (and aarch64le variants) |
| `redis-qcc-build-1.log` … `redis-qcc-build-6.log` | The six qcc build rounds; round 6 ends with all six Redis binaries linked |
| `qemu-redis-boot.log`, `qemu-redis-boot-2.log` | First target boot and smoke test: TCP + unix-socket PING/SET/GET/INCR/LPUSH/HSET; INFO shows `os:QNX 8.0.0 x86pc`, `multiplexing_api:epoll` |
| `qemu-round5.log` … `qemu-round5l.log` | Persistence investigation: AOF rewrite + recovery; the RDB/SIGDOOM bisection across data types; final round (5l): patched server, `rdbcompression yes`, 205 keys, "Background saving terminated with success", restart recovers DBSIZE 205 |
| `qemu-round6-boot.log`, `qemu-round6-boot2.log` | Target server boot for the Tcl test runs |
| `qemu-round6b-ldtest.log`, `qemu-round6b-ldtest2.log`, `ldtest-linux.txt` | Dual-platform floating-point probe (`tests/ldtest.c`) output on QNX vs Linux — basis of the float-family failure classification in `PORTING.md` §7 |
| `tcl-unit-type.log`, `tcl-unit-type-2.log` | Upstream Tcl suite, unit/type, driven against the target server (`runtest --host`): 1057 passed / 14 failed of 1071 executed |
| `tcl-unit-info.log`, `tcl-unit-auth-other.log` | unit/info and unit/auth are `external:skip` upstream (0 executed); unit/other: 24 passed / 1 failed |
| `tcl-integration-aof.log` | integration/aof is likewise `external:skip` upstream (0 executed) |
| `qemu-demo.log` | Raw serial capture behind the demo video (single take, 40 commands) |
| `redis-qcc-aarch64-build.log` | aarch64le cross-build of the same patched tree (build-level verification, `PORTING.md` §8) |
| `linux-qemu-benchmark.log` | Linux guest under the *same* QEMU/TCG settings running the same benchmark — the same-emulation baseline of `PORTING.md` §5 |

All figures in `PORTING.md` are taken from these logs; nothing is
quoted from memory.
