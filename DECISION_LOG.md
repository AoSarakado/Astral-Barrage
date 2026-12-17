# 决策日志

记录项目中已能从仓库事实追溯的技术与流程决策。"状态"区分已合入 `main` 与仍在分支上的改动。整理日期：2026-12-13。

## D-001｜使用 raylib 6.0 并由 CMake FetchContent 获取

- **背景**：需要一个可快速运行、跨平台的 C++17 桌面窗口与绘制基础。
- **决定**：CMake 3.24+ 项目中固定 `RAYLIB_VERSION 6.0`，通过 `FetchContent` 从 raylib 官方仓库标签下载；首次配置需要网络。
- **依据**：`CMakeLists.txt`、`README.md`；提交 `ebf06a6`。
- **状态**：已合入 `main`。
- **影响**：依赖不入库，构建目录 `build/` 被忽略；换机首次配置需联网。

## D-002｜以 ShaderToy 快照接入 Kerr–Newman 背景

- **背景**：项目需要视觉背景，原作来自 ShaderToy `wXdfzj`。
- **决定**：采用 2026-02-10 源码快照，按 Buffer A、B、C、D、Image 顺序执行；A/B 使用浮点双缓冲；提供时间、帧号、鼠标、键盘纹理和通道输入。
- **依据**：`spec.md`、`README.md`、`assets/shaders/kerr_newman/SOURCE.md`；提交 `ece0547`。
- **状态**：已合入 `main`。
- **影响**：渲染开销高，当前实测约 2 FPS；源码与页面后续修订可能不同，再分发需遵守来源说明。

## D-003｜Pass 绘制时关闭颜色混合

- **背景**：五 Pass 接入初版出现白屏。
- **决定**：在绘制每个 Pass 时调用 `rlDisableColorBlend()`，绘制结束后恢复；同时用 `ClearBackground(BLANK)` 初始化浮点目标。
- **依据**：`Task.md` 对白屏根因的记录；`src/app.c` 中 `draw_pass()` 的现有实现。
- **状态**：已合入 `main`（后续重构分支保留该逻辑）。
- **影响**：避免默认 Alpha 混合破坏 HDR 与辅助 Alpha 数据；这是修复手段，不是掩盖错误的兜底。

## D-004｜构建产物与下载依赖不入库

- **背景**：CMake 与 FetchContent 会在本地生成大量文件。
- **决定**：`build/` 与 `.vs/` 写入 `.gitignore`，源码、着色器和文档入库。
- **依据**：`.gitignore`、`AGENTS.md`、`README.md`。
- **状态**：已生效。
- **影响**：提交前需确认没有把可执行文件或 DLL 加入暂存区。

## D-005｜将应用实现拆到 app.c 并使用 C 接口

- **背景**：`main.cpp` 原先同时承担入口与完整渲染实现；提交说明指出中文路径问题。
- **决定**：新增 `src/app.h` 暴露 `extern "C" int astral_barrage_main(void)`，`src/main.cpp` 只做调用；实现移到 `src/app.c`；路径拼接改为字符缓冲与 `join_path()`。
- **依据**：提交 `8df16ca` 的差异、当前分支 `refactor/split-app-c-interface`。
- **状态**：在独立分支上，尚未合并到 `main`；仓库未记录新的运行验证。
- **影响**：CMake 目标需同时编译 `main.cpp` 与 `app.c`；合并前应在该分支重新构建并验证。

## D-006｜不把未确认玩法写成既定需求

- **背景**：项目最终定位、核心体验和首个交付版本仍未由项目负责人确认。
- **决定**：`docs/PROJECT_BRIEF.md` 保持模板状态，未知项写"待确认"；`spec.md` 只记录已实现行为，`Task.md` 只记录真实进度。
- **依据**：`docs/PROJECT_BRIEF.md`、`spec.md`、`Task.md`、`AGENTS.md`。
- **状态**：持续生效。
- **影响**：新增日志同样只记录可追溯事实，不提出未经确认的玩法需求。
