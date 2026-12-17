# 战斗特效图集

`combat.png` 来自项目负责人提供的 Unity_VFX 工程。使用 Unity 6000.6.6f1、
Linear 色彩空间和原有粒子材质离线取样。游戏只读取这张 PNG。
原预制体、材质、模型及贴图保留在 Unity 工程中，外部素材的再分发许可尚未核实。

## 帧布局

图集为 1536 × 3072 的 RGBA8 PNG。每格 192 × 192，每行 8 格，
每组 16 帧，从左上角按行读取。下表中的行号从 1 开始。

| 行 | 预制体 | 用途 |
| --- | --- | --- |
| 1–2 | Bullet_Second | 玩家弹头及蓝紫尾迹 |
| 3–4 | RadialBrust | 开火星芒、核心受击 |
| 5–6 | SlashBurst | 核心命中斩光 |
| 7–8 | Charge | 连射光晕 |
| 9–10 | Charge | 敌方齐射聚光 |
| 11–12 | RadialBrust | 玩家受击 |
| 13–14 | Bullet_First | 敌弹尾迹 |
| 15–16 | MagicCircle | 齐射预警法阵 |

飞行特效以弹头所在的格内坐标 (160, 96) 对齐，其他特效以 (96, 96) 为中心。
RGB 保存发光颜色，Alpha 控制对背景的遮挡。运行时采用 raylib 的
`BLEND_ALPHA_PREMULTIPLY`，淡出时同步缩放四个通道。普通透明图片查看器呈现的光晕可能与游戏不同。

## 重新生成

1. 在 Unity_VFX 工程副本中保留 `Assets/VFX_All/PerFab` 下表中所列的六个预制体及其依赖，
   保持原目录和 `.meta`。把仓库的 [ExportCombatVfx.cs](../../scripts/ExportCombatVfx.cs)
   复制到副本的 `Assets/Editor/`。
2. 用匹配的 Unity 编辑器运行以下命令。将两个路径替换为本机实际位置。
   渲染需要图形设备，脚本仅在批处理模式中运行。

   ```powershell
   & "<Unity 编辑器路径>\Unity.exe" -batchmode -quit -force-d3d11 -projectPath "<工程副本路径>" -executeMethod ExportCombatVfx.Export -logFile "<工程副本路径>\export.log"
   ```

3. 确认编辑器正常退出，检查副本下的 `Exports/combat.png`，再替换本目录的同名文件。
   重新构建 `AstralBarrage` 即可部署。调整组序或尺寸时，同步更新
   [combat_vfx.cpp](../../src/combat_vfx.cpp) 中的枚举和图集常量。

运行时复用 raylib 6.0 的纹理绘制与混合接口，参考官方的
[精灵序列帧](https://github.com/raysan5/raylib/blob/6.0/examples/textures/textures_sprite_explosion.c)
和[粒子混合](https://github.com/raysan5/raylib/blob/6.0/examples/textures/textures_particles_blending.c)示例。
