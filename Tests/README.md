# CloudTools 复测入口

## G2 画布

交互方式见[操作说明](../docs/G2积云画布.md)。自动测试从空白 [G2 地图](../Content/Examples/G2.umap)开始。请先关闭本项目的编辑器。使用与 G0 相同的 UE 查找逻辑，另需 Python 的 imageio-ffmpeg。录制需在项目所在盘预留约 8 GB。以下命令在仓库根目录分开执行。

```powershell
python Tests/g2.py all
python Tests/g1.py editor
python Tests/g1.py stills
python Tests/g1.py movie
python Tests/g2.py perf
```

- `all` 增量编译 CloudToolsEditor，顺序启动独立的 `check`、`perf` 和 `movie`。后面三条 G1 命令复用验收时的测试，最后再独立测一次画布。单独调用子命令时使用已编译代码。
- `check` 验证射线、重采样、遮罩确定性、云团隔离与 UE 事务、输入取消、视角和切图。`perf` 不抓图，输出原始时间与按更新计算的统计。`movie` 从第一帧连续录制完整窗口，保留原始 BGRA、原图及 H.264。`ui` 只重演操作并保存关键帧。`open` 在可见编辑器中启动工具供人工操作。
- [g2.py](g2.py) 每次建立 `Saved/G2/时间-提交-动作/`，产物在 UI 子目录。要求真实 DX12/SM6，检查错误、地图和正常退出。复测前核对 run.json 的 sha 及 source_changes。历史版本与结果见 [G2 报告](../Evidence/G2/report.md)。从干净检出复测应先拉取 Git LFS。

## G0 复测入口

用例按[规范第 5 节](../docs/开发路线与验收.md)编号。脚本从自身位置找项目。要求 Win64、Git、UE 5.9、Visual Studio C++、Windows SDK、Python 3.10+。图像探针依赖 Pillow，录屏封装需要 PATH 上的 FFmpeg（libx264）或 Python 的 imageio-ffmpeg。本机两个包均已安装。NVIDIA 机器使用 nvidia-smi 记录整卡功耗与显存。主数据来自 UE CSV Profiler。

## 一次完整重测

关闭本工程的编辑器和试玩进程。以下命令会清理并重编 CloudToolsEditor，顺序启动独立 UE 进程。若本机注册表没有 5.9，设置环境变量 `UE_ROOT` 或在命令末尾加 `--ue "盘符:\安装目录\UE_5.9"`。

```powershell
python Tests/g0.py all --clean
```

每次生成 `Saved/G0/<日期-时间-短SHA>/`，保留完整日志、run.json、截图、原始 CSV 和录屏序列。不会覆写正式证据。run.json 的 `source_changes` 应为空。单项入口如下，单项测试前需已有对应构建产物。

| 命令 | 作用 | 核对项 |
|---|---|---|
| `python Tests/g0.py build --clean` | UBT 两次调用，清理后编译 Win64 Development Editor | T01，clean.txt 和 build.txt |
| `python Tests/g0.py editor` | 启动并退出完整编辑器两次，执行五条实际预览命令，读取每次的关卡视口 | T01、T02，Editor1 和 Editor2 两套 PNG、模块日志、地图检查、遮罩 G8 边界和六点检查 |
| `python Tests/g0.py stills` | 连拍 23 张 1920×1080 PNG，运行 `check_views.py` | T02 及 G0-03，逐图核对阴影、轮廓、位置，检查 probes.txt |
| `python Tests/g0.py perf` | 三进程分别采无云、原生、弧形。每进程三次暖机和三次测量 | Perf 下原始 CSV、设备轮询和 summary.csv |
| `python Tests/g0.py movie` | 记录 360 帧原生视口，检查末尾 60 帧的地面连续性，按帧序编码并回读 | Movie 原帧、motion.txt、A0_Arc.mp4、encode.txt 和 decode.txt |
| `python Tests/g0.py view --mode Square --view 4 --sun A` | 启动可见窗口，可换 None / Native / Circle / Square / Arc，视角 1–4，灯光 A / B | 人工查看。交互预览不计入性能结果 |
| `python Tests/g0.py tour` | 实时按世界时间重放轨迹，结束停在俯视 | 仅用于观察，正式录屏按帧号采样 |

自动运行用独立进程的 `-culture=en`，无音频，DX12、屏幕外 RHI，仍然进行实际 GPU 渲染。图像读回和视频编码与计时分开。批处理与人工检查的差异见[技术决策](../docs/技术决策.md)。重新统计已归档数据可执行以下命令。第一条会在输入目录重新写出 summary.csv。

```powershell
python Tests/metrics.py Evidence/G0/perf
python Tests/check_views.py Evidence/G0/images
```

## 生成器和回归范围

A0 和插件资产已经入库，正常启动不运行生成器。需要复查构造逻辑时看 [BuildA0Commandlet.cpp](../Source/CloudToolsEditor/BuildA0Commandlet.cpp) 与 [A0Assets.cpp](../Source/CloudToolsEditor/A0Assets.cpp)。仅在**没有这十个生成资产的独立副本**使用 `UnrealEditor-Cmd.exe "<项目绝对路径>" -run=BuildA0 -GenerateA0 -nullrhi -unattended -nop4`。存在同名包时拒绝覆盖。该命令只写 UE 资产，所有画面证据另用 DX12 重开采集。

自动检查只针对本基准的已知点。视觉检查请看[证据索引](../Evidence/G0/report.md)中的原图和视频。T03–T16 不在此次验收范围，状态为 NOT RUN。
