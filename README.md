# 赛道极速 / APEX GT

**Windows V3.1.0**　·　[下载分包 1／2 · 1.52 GB](https://github.com/charleshuang337/ApexGT/releases/download/v3.1.0/ApexGT-v3.1.0-Win64-1of2.zip)　·　[下载分包 2／2 · 2.08 GB](https://github.com/charleshuang337/ApexGT/releases/download/v3.1.0/ApexGT-v3.1.0-Win64-2of2.zip)　·　[发行页](https://github.com/charleshuang337/ApexGT/releases/tag/v3.1.0)

**[下载全版本讲解 HTML · 54.1 MB](https://github.com/charleshuang337/ApexGT/releases/download/v3.1.0/ApexGT-PC-v1.0.0-to-v3.1.0.html)**　·　[历史版本回滚](Archive/README.md)　·　[快速开始](Docs/v3.1.0/快速开始.txt)　·　[G920 操作](Docs/v3.1.0/G920操作指南.txt)

![法拉利 F40 驶向黄昏中的东京彩虹大桥，V3.1.0 游戏实拍](Images/V310/Bridge.webp)

在斯帕的发车格等五盏红灯熄灭，或从大黑停车区出发，沿着海湾开到天黑。61 辆赛车和公路车可选，支持键盘、手柄和 G920 方向盘。

## 第一次安装

1. 下载上方**两个 ZIP**。分别解压到同一个新目录，合并同名的 `ApexGT-v3.1.0-Win64` 文件夹。下载约 3.60 GB，安装约 4.70 GB。
2. 阅读 [试玩协议](Player-Terms.txt)，打开文件夹最外层的 `ApexGT.exe`。首页左下角显示 **PC 3.1.0**。本版包含完整游戏，无需旧版本或另装 UE 编辑器。
3. 先选车，点「地图选择」或按 **K**。左右选择，回车确认，Esc 逐层返回。方向盘用十字键、A 和 B。

需要 Windows x64、Microsoft Visual C++ x64 运行库，以及支持 DirectX 12 和 Shader Model 6 的显卡。首次启动可继承旧版设置与成绩。新存档使用 `%LOCALAPPDATA%\ApexGT\Saved\Driver-v3.1.json`。

[SHA-256 校验](https://github.com/charleshuang337/ApexGT/releases/download/v3.1.0/ApexGT-v3.1.0-Win64-SHA256.txt)　·　[发行文件清单](https://github.com/charleshuang337/ApexGT/releases/download/v3.1.0/ApexGT-v3.1.0-Win64-files.json)

## 地图选择

| 左侧 · 封闭专业赛道 | 右侧 · 开放世界 |
|---|---|
| ![地图类型选择页](Images/V310/Maps.webp) | ![东京出发点选择页](Images/V310/Origin.webp) |
| 原有 31 个布局仍按 6 个地区分组。选好赛道后进入「赛道学习准备」，选择独立练习、排位、正赛或完整比赛。 | 选择「东京」，点地图上的出发位置，或者按 **L** 从 20 处停车区中选一处。选定方向、车流、时段与天气，按回车自由驾驶。 |

**东京**采用 2025 年 1 月的路网，保留改建前的八重洲线与东京高速道路 KK 线。地面路网一般覆盖出入口周边三到五个街区。支持在 32,285 个道路点位中选择起点，车流可关闭，密集模式同时模拟 19 辆交通车。按 **Tab** 打开地图选目的地，偏离路线后会重新规划。G920 用 **LSB** 切换停车区，行驶中用 **RSB** 打开地图。

| 八重洲线 · 隧道照明 | KK 线 · 夜间跟车 | 湾岸线 · 车外视角 |
|---|---|---|
| ![八重洲隧道](Images/V310/Yaesu.webp) | ![东京高速夜间车流](Images/V310/KK.webp) | ![W11 驶上湾岸线](Images/V310/Bay.webp) |

地理数据来自 [OpenStreetMap 贡献者](https://www.openstreetmap.org/copyright)，采用 ODbL 1.0。地形使用 Mapzen Terrain。局部坡度、层间净空、停车位、建筑高度和交通信号由游戏估算，地图仅供模拟驾驶。[路线和数据说明](Docs/v3.1.0/WorldData-310.txt)　·　[下载东京地理数据库与导出工具](https://github.com/charleshuang337/ApexGT/releases/download/v3.1.0/ApexGT-Tokyo-2025.01-ODbL.zip)

**封闭赛道**按车型前轴、发车线与杆位所在侧摆放车辆。静止发车相邻名次错开 8 米，同列相隔 16 米。暖胎圈末段的停车位置和赛道标线共用同一套坐标。滚动发车使用双列编队。

| 斯帕 · 前轴对位 | 代托纳 · 双列滚动发车 |
|---|---|
| ![W11 对齐发车格](Images/V310/Grid.webp) | ![代托纳滚动起步](Images/V310/Rolling.webp) |

## 从 V1.0 到 V3.1

[下载单文件 HTML](https://github.com/charleshuang337/ApexGT/releases/download/v3.1.0/ApexGT-PC-v1.0.0-to-v3.1.0.html)，用浏览器打开即可离线观看。目录收录 **39 个版本、463 张不同的实机图和约 12 分 9 秒中文旁白**。点「画面对比」，拖动中线查看斯帕发车位置、方向盘握姿、雨战和车组动作的变化。目录可搜索版本号，包括 G920 专版和各次补丁。

想重玩早期版本，可在[回滚目录](Archive/README.md)下载 22 个阶段版，或使用 [Windows 还原工具](https://github.com/charleshuang337/ApexGT/releases/download/v3.1.0/ApexGT-Restore-Milestones.zip)。每个阶段的游戏都能单独安装。17 次补丁的细节与画面保留在讲解中。

[讲解选用的原始图片 · 509 MB](https://github.com/charleshuang337/ApexGT/releases/download/v3.1.0/ApexGT-History-Stills-v3.1.0.zip)　·　[开发测试数据](https://github.com/charleshuang337/ApexGT/releases/download/v3.1.0/ApexGT-Telemetry.zip)

## 东京性能实测

| 场景 | 模拟车辆 | 平均 FPS | 第 99 百分位帧时间 | 最慢连续 60 帧折算 |
|---|---:|---:|---:|---:|
| 台场线雨夜 | 20 | 120.0 | 8.56 ms | 119.7 FPS |
| 八重洲线出发 · 雨夜座舱 | 20 | 119.8 | 8.60 ms | 111.3 FPS |
| KK 线夜间 | 20 | 119.9 | 8.59 ms | 109.1 FPS |
| 地面街区 | 20 | 119.9 | 8.58 ms | 112.8 FPS |
| 湾岸线高速车外 | 1 | 119.9 | 8.41 ms | 117.8 FPS |

在 i5-10400F、RTX 3060、32 GB 内存上使用独立版离屏测试，1920 × 1080、100% 渲染比例、实时混音、自动输入，帧率上限 120。表中选取 7 组中的 5 组，最长单帧 23.26 ms。单车实测最高 267.4 km/h，超过 200 km/h 的 11,192 个相机采样未检测到停顿或跳位。硬件、天气与交通情况会影响实际表现。

## 开发与许可

当前公开的工程源码对应 **V2.6.0**，开发资源也使用这一版。V3.1.0 完整 Windows 游戏请使用本页顶部的两个分包。

[历代耐久测试](Docs/Telemetry/Endurance302.md)　·　[抓地力模型](Grip.md)　·　[驾驶研究](Driving.md)　·　[复现与测试](Testing.md)

配套工程包含 Unreal Engine 5.8 C++ 模块、竞赛逻辑、材质代码、QuickJS-ng 依赖和回归测试。开发者下载 [v2.6.0 源码](https://github.com/charleshuang337/ApexGT/archive/refs/tags/v2.6.0.zip)，将 [Content.zip](https://github.com/charleshuang337/ApexGT/releases/download/v2.6.0/ApexGT-v2.6.0-Content.zip) 解压到工程根目录。确认 `ApexGT.uproject` 同级有 `Content/Drive/simulation.js`。资源包包括已经生成的赛道、赛车、声音和材质。

使用 Visual Studio 2022 C++ 工具集、Windows SDK 和 Unreal Engine 5.8，在工程目录运行以下 PowerShell 命令。

```powershell
.\Tools\build-vm.cmd
.\Tools\probe.exe Content/Drive/simulation.js Tools/desktop-suite.js
powershell -ExecutionPolicy Bypass -File Tools/ue.ps1 build
powershell -ExecutionPolicy Bypass -File Tools/ue.ps1 check -Scenario ready+chase+wheelrain
powershell -ExecutionPolicy Bypass -File Tools/ue.ps1 play
```

离屏测试在独立环境里运行。用场景 `controls` 检查键盘、手柄和模拟 G920 导航，`qrun260` 自动跑完整场排位，`qrun260_knockout` 检查被淘汰后能否按名次进入正赛。更多测试请看 [实测报告](Testing.md)。

这是一款独立制作的非官方赛车模拟。赛车、赛道和性能为游戏近似值，项目与厂商、车队、赛事组织没有官方合作关系。

[试玩协议](Player-Terms.txt) · [游戏署名](Credits/Credits.txt) · [声音来源](Credits/Audio-Credits.txt) · [路面和雨声](Credits/Track-Sounds.txt) · [影片署名](Credits/Trailer.txt) · [实战演示署名](Credits/Interactive.txt) · [第三方许可](Credits/Web-project-notices.txt) · [QuickJS-ng](ThirdParty/quickjs-0.11.0/LICENSE) · [UE 许可](https://www.unrealengine.com/eula/unrealengine)

Apex GT uses Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere. Unreal® Engine © 1998–2026, Epic Games, Inc. All rights reserved.