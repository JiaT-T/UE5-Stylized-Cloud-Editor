# UE5 风格化体积云编辑器

当前交付只覆盖 **G0 技术预检与基准**。打开 A0，用同一原生云层对比无云、UE 默认材质和三种世界空间遮罩。橙柱标记世界原点及边界，便于观察视差和投影。

[12 秒移动镜头](Evidence/G0/video/A0_Arc.mp4) · [原图与实测索引](Evidence/G0/report.md) · [验收记录](docs/验收记录.md) · [技术决策](docs/技术决策.md) · [错误与规避](docs/错误与规避.md)

## 本机复核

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

先读 [AGENTS.md](AGENTS.md)、[开发路线与验收](docs/开发路线与验收.md) 和 [当前进度](docs/当前进度.md)，再用 `git rev-parse --show-toplevel`、`git status -sb` 和 `git log -2 --oneline` 核对仓库。等待负责人验收，未授权 G1。
