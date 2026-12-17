# 更新日志

本文件依据仓库提交历史与现有文档整理，记录可追溯的变更。整理日期：2026-12-13。本次仅新增日志文件，未重新运行构建或程序，也未执行 Git 提交/推送。

## [未发布] — 分支 `refactor/split-app-c-interface`

对应提交：`8df16ca`（2026-11-27，`refactor: 拆分 main.cpp 接口与 app.c 实现并修复中文路径`）。

### 变更

- 将应用实现从 `src/main.cpp` 拆到新增的 `src/app.c`，通过新增的 `src/app.h` 暴露 C 接口 `astral_barrage_main(void)`；`main.cpp` 仅包含该头文件并调用入口函数。
- `CMakeLists.txt` 中 `AstralBarrage` 可执行目标加入 `src/app.c`。
- 着色器目录拼接改用 C 字符串缓冲和 `join_path()`，替代原先的 `std::filesystem::path` 拼接；提交说明标注该改动修复中文路径问题。
- 渲染流程、五个 Shadertoy Pass 的顺序、输入和错误处理保持与 `spec.md` 描述一致；本次未在仓库文档中发现针对该重构的新验证记录。

### 状态

- 当前位于 `refactor/split-app-c-interface`，`main` 仍指向 `242ff32`；该重构尚未合并到 `main`。
- 整理前工作区无未提交改动；本批日志新增后按常规流程单独提交即可。

## [0.1.0] — 2026-10-18（CMake 项目版本，非正式发布）

### 新增

- `ebf06a6`（2026-10-16）：建立 C++17、CMake、raylib 6.0 的最小可运行项目。
- `97f4e1d`、`0956a1f`、`02dc4ba`、`e238ad2`（2026-10-16）：建立 Agent 工作流、分支与提交约束文档。
- `6875746`（2026-10-16）：从部署的 GLSL 330 文件加载并渲染全屏动态背景；随后恢复白色标题前景。
- `037d2a5`（2026-10-16）：三维球体与地面光影技术场景，含动态面积光源与渐变阴影。
- `350b3d8`（2026-10-16）：新增 `docs/DEVLOG.md` 开发者交接日志。
- `38e0bb2`（2026-10-17）：新增 `docs/PROJECT_BRIEF.md` 项目总设计模板。
- `ece0547`（2026-10-18）：接入 ShaderToy `wXdfzj` 的 2026-02-10 源码快照，按 Buffer A、B、C、D、Image 顺序渲染 Kerr–Newman 黑洞背景。
- 2026-10-18 的合并提交 `242ff32`、`552311d`、`a73e050`、`d5344fa`、`5ed84cd` 将上述功能分支并入 `main`。

### 验证摘要（来自 `Task.md`，未在本次重新执行）

- GLSL 330 片元文件通过 `glslangValidator -S frag`；VS 2022 Debug 配置与构建通过。
- 实际窗口确认吸积盘、黑洞轮廓与星空；关闭窗口或 Escape 可正常退出。
- 临时移走部署的 Image Pass 后，程序明确报错并以退出码 1 结束，测试后资源已恢复。
- AMD Radeon 610M 上 1280 × 720 Debug 八帧约 3.9 秒（约 2 FPS）；60 FPS 仅为目标帧率上限。

### 已知限制

- 玩家、弹幕、关卡、场景切换与存档行为尚未定义，项目总设计仍为待确认模板。
- 原 Shader 运算量高，不满足实时游戏背景的 60 FPS 目标；来源与再分发权利见 `assets/shaders/kerr_newman/SOURCE.md`。
