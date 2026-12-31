# UE5 风格化体积云编辑器

## G3 · 绕山云带

双击 [打开绕山云带.cmd](打开绕山云带.cmd) 改现成的环，或用 [打开空白山峰.cmd](打开空白山峰.cmd) 从零绘制。在 UE 内可直接打开 **Examples → G3_C**，点 **工具 → 积云画布 Cloud Painter**。切到 **俯视 → ＋ 云带**，绕山点 7 个点，拖圆点并调本点宽度，点 **闭合**。按 **F** 看净景，右键环绕。

[本地验收页](Evidence/G3/index.html) · [53 秒录屏](Evidence/G3/video/G3_Summit.mp4) · [三机位与测试矩阵](Evidence/G3/report.md) · [操作说明](docs/G3绕山云带.md) · [复测](Tests/README.md)

G3-05 已于 2026-12-31 通过负责人验收。首次检出需按下方说明拉取 LFS 文件并编译。

## G2 · 试画一朵云

本机双击 [打开积云画布.cmd](打开积云画布.cmd)。也可直接在 UE 5.9 打开 **Content → Examples → G2**，点 **工具 → 积云画布 Cloud Painter**。新检出先按下方说明拉取 LFS 资产并构建编辑器。

在网格内左键拖画，点 **橡皮** 擦掉一半，再按 **Ctrl+Z**。画第二朵前点 **＋ 云团**。G2-06 已于 2026-12-31 通过负责人验收。

[操作说明](docs/G2积云画布.md) · [连续实录](Evidence/G2/video/G2_Painter.mp4) · [测试、原图与响应时间](Evidence/G2/report.md) · [逐项记录](docs/验收记录.md)

## G1 · 视觉基准

**G1 单朵可控积云**已于 2026-12-30 通过负责人视觉验收。先在本地双击[视觉验收页](Evidence/G1/index.html)，切换同机位前后对比、光照与参数，播放[12 秒原生视口录像](Evidence/G1/video/G1_Cumulus.mp4)。也可直接打开[原图与 GPU 报告](Evidence/G1/report.md)。

## 查看 G1

在仓库根目录执行。新检出先装好 Git LFS，拉取地图、插件资产及录像。

```powershell
git lfs pull
python Tests/g0.py build
python Tests/g1.py open
```

选择 **G1 Cloud Layer** 编辑 Cloud 下的 Shape、Style 与层厚。要直接看固定机位，运行 `python Tests/g1.py view --view 5 --sun C`。查看[操作和参数](docs/G1积云说明.md)及[逐项验收记录](docs/验收记录.md)。

## 保留的 G0 基准

打开 A0，用同一原生云层对比无云、UE 默认材质和三种世界空间遮罩。橙柱标记世界原点及边界，便于观察视差和投影。

[12 秒移动镜头](Evidence/G0/video/A0_Arc.mp4) · [原图与实测索引](Evidence/G0/report.md) · [验收记录](docs/验收记录.md) · [技术决策](docs/技术决策.md) · [错误与规避](docs/错误与规避.md)

### A0 本机复核

Windows、UE 5.9、VS C++ 工具链。此工作区已有编译产物时可直接双击 [CloudTools.uproject](CloudTools.uproject)。新检出先在仓库根目录执行以下命令。启动脚本从注册表定位 UE，亦可传入 `--ue` 指向包含 Engine 的 UE_5.9 目录。

```powershell
python Tests/g0.py build
python Tests/g0.py open
```

1. 默认地图为 `/Game/Examples/A0`。启用实时视口，按 G 可隐藏编辑器图标。透视视口中可选中 `A0 Camera 1/2/3` 并用 Pilot 固定机位。若沿用旧工作区视角，直接用下方独立预览命令。
2. 停止 PIE，在编辑器输出日志的命令框分别执行 `Cloud.G0 Circle`、`Cloud.G0 Square`、`Cloud.G0 Arc`。用 `Cloud.G0 None` 关闭云，用 `Cloud.G0 Native` 查看引擎默认实例。大小写如示例。测试后恢复 `Cloud.G0 Arc`，无需保存地图。
3. 独立预览采用 Win64 Development Editor 的 `-game` 模式，可关闭窗口退出。以下两条命令任选其一，分别查看移动轨迹和低太阳下的斜视图。

```powershell
python Tests/g0.py tour
python Tests/g0.py view --mode Arc --view 2 --sun B
```

完整重测见 [Tests](Tests/README.md)。工程内的插件和场景均为 C++ 与 UE 资产，运行不需要 Python。

## 开发交接

先读 [AGENTS.md](AGENTS.md)、[开发路线与验收](docs/开发路线与验收.md) 和 [当前进度](docs/当前进度.md)，再用 `git rev-parse --show-toplevel`、`git status -sb` 和 `git log -3 --oneline` 核对仓库。G1、G2、G3 已验收。G4 暂停，等待负责人提供三套风格参考图并授权启动。
