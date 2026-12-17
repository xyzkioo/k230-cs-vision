# 运行环境

更新：2026-10-15。环境组：`guangdiansai`，Python 3.10。

- Python：`/home/xyzkioo/Projects/vision/guangdiansai/.venv/bin/python`
- 依赖与锁文件：`/home/xyzkioo/Projects/vision/guangdiansai/pyproject.toml`、`/home/xyzkioo/Projects/vision/guangdiansai/uv.lock`
- 安装/同步：`/home/xyzkioo/Projects/vision/guangdiansai/setup.sh`
- PyCharm 解释器名称：`uv-guangdiansai`
- uv 缓存默认统一使用 `$XDG_CACHE_HOME/uv`，未设置 XDG_CACHE_HOME 时使用 `/home/xyzkioo/.cache/uv`；可通过 UV_CACHE_DIR 显式覆盖。

在本项目目录中使用上述 Python 运行原有入口。搬到另一台机器时带上环境定义与锁文件，在目标机器重建环境，不直接复制 .venv；CUDA 驱动和系统依赖另行准备。
