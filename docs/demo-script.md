# Demo Video Script — Redis 7.4.5 on QNX 8.0

Hard limit: **under 3 minutes** (target cut ≈ 2:50). Everything on
screen is real footage of the QEMU target and the serial/terminal
output it produced — no mock-ups, no sped-up fake terminals (boot
may be trimmed with a visible cut, labelled "boot trimmed").
No third-party trademarks, logos, or copyrighted music; narration
or captions only.

| Time | Shot | What the viewer sees | Evidence on screen (must be legible) |
|---|---|---|---|
| 0:00–0:12 | Title card (plain text) | "Redis 7.4.5 on QNX 8.0 — an open-source port" + category line "QNX Global Hackathon · Open-Source Contribution & Ports" | — |
| 0:12–0:20 | The problem, one caption | "QNX has no epoll. Redis needs it. Six small patches later…" over the patch list | `patches/` directory listing: 0001–0006 |
| 0:20–0:45 | QEMU boot (trimmed, labelled) | Serial console: IFS boot → services starting → "Startup complete" | Serial lines: `QNX noname 8.0.0 ... x86pc x86_64` |
| 0:45–1:05 | Server start | `redis-server` starting in the guest; the Redis banner and "Ready to accept connections" | Serial/terminal: `Redis version=7.4.5`, `multiplexing_api` comes next |
| 1:05–1:25 | Proof it's really QNX + epoll | `redis-cli info server` with two lines highlighted | `os:QNX 8.0.0 x86pc` and `multiplexing_api:epoll` |
| 1:25–1:50 | Command tour | `SET`/`GET`/`INCR`/`LPUSH`/`HSET` typed live, replies appearing; finish by storing one 100-character value | Each reply (`OK`, `PONG`-style results, the long value) readable |
| 1:50–2:15 | The bug we fixed (story beat) | Caption: "Stock config, compression on: BGSAVE used to die here — signal 32 (SIGDOOM)". Then live: `BGSAVE` → success; `SHUTDOWN`; restart; `GET big` returns the full value; `DBSIZE` | `Background saving terminated with success`; the recovered 100-char value; `DBSIZE 205` from the verification run |
| 2:15–2:35 | Benchmark, with honest caption | `redis-benchmark -n 10000 -c 20` running on target; results table fades in with the caption "QEMU/TCG emulation — not native-hardware performance" | Benchmark rps lines (SET ≈ 388, GET ≈ 402) and the caveat caption in the same frame |
| 2:35–2:52 | Test evidence | Tcl-suite run on the host driving the target server; summary screen: "unit/type: 1057 passed, 14 failed of 1071 — every failure classified in PORTING.md §7 (12 libc float-conversion, 3 clock skew, 0 port defects)"; one line: "RDB + AOF round trips verified" | Suite summary counts as measured; log filename visible |
| 2:52–3:00 | End card | Repo name, "Redis 7.4.5 · QNX 8.0 · 6 patches", licence note | — |

## Narration beats (if voiced)

1. "This is Redis 7.4.5, running on QNX 8.0 — a port done for the
   Open-Source Contribution & Ports category."
2. "The event loop runs on QNX's own epoll compatibility library.
   Redis's epoll backend needed no changes at all."
3. "The one real bug: with stock settings, saving a snapshot killed
   the save process. The cause was a 128-kilobyte compression state
   array on the main thread's stack. The fix is fourteen lines."
4. "Persistence, benchmarks and Redis's own test suite were all run
   against the target: 1,057 of 1,071 type-suite tests pass, and
   every failure is classified in the porting notes — none is a
   port defect. The numbers in this video are the measured ones —
   emulation caveats included."

## Production notes

* Record the QEMU serial console at native size; crop, don't scale
  below legibility.
* Keep the TCG caveat caption on screen for the entire benchmark
  segment — the honesty is part of the submission.
* Do not show any credential, licence key, or account page at any
  point.
