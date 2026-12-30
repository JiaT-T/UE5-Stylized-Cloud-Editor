# G1 · 单朵可控积云的对照与实测

2026-12-30 · [在本地浏览器中拖动对比](index.html) · [连续移动视频](video/G1_Cumulus.mp4) · [使用说明](../../docs/G1积云说明.md) · [逐项验收](../../docs/验收记录.md)

**2026-12-30 · 负责人确认 G1 视觉验收通过（G1-05 PASS）。** 建议先看 5/C 的整体，再对照 6/C 的云底和 5/D 的透光，最后连续播放 12 秒。请特别看中段靠近云体时的明暗交界。以下是自测事实、观察及仍可见的限制。云 GPU 增量仍超出原预算。

![UE 5.9 游戏视口，机位 5，太阳 C](images/Cumulus_5_C.png)

## 三组目标与同机位前后

参考作品仅指导轮廓、层次和光感。未把参考图作为背景、纹理、遮罩或着色器输入。下表两个渲染列均在 G1 场景使用 T_Crown、中心 (0,0)、底高 1.30 km、层厚 2.56 km，仅替换体积材质。Legacy 为 G0 材质绑定本次形状的控制组，原 G0 归档另列。

| 参考与目标 | 观察位置 | G0 材质 | G1 材质 |
|---|---|---|---|
| 远处大积云的主次峰、干净亮部与冷色阴影。 [AI Scribbles · Majestic Cloud Formation](https://www.aiscribbles.com/img/42743/majestic-cloud-formation/) | 5/C。前景低云横过主峰，右侧有独立亮边与间隙 | [前](images/Legacy_5_C.png) | [后](images/Cumulus_5_C.png) |
| 浓积云从低位看去的厚度和下缘起伏。 [Gastein im Bild · 浓积云](https://gastein-im-bild.info/oeko/oumwelt/ouwcuc1.html) | 6/C。看橙柱上方底部多层翻卷与上方亮冠的遮挡关系 | [前](images/Legacy_6_C.png) | [后](images/Cumulus_6_C.png) |
| 低太阳下的轮廓透光、前后层分离。 [Silver Linings](https://www.atozcookingschool.org/blog/2020/06/19/silver-linings-covid-edition) | 5/D。右上薄处可透出太阳，主体遮光，云峰边缘形成暖色亮带 | [前](images/Legacy_5_D.png) | [后](images/Cumulus_5_D.png) |

## 对齐 A0

**G0 原始图**取自上一阶段存档。Arc 和 MatchedArc 在 G1 图内复用 G0 的 T_Arc 和 1.20 km 层厚。Legacy 与 Cumulus 用积云分布和 2.56 km 层厚。第 1、2、3 机位按 A0 原值，FOV 68°，太阳 A，横向范围 8 km。第一列与最后一列同时改变形状、厚度、材质，不可把所有差异都归因于着色器。

| 机位 | G0 原始图 | 弧形 · G0 | 弧形 · G1 | 积云 · G0 | 积云 · G1 |
|---|---|---|---|---|---|
| 1 低位 | [归档](../G0/images/Arc_1_A.png) | [Arc](images/Arc_1_A.png) | [MatchedArc](images/MatchedArc_1_A.png) | [Legacy](images/Legacy_1_A.png) | [Cumulus](images/Cumulus_1_A.png) |
| 2 斜视 | [归档](../G0/images/Arc_2_A.png) | [Arc](images/Arc_2_A.png) | [MatchedArc](images/MatchedArc_2_A.png) | [Legacy](images/Legacy_2_A.png) | [Cumulus](images/Cumulus_2_A.png) |
| 3 俯视 | [归档](../G0/images/Arc_3_A.png) | [Arc](images/Arc_3_A.png) | [MatchedArc](images/MatchedArc_3_A.png) | [Legacy](images/Legacy_3_A.png) | [Cumulus](images/Cumulus_3_A.png) |

独立 A0 复跑的 [23 张截图](regression/comparison.csv)和 [MP4](regression/video/A0_Arc.mp4) 与 G0 归档逐字节一致。另一个对照是在 G1 地图内重放原始 Arc，2A、3A 逐字节相同，1A 相对归档的 RGB MAE 为 0.0025（0–255）。G1 中的模式切换顺序不同，未单独确认微差的原因。

## 正面、侧面与逆光

同一朵云、同一 Seed 2 和 Density 1。方向以朝 +X 的机位为准。太阳强度均为 85,000 lux。新增 5 和 6 为构图观察，未用来代替 A0 原机位或性能轨迹。所有图均为 1920×1080 的游戏原图。详见[相机和太阳参数](../../Source/CloudTools/Public/G1Views.h)及[逐图输入日志](tests/StillsCumulus.txt)。

| 光线旋转 Pitch / Yaw | 1 · 低位 | 5 · 远景 | 6 · 仰视 | 2 · 斜视 |
|---|---|---|---|---|
| A 正面偏侧 −38° / 34° | [1A](images/Cumulus_1_A.png) | [5A](images/Cumulus_5_A.png) | [6A](images/Cumulus_6_A.png) | [2A](images/Cumulus_2_A.png) |
| C 侧光 −34° / 88° | [1C](images/Cumulus_1_C.png) | [5C](images/Cumulus_5_C.png) | [6C](images/Cumulus_6_C.png) | [2C](images/Cumulus_2_C.png) |
| D 逆光 −17° / −174° | [1D](images/Cumulus_1_D.png) | [5D](images/Cumulus_5_D.png) | [6D](images/Cumulus_6_D.png) | — |
| B 原低太阳 −19° / 157° | [1B](images/Cumulus_1_B.png) | — | — | [2B](images/Cumulus_2_B.png) |

5A 对向受光面更宽，5C 前后两组的侧壁和凹处转暗，5D 光透过外沿而下半部仍有不同暗度。6D 可见下缘逆光和太阳分离。2A 在光线接近相机朝向时局部明度接近，转折弱于 2B、2C。未为单张图调整曝光、色调映射或加 LUT。

## 参数与边界

[测试脚本](../../Tests/check_g1.py)计算 8 位 RGB 三通道平均绝对差（MAE），只用来发现未响应、残留或整幅变化。它不能给出审美分数。[原始结果](tests/probes.txt)与[全部原图](images/)可交叉核对。

| 对照 | 实际结果 |
|---|---|
| [1A 默认](images/Cumulus_1_A.png) → [层厚 1.20 km](images/Thin_1_A.png) 或 [密度 0.18](images/Low_1_A.png) | 前者压低峰顶，后者增大透光并淡化投影，MAE 10.0190 / 4.8439 |
| [3A 默认](images/Cumulus_3_A.png) → [圆形](images/CircleG1_3_A.png) | 覆盖改为圆形，MAE 14.3761。G0 测试图的大块恒白区依然偏平 |
| [5C 默认](images/Cumulus_5_C.png) → [尺度 1.8](images/Coarse_5_C.png) / [侵蚀 0](images/Smooth_5_C.png) | 团块尺寸与边界细节分别变化，MAE 9.1486 / 6.4543 |
| Seed 2 → [713](images/Seed_5_C.png) → [2](images/Repeat_5_C.png) | 与初始差 9.5323，恢复后 0.0022。输入可重复，屏幕采样存在微差 |
| [关组件](images/None_1_A.png)与[密度 0](images/Zero_1_A.png)，另看[俯视关组件](images/None_3_A.png)与[密度 0](images/Zero_3_A.png) | 整层及云影消失。1 / 3 机位差 0.1945 / 0.1251 |
| 强制保留渲染通道，遮罩移出 1000 km [低位](images/Outside_1_A.png) / [俯视](images/Outside_3_A.png)，对照零消光 [低位](images/ZeroVisible_1_A.png) / [俯视](images/ZeroVisible_3_A.png) | 差 0.1952 / 0.1311。直接将不同通道配置的 None 与 ZeroVisible 比较为 0.9590 / 1.1075，不能宣称截图逐像素相同 |
| 27 km 高空 [积云](images/Cumulus_4_A.png)与[旧弧形输入](images/MatchedArc_4_A.png) | 两者亮区探针均 186.3，四个相邻 8 km 偏移点均 ≤126，弧心 114.3，未出现相邻重复。外部地面仍能接收斜向投影 |
| 编辑器关卡视口 [初始](editor/Default.png) → [减薄](editor/Thin.png) → [关闭](editor/NoCloud.png) → [恢复](editor/Restored.png) | [公开属性通知、MID 和组件回读](tests/Editor.txt)，[MAE](tests/editor_probes.txt) 分别为 12.6456、4.8697、恢复相对初始为 0。实际视口 1314×567，程序触发编辑器属性变更，未录制鼠标操作，不混入性能样本 |

## 连续镜头与旧缺陷回归

[播放 G1](video/G1_Cumulus.mp4) · [播放 G0 归档](../G0/video/A0_Arc.mp4) · [本次 A0 复跑](regression/video/A0_Arc.mp4) · [录制日志](tests/MovieCumulus.txt) · [编码记录](tests/encode.txt)

- [起点](video/0000.png) → [4 秒](video/0120.png) → [5.33 秒](video/0160.png) → [6 秒](video/0180.png) → [7 秒](video/0210.png) → [8 秒](video/0240.png) → [10.80 秒](video/0324.png) / [10.83 秒](video/0325.png) → [终点](video/0359.png)。路径从低位、侧面上升到俯视，穿行方向由 [A0::Route](../../Source/CloudTools/Public/A0Path.h) 决定。太阳 A 全程固定。
- 录制为本机 DX12 的 `UnrealEditor-Cmd -game -RenderOffscreen` 视口连续 360 张 PNG，固定模拟步长 1/30 秒，按帧序号无间断编码为 1080p、30 fps、H.264 CRF 16，无插帧、合成或额外调色。画面读回会降低采集墙钟速度，播放帧率不代表 GPU 吞吐量。仓库保留视频和上述编码前的原始 PNG 选帧。全帧目录在本机 `Saved/G1/20261230-164350-a8b8170a/Movie/`。
- 对[全部相邻帧](tests/sequence.txt)做 192×108 的亮度差检查，359 对中最大 3.073（第 189 帧），最后 60 帧内峰值 0.842。两个[地面探针](tests/motion.txt)绿色通道 129–132 和 130–131，最大步差均 1，无黑帧。此检查捕获掉帧式大变化，局部闪点需看实际视频。
- 相机上升时低层移过后面的高峰，原点柱与投影在云下分离，俯视后透视关系变化。检查中未见重复的矩形云界、整朵闪断或长拖影。中段顶峰部分出框，云缘可见细颗粒，地面云影仍有轻微折角。保留实际取景与画质，未为连续镜头缩云或拉远相机。
- [同帧原版本](diagnostics/v5_0160.png)和[交付版本](video/0160.png)可见阴影边缘变缓，但明暗交界颗粒仍在。试验过程及影响见[错误与规避](../../docs/错误与规避.md)。阴影只在光线上对细节与消光做艺术化近似，未改原生云影图配置。
- A0 [原始验收](../G0/report.md)与[本次回归](regression/tests/run.json)分开。对比[23 个同名原图](regression/comparison.csv)、[三种遮罩的坐标探针](regression/tests/probes.txt)、[两次](regression/tests/Editor1.txt)[重开](regression/tests/Editor2.txt)和[地面探针](regression/tests/motion.txt)。原材质用途保留，G1 新材质独立设置用途并在绑定前检查。低位至斜视仍使用从入层开始的 14 km 追踪，VRT Mode 1、HZB=1。统计脚本拒绝意外的单独重建 pass。

## 实测性能

**RTX 5060，1920×1080，Medium，100%**。交付版积云相对无云的 GPU 增量中位数为 **4.428 ms**，p95 为 **6.993 ms**，分别比 3 / 4.5 ms 预算多 1.428 / 2.493 ms。FrameTime p95 为 9.389 ms，低于 16.67 ms 参考值。云的独立预算仍超出，未降低画质或改阈值。此项作为 G1 的实测记录，G6 未执行。

### 五组同路径结果

每格依次为**中位数 / p95 / 最大值**，单位 ms。末列为 UE 本地视频内存读数的最大值，单位 MiB。点击组名可下载压缩原始表。

| 组别 | GPU 整帧 | 逐帧减 None | 云事件合计 | 帧间隔 FrameTime | 显存峰值 |
|---|---|---|---|---|---|
| [None](perf/None.csv.gz) | 1.686 / 2.796 / 4.265 | 0 / 0 / 0 | 0 / 0 / 0 | 3.012 / 3.879 / 6.766 | 429.9 |
| [Arc](perf/Arc.csv.gz) | 3.620 / 4.819 / 6.873 | 1.923 / 3.129 / 5.160 | 0.734 / 2.157 / 3.120 | 4.090 / 5.633 / 6.681 | 436.7 |
| [MatchedArc](perf/MatchedArc.csv.gz) | 5.025 / 6.764 / 8.761 | 3.315 / 5.041 / 7.027 | 2.618 / 3.874 / 5.455 | 5.574 / 7.386 / 10.036 | 437.7 |
| [Legacy](perf/Legacy.csv.gz) | 3.799 / 5.547 / 7.105 | 2.106 / 3.844 / 5.504 | 1.115 / 2.759 / 5.254 | 4.363 / 6.241 / 7.647 | 436.6 |
| [Cumulus](perf/Cumulus.csv.gz) | 6.175 / 8.774 / 11.245 | 4.428 / 6.993 / 9.483 | 3.811 / 6.443 / 8.323 | 6.694 / 9.389 / 11.967 | 436.7 |

- **材质成本**。按同一轮、同一 A0 帧号直接相减再统计。Cumulus 减 Legacy 为 2.562 / 5.018 / 8.040 ms。MatchedArc 减 Arc 为 1.590 / 3.511 / 4.686 ms。两对均保持各自的输入形状和层厚，渲染后的实际覆盖与透射会随材质变化。Cumulus 减 Arc 为 2.729 / 5.456 / 8.828 ms，包含整个外观改变。
- **主要开销**。Cumulus 的 GPU/VolumetricCloud 为 3.666 / 6.316 / 8.207，GPU/VolumetricCloudShadow 为 0.067 / 0.079 / 1.566，GPU/VolCloudComposeOverScene 为 0.048 / 0.054 / 1.177。先逐帧相加再统计合计，不能相加各项 p95。共享天空捕获事件 0.016 / 0.147 / 0.982 单列，未重复计入。无法从这些时间单独推断每级噪声、散射或自阴影各自的成本。
- **机位影响**。将每次轨迹分成四段，0–89、90–179、180–269、270–359 帧相对 None 的中位增量为 3.736、3.848、6.157、5.004 ms。开销较高的是越过侧面向下看的一段。未通过改变起止点来缩小测量范围。

独立 A0 复跑时，原生云相对无云的 GPU 增量中位数 / p95 为 3.820 / 5.597 ms，旧弧形为 0.846 / 2.443 ms。G1 图内旧弧形则为 1.923 / 3.129 ms，两个批次该组云事件合计的中位数接近（0.727 和 0.734 ms），整帧差仍有变化。这些是分进程采集的结果，差异成因未隔离。表内使用同一批次的无云对照，不拿其他批次替换。

### Cumulus 各轮

| 轮次 | GPU 整帧 | 逐帧减 None | 云事件合计 | 帧间隔 |
|---|---|---|---|---|
| 1 | 6.164 / 8.533 / 10.481 | 4.442 / 6.729 / 8.744 | 3.780 / 6.085 / 7.146 | 6.800 / 9.167 / 10.715 |
| 2 | 6.186 / 9.182 / 11.245 | 4.461 / 7.412 / 9.367 | 3.904 / 6.800 / 8.323 | 6.669 / 9.611 / 11.938 |
| 3 | 6.190 / 8.694 / 11.230 | 4.368 / 6.927 / 9.483 | 3.799 / 6.388 / 7.710 | 6.668 / 9.322 / 11.967 |

### 测量方法与追溯

1. UE 5.9.0 CL 61469031，Win64 Development Editor 的独立游戏进程，D3D12 SM6，桌面 RTX 5060，8151 MiB，驱动 596.49，功耗上限 145 W。[计时日志](tests/PerfCumulus.txt)回读的 34 项 CVar 与 [G0](../G0/tests/PerfArc.log)一致。TAA，手动曝光偏移 −14 EV，关闭物理相机曝光、自动曝光、动态分辨率、垂直同步、帧率上限、Bloom 和运动模糊。原生层入层后最多 14 km，阴影 15 km，停止透射率 0.005，采样倍率 1，主射线和阴影有效上限 96 / 10，VRT 1，Upsampling 4，反射和阴影等设置见[冻结表](../../docs/技术决策.md)。
2. 每组新开进程，64 帧引导后执行三对「360 帧暖机 + 360 帧计量」，固定步长 1/30 秒，每组原始表 2252 行数据。按 A0/Frame 选取 424–783、1144–1503、1864–2223，共 1080 帧。保留完整原始计时含暖机和尖峰。p95 取升序第 ⌈0.95n⌉ 项。逐帧 GPU 差含未单列的工作和进程间波动。各轮在组内连续，未隔离其他桌面程序。不能把跨进程变化全归于材质。
3. Cumulus 暖机至结束的 [nvidia-smi](perf/Cumulus_device.csv) 共 58 个采样，P0 / P1，功耗 40.89 / 123.15 / 127.06 W，显卡温度 56 / 66 / 68 °C，整卡显存 5133 / 5159 / 5234 MiB，依次为最小 / 中位 / 最大。整卡数据包含其他进程，不等于 UE 的 GPUMem/LocalUsedMB 或云独占内存。
4. [五组汇总](perf/summary.csv) · [原表哈希与硬件采样区间](perf/source.json) · [归约代码](../../Tests/metrics.py) · [A0 复跑数据](regression/perf/summary.csv)。压缩 CSV 仅对最后一行元数据中的本机路径和登录标识脱敏，数值行保留。日志为命令、参数回读、测试结论、全部警告和退出信息摘录。原始启动与构建输出保留在本机 Saved 目录。
5. [被测版本](tests/run.json)为 `a8b8170a9ac73165da5dfdb20e0f5931c8f17667`，含[干净构建](tests/build.txt)、[执行顺序](tests/runner.txt)、[编辑器](tests/Editor.txt)、[原始静帧](images/)与[录像](video/)。[A0 回归](regression/tests/run.json)对应相同渲染代码。后续 `f6196c40cc5c1de280d707e71f86a48c3813cf7b` 只修正交互 tour 启动的视野，未改运行时代码、地图、材质或批量采集。[验收入口](../../docs/G1积云说明.md) · [交互启动复测](tests/Tour.txt) · [SHA-256 清单](SHA256SUMS.txt)。
