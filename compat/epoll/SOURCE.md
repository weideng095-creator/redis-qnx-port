# epoll compatibility library — provenance

The files in this directory are the **build recipe** for the QNX
team's own epoll compatibility library, copied from the official
`qnx-ports/build-files` repository so that the exact recipe used for
this port is visible in one place:

* Upstream recipe: https://github.com/qnx-ports/build-files/tree/main/ports/epoll
  (`Makefile`, `common.mk`, `lib.mk`, `nto-x86_64/Makefile`,
  `nto-aarch64/Makefile`, `README.md`)
* Library sources (not included here): https://github.com/qnx-ports/epoll

To reproduce the build, clone the two upstream repositories side by
side and run the recipe, as in step 1 of the top-level `README.md`
("Build and run"). The library sources and the staged build products
(`libepoll.a` / `libepoll.so.1` / headers) are deliberately **not**
vendored into this repository: they are QNX's code, obtained from
QNX's repositories under QNX's terms.

How the library works, which parts of the epoll API it covers, and
how Redis's unmodified `src/ae_epoll.c` runs on it are documented in
`PORTING.md` §1.
