# UE5 风格化体积云编辑器

独立的 UE5 编辑器插件项目，目标是让场景美术通过笔刷、样条和风格预设创建、保存并复用实时体积云。

## 接手项目

从 [AGENTS.md](AGENTS.md) 开始，完整阅读 [开发路线与验收](docs/开发路线与验收.md) 和 [当前进度](docs/当前进度.md)。以下命令用于确认当前工作区和提交。

```sh
git rev-parse --show-toplevel
git status --short --branch
git log -1 --oneline
```

从 [验收记录](docs/验收记录.md) 查阅实测结果、证据和负责人结论。技术取舍见 [技术决策](docs/技术决策.md)，已知问题见 [错误与规避](docs/错误与规避.md)，回归测试见 [Tests](Tests/README.md)。
