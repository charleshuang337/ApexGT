# 赛道极速 · APEX GT

**一条直道，极速争锋。** 在斯帕跟住前车，借尾流加速，向右抽头。超到第一之后，留出并线空间，再回到绿色赛车线。

[下载 Windows 游戏](https://github.com/charleshuang337/ApexGT/releases/download/v1.4.1/ApexGT-v1.4.1-Win64.zip) · [观看 60 秒实机宣传片](https://github.com/charleshuang337/ApexGT/releases/download/v1.4.1/ApexGT-PhotoFinish-60s.mp4) · [操作说明](快速开始.txt) · [全部版本](https://github.com/charleshuang337/ApexGT/releases)

[![斯帕凯梅尔直道上的超车实机镜头。点击查看完整视频](Images/slipstream.webp)](https://github.com/charleshuang337/ApexGT/releases/download/v1.4.1/ApexGT-PhotoFinish-60s.mp4)

*UE5 单机赛车游戏，支持中文界面、中文车队电台、键盘和手柄。以上动图截自 PC 实机宣传片第 14–20 秒。*

[查看历代画质演变和逐版实机截图](Images/History/) · [放大比较六处细节](Images/History/ApexGT-Details.jpg)

## 第一次上赛道

下载 **Win64.zip**，先完整解压，再运行文件夹顶层的 `ApexGT.exe`。需要 Windows x64、支持 DirectX 12 与 Shader Model 6 的显卡和 Microsoft Visual C++ x64 运行库。玩家可以离线运行，解压后请保留同级的 Engine 和 ApexGT 文件夹。

| 想做的事 | 按键 |
|---|---|
| 选车、选赛道、设置对手和天气 | J、K、G |
| 发车、油门、制动、左转、右转 | Enter、W、S、A、D |
| 直接观看示范圈 | O |
| 切换座舱和车外视角，切换高位和轮侧 | C、F4 |
| 切换建议线，查看轮胎和车损 | I、H |
| 呼叫工程师，预约进站，选择下一套轮胎 | T、B、V |
| 按住回溯，暂停 | R、Esc |
| 切换画质和隐藏界面 | F1、F2 |

下载前请阅读[试玩协议](Player-Terms.txt)。[游戏校验值](https://github.com/charleshuang337/ApexGT/releases/download/v1.4.1/ApexGT-v1.4.1-Win64.zip.sha256)可用于校验文件完整性。存档位于 `%LOCALAPPDATA%\ApexGT\Saved\Driver.json`。

## 三条赛道，37 款赛车

| 比利时 · 斯帕 | 法国 · 萨尔特 |
|:---:|:---:|
| ![斯帕发车区](Images/ready.jpg) | ![萨尔特紧贴冲线](Images/close.jpg) |
| 7.004 km · 长直道与起伏弯道 | 13.626 km · 原型车与耐力赛 |
| **美国 · 戴通纳** | **雨中驾驶** |
| ![戴通纳并排行驶](Images/door.jpg) | ![湿地水雾与雨刷](Images/wiper.jpg) |
| 4.023 km · 高倾角椭圆赛道 | 阵雨、晴转雨、先雨后晴 |
| **轮侧机位** | **进站换胎** |
| ![车轮与湿路](Images/wheelrain.jpg) | ![维修区换胎](Images/pit.jpg) |

晴天和阴天都能用干胎。雨量增加后可换半雨胎或全雨胎。赛车经过会排开路面积水，雨停后常用走线先干。正赛可选 1–20 圈、最多 11 名对手，还可单独计时或观察示范圈。

## 画质演变

[![从首版开始的画面演变](Images/History/ApexGT-Evolution.jpg)](Images/History/)

[按机位对照全部版本](Images/History/) · [放大比较看台、树木、车身、积水和轮胎](Images/History/ApexGT-Details.jpg)

## 开发与验证

这里提供 PC 原生工程、C++ 车辆和画面代码、按 120 Hz 运行的竞赛程序、QuickJS-ng 依赖以及自动检查。资源单独放在 Releases。使用本版本源码时，请配套下载 [v1.4.1 Content.zip](https://github.com/charleshuang337/ApexGT/releases/download/v1.4.1/ApexGT-v1.4.1-Content.zip)，在工程根目录解压，确认 `Content/Drive/simulation.js` 和 `ApexGT.uproject` 同属这个工程。资源包内包含已生成的赛道、车辆、材质、语音和离线速度计划。

Windows 构建使用 Unreal Engine 5.8、Visual Studio 2022 C++ 工具集和 Windows SDK。可在工程目录用 PowerShell 运行以下命令。

```powershell
.\Tools\build-vm.cmd
.\Tools\probe.exe Content/Drive/simulation.js Tools/desktop-suite.js
powershell -ExecutionPolicy Bypass -File Tools/ue.ps1 build
powershell -ExecutionPolicy Bypass -File Tools/ue.ps1 check -Scenario ready+chase+wheelrain
powershell -ExecutionPolicy Bypass -File Tools/ue.ps1 play
```

[实测摘要](Testing.md)包括帧时间、测试条件和宣传片拍摄方法。赛车外形、性能与赛道均是游戏模拟，未使用车队私有遥测或商业游戏资产。本项目与车队、厂商和赛事组织无官方关联。

[游戏署名](Credits/Credits.txt) · [声音来源](Credits/Audio-Credits.txt) · [实机影片署名](Credits/Trailer.txt) · [第三方许可](Credits/Web-project-notices.txt) · [QuickJS-ng](ThirdParty/quickjs-0.11.0/LICENSE) · [UE 许可](https://www.unrealengine.com/eula/unrealengine)

Apex GT uses Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere. Unreal® Engine © 1998–2026, Epic Games, Inc. All rights reserved.
