# 上游基线

- 项目：Redis
- 上游 URL：https://github.com/redis/redis
- 版本：7.4.5（`src/version.h` 实测确认 `REDIS_VERSION "7.4.5"`）
- 获取方式：官方 tarball `redis-7.4.5.tar.gz`
- tarball SHA256：`00bb280528f5d7934bec8ab309b8125088c209131e10609cb1563b91365633bb`
- 本地布局：
  - `upstream/redis-7.4.5/` — 未改动的基线副本（diff 基准，只读用途）
  - `build/redis-7.4.5/` — 工作副本：补丁在此应用并构建
  - `patches/` — 规范补丁序列（每处改动以 patch 形式保存，含注释说明）
- 约定：不 fork 上游仓库；所有 QNX 改动以 `patches/` 中的补丁为准，`build/` 树可由基线 + 补丁随时重建。
