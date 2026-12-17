# 构建与验证日志

汇总仓库文档和提交中已记录的构建环境、命令与验证结果。整理日期：2026-12-13。本次未重新执行下列命令，记录的是历史验证事实。

## 环境与依赖

- 系统：Windows；编译器：Visual Studio 2022 / MSVC（Desktop development with C++）。
- 构建：CMake 3.24+；语言标准：C++17，另含 C 源文件 `src/app.c`（位于未合并的重构分支）。
- 图形库：raylib 6.0，由根目录 `CMakeLists.txt` 的 `FetchContent` 首次配置时下载，需要网络访问。
- Shader：GLSL 330，源码位于 `assets/shaders/kerr_newman/`；`copy_shaders` 目标会把该目录复制到可执行文件旁。
- 构建产物与下载依赖位于 `build/`，已在 `.gitignore` 中忽略。

## 标准命令

来自 `README.md`：

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Debug
.\build\Debug\AstralBarrage.exe
```

README 同时给出的可执行文件示例路径为 `.\build\Debug\AstralBarrage.exe`；仓库 `build/` 下另可见已构建的 `AstralBarrage.exe`，该目录不提交到 Git。

## 历史验证记录

| 日期 | 对象 | 验证动作 | 记录结果 | 来源 |
| --- | --- | --- | --- | --- |
| 2026-10-16 | 最小项目 | VS 2022 Debug 配置与构建、窗口启动关闭 | 通过 | `Task.md`、`ebf06a6` |
| 2026-10-16 | 全屏 GLSL 背景 | 构建、像素采样、无效 GLSL / 缺失文件错误场景 | 通过；错误场景退出码 1 | `Task.md`、`6875746` |
| 2026-10-16 | 球体与地面光影场景 | `glslangValidator -S frag`、构建、窗口观察、错误场景 | 通过；当时约 60 FPS | `Task.md`、`037d2a5` |
| 2026-10-18 | Kerr–Newman 五 Pass | 五个片元检查、构建、截图、性能计时、缺失 Image Pass | 检查与构建通过；画面确认；约 2 FPS；错误退出码 1 | `Task.md`、`ece0547` |
| 2026-11-27 | 入口拆分与中文路径 | 提交 `8df16ca` 的代码改动 | 仓库未记录新的构建或运行结果 | 提交差异 |

## 已知限制与注意事项

- `SetTargetFPS(60)` 是帧率上限，不是实测帧率。AMD Radeon 610M 上 1280 × 720 Debug 的 Kerr–Newman 背景八帧约 3.9 秒，约 2 FPS。
- 着色器文件缺失、编译/链接失败、浮点渲染目标创建失败时会报告错误并退出；这是 `spec.md` 记录的当前行为。
- 当前工作分支为 `refactor/split-app-c-interface`，其重构尚未合并到 `main`；若在该分支构建，需以实际结果为准，不直接沿用上表记录。
- 本批日志整理前 `git status` 无未提交改动；新增文件后应作为独立文档变更提交，不混入 `build/` 或临时文件。
