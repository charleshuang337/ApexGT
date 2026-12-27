# 赛道极速 / APEX GT

![V3.0 · 红牛 RB9 的斯帕实机画面](Images/V300/ApexGT-3.jpg)

## Windows 版 V3.0.2

UE5 单机赛车游戏，收录 61 辆车、31 套赛道布局。支持中文车队电台、键盘、手柄和 G920 方向盘。

**[下载全版本 HTML 讲解（48.2 MB）](https://github.com/charleshuang337/ApexGT/releases/download/v3.0.2/ApexGT-PC-v1.0.0-to-v3.0.2.html)**　·　[查看本版图文指南](Docs/v3.0.2/升级记录-v3.0.2.md)

从 V1.0.0 到 V3.0.2，共 38 个版本、424 张实机图片和约 11 分 28 秒中文合成旁白。下载后用浏览器打开 HTML，点击「从首版听起」或从目录选一版。可以拖动中线对比新旧画面。图片、语音、字幕和实测数据均已内嵌，离线也能看。

**[下载 V3.0.2 累积更新（88.1 MB）](https://github.com/charleshuang337/ApexGT/releases/download/v3.0.2/ApexGT-v3.0.2-Win64-Update.zip)**　·　[SHA-256](https://github.com/charleshuang337/ApexGT/releases/download/v3.0.2/ApexGT-v3.0.2-Win64-SHA256.txt)　·　[发行页](https://github.com/charleshuang337/ApexGT/releases/tag/v3.0.2)

**已装 V3.0.0 或 V3.0.1**　退出游戏，只需下载本次更新包。把 `ApexGT-v3.0.0-Win64` 目录内的内容合并到原游戏目录，替换同名文件。运行原来的 `ApexGT.exe`，确认首页显示 **PC 3.0.2**。

**新安装**　先把两个 V3.0.0 基础包解压到同一位置，再覆盖本次更新包。三个 ZIP 合并为同一个 `ApexGT-v3.0.0-Win64` 文件夹。

[基础包 1/2（1.46 GB）](https://github.com/charleshuang337/ApexGT/releases/download/v3.0.0/ApexGT-v3.0.0-Win64-1of2.zip)　·　[基础包 2/2（2.08 GB）](https://github.com/charleshuang337/ApexGT/releases/download/v3.0.0/ApexGT-v3.0.0-Win64-2of2.zip)　·　[基础包校验](https://github.com/charleshuang337/ApexGT/releases/download/v3.0.0/ApexGT-v3.0.0-Win64-SHA256.txt)

完整安装约 4.54 GB，需要 Windows x64、Microsoft Visual C++ x64 运行库和支持 DirectX 12、Shader Model 6 的显卡。

[快速开始](Docs/v3.0.2/快速开始.txt)　·　[G920 方向盘](Docs/v3.0.2/G920操作指南.txt)　·　[V3.0 主要功能](Docs/v3.0.0/升级记录-v3.0.0.md)　·　[试玩协议](Player-Terms.txt)

### 暖胎后回到自己的发车格

在「赛道学习准备 → 赛前设置」中点击顶部的「正赛暖胎圈」，或按键盘、G920 的 **X**。保存后选独立正赛或完整比赛。默认自动预热，开启后可以自己跟车暖胎。暖胎圈不计入正赛，末段由系统接管对位。需要跳过可按 **P → End**，或在 G920 的 **MENU** 里选择。

按 **H** 或方向盘十字键右查看四轮。斯帕 20 车实测中，W11 完成暖胎后中性胎约 87°C，全雨胎约 60°C。保留实际胎温、磨耗和电池余量，熄灯前单独核算第一圈的放电和回收额度。

| 斯帕 · 归位与发车胎温 | 传奇车系列 · 同款 RB9 车阵 |
| --- | --- |
| ![发车时四轮适温](Images/V302/Lights.jpg) | ![同款传奇赛车发车](Images/V302/Legend.jpg) |

### 方格旗后跑完这一圈

练习计时归零后仍可开到计时线，过线再切到车外，由 AI 继续驾驶。练习和排位里，TR 会提示何时来不及开新圈，时间到仍在计时的车手也会收到提醒。完整比赛中练习受损退赛只结束当前一节，下一节可以驾驶修复的赛车继续。

选定 MP4/4、F2004、RB9 或 SF71H 时，所有对手使用同款赛车，保留各自车号。被套圈、出场和冷却圈的 AI 会判断前后车速和通行空间，安全时可超过明显更慢的对手，仍会为后方飞驰车让行。

| 练习过线 · AI 接管 | FP3 退赛后 · 仍有资格进入 Q1 |
| --- | --- |
| ![计时线后跟车](Images/V302/Finish.jpg) | ![保留排位资格](Images/V302/Practice.jpg) |

想逐站看赛道、座舱和车尾细节，可下载 [V3.0 实机图册（48.5 MB）](https://github.com/charleshuang337/ApexGT/releases/download/v3.0.0/ApexGT-v3.0.0-Guide.zip) 并打开 `实机图册.html`。图册内有 265 张图片，车载参考视频需要联网。

### 四代传奇赛车

按 **J** 打开车库，依次选「F1 历代最强年车型」和「传奇车系列」。可以切换历史车号，也可以自定义号码。选定其中一款后，全场使用这一款车。

| 车型 | 历史车号 | 驾驶特点 |
| --- | --- | --- |
| 1988 迈凯伦 MP4/4 | 12 塞纳、11 普罗斯特 | 1.5 L 双涡轮 V6，六速右手换挡，出弯要给增压留时间 |
| 2004 法拉利 F2004 | 1 舒马赫 | 自吸 V10、七速变速箱、四沟槽干胎 |
| 2013 红牛 RB9 | 1 维特尔 | 自吸 V8、自动 DRS。KERS 每圈最多 400 kJ，右下角显示剩余可用秒数 |
| 2018 法拉利 SF71H | 5 维特尔 | 八速涡轮混动、120 kW MGU-K、MGU-H 与自动 DRS |

| MP4/4 驾驶舱 | F2004 蒙扎雨战 |
| --- | --- |
| ![固定仪表和三辐方向盘](Images/V300/Cockpit.jpg) | ![中央雨灯和轮胎水雾](Images/V300/Monza.jpg) |

全系 F1 重新调整了后轮、底板与扩散器的间隙。四台传奇车保留中央雨灯，较新的车还有随尾翼弯折或脱落的端板灯。[车型参数与实车资料](Docs/v3.0.0/Credits/LegendEngineering.md) 中列出公开规格和模拟取舍。[查看 RB9 的 KERS 余量与数据页示例](Images/V300/Energy.jpg)

### 直接回到车位，回程计入比赛时间

在练习赛或排位赛中按 **T → 4 → 5**，或暂停后按 **B**。G920 按 **MENU**，选择「返回 P 房」再按 **A**。画面直接切到车位，比赛计时按 AI 模拟的回程推进。其他赛车可以继续做成绩，天气、积水与胎况同步变化。

错过入口需要再绕到下一次进站。已在维修通道时只算剩余路程，开始作业后只算剩余工时。当前未完成圈不计成绩，保留已有有效圈。想自己开回去，选择「本圈回 P 房」。正赛仍须实际进站。

| 车队电台 · 选择回站方式 | 斯帕练习 · 错过入口再回站 |
| --- | --- |
| ![进站策略中选择立即返回](Images/V301/Radio.jpg) | ![P 房左上角的用时与行驶距离](Images/V301/Return.jpg) |

[排位赛与方向盘界面](Images/V301/Qualifying.jpg)　·　[查看回站用时的实测对照](Docs/v3.0.1/升级记录-v3.0.1.md)

### 一个周末，自定义七节

从「赛道学习准备」进入「比赛模式确认」，选「完整比赛」。按 **F2** 或 G920 的 **LSB**。三节练习、三轮排位每节可设 1 到 90 分钟，正赛可设 1 到 100 圈。3 到 19 名对手只需选一次，排位逐轮淘汰，正赛全员按排位成绩发车。也可以单独玩练习、排位或正赛。[查看雪邦的自定义日程与发车页](Images/V300/Start.jpg)

| 分节设置 | 中途保存与继续 |
| --- | --- |
| ![练习与排位分别设定，正赛单独调圈数](Images/V300/Schedule.jpg) | ![发车区读取上次存档](Images/V300/Continue.jpg) |

在暂停菜单或 P 房选择「保存并退出游戏」，也可按 **F11**。重启后在首页选「继续比赛」或按 **R**。中途存档只有一份，下次手动保存会覆盖。读档后从暂停或 P 房继续，回溯画面重新积累。第三页的「继续周末」则回到该节开始时。

### 31 条赛道布局

按 **K**，按地区选赛道。2022 至 2026 年的 F1 赛历共覆盖 26 处场地。雪邦以马来西亚大奖赛单独加入，另有滨海湾 2022、巴塞罗那 2022 两套历史布局，以及萨尔特与戴通纳。可选四种固定天气或动态天气，支持夜间驾驶。

| 斯帕 · 红河弯 | 滨海湾 2022 · 浮台 |
| --- | --- |
| ![斯帕红河弯坡度和看台](Images/V300/Spa.jpg) | ![滨海湾夜赛看台、浮台和金沙酒店](Images/V300/Bay.jpg) |

| 2013 · RB9 的剩余放电提示 | 2018 · SF71H 新加坡夜雨 |
| --- | --- |
| ![本圈剩余秒数与电池余量分别显示](Images/V300/KersRadio.jpg) | ![雨天湿地与前车水雾](Images/V300/Rain.jpg) |

### V3.0.2 的 20 车雨战实测

梅赛德斯 W11 完成第十个计时圈后开始降雨。两场都保持 20 辆车在场，进站换上全雨胎，连续跑到第十二个计时圈结束。

| 赛道与视角 | 全程平均 FPS | 转雨后平均 FPS | 转雨后最慢连续 60 帧折算 FPS | 转雨后最慢单帧 |
| --- | ---: | ---: | ---: | ---: |
| 上海练习赛 · 座舱 | 111.15 | 110.76 | 92.81 | 31.97 ms |
| 斯帕正赛 · 车外跟车 | 119.92 | 119.96 | 113.56 | 27.73 ms |

转雨后的 99,426 帧里有 5 帧超过 16.67 毫秒。所有连续 60 帧都在 1 秒内完成。两场合计检查 155,530 个时速至少 200 公里的相邻镜头样本，未检测到机位冻结、短帧突跳或反向位移。

测试机为 i5-10400F、RTX 3060 12 GB、32 GB 内存。1920 × 1080，极致画质，开启自适应稳帧。程序提供驾驶输入，使用离屏渲染，关闭垂直同步和音频输出。实际表现随硬件与设置变化。

[查看暖胎、逐圈帧率与测试范围](Docs/v3.0.2/实测-v3.0.2.md)　·　[测试数据摘要](Docs/v3.0.2/Endurance.json)

### V3.0 基础版的 20 车实测

测试电脑为 i5-10400F、RTX 3060 12 GB、32 GB 内存，输出 1920 × 1080，极致画质、自适应稳帧、离屏渲染，关闭垂直同步及音频输出。测试程序负责驾驶输入。连续驾驶 12 圈，第十圈后转雨，后两圈平均为上海 113.6 FPS、斯帕 118.9 FPS，最慢连续 60 帧折算为上海 91.7 FPS、斯帕 101.3 FPS。个别帧可能较慢，实际体验随硬件、设置和比赛情况变化。G920 做过控制与力反馈信号检查，实体方向盘手感未经本次测试。

[分站实测记录](Docs/v3.0.0/Credits/实机验证.md)　·　[场地资料与车载视频索引](Docs/v3.0.0/Credits/Circuit-References.json)　·　[资料来源和模拟范围](Docs/v3.0.0/Credits/WorldData-300.txt)

本项目为独立制作的非官方赛车模拟。车手姓名标示历史号码，使用通用车手模型。比赛沿用常规大奖赛周末流程。地图数据 © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright)，按 ODbL 1.0 提供。

### 其他版本

[v2.8.8 和 v2.9.0 游戏包及 V3.0 实机素材](https://github.com/charleshuang337/ApexGT/releases/tag/archive-win64-06)　·　[全部发行与归档](https://github.com/charleshuang337/ApexGT/releases)　·　[v2.8.6 和 v2.8.7](https://github.com/charleshuang337/ApexGT/releases/tag/archive-win64-05)　·　[截至 v2.8.5 的演进演示](https://github.com/charleshuang337/ApexGT/releases/download/v2.8.5/ApexGT-History-v2.8.5.pptx)　·　[宣传片与图片恢复](https://github.com/charleshuang337/ApexGT/releases/tag/test-captures-260)

GitHub 自动附带的 Source code 为仓库源码。公开构建说明对应 v2.6.0。新玩家请按页首顺序安装两个 Windows 基础包和更新包。

<details>
<summary>展开历史版本的实机画面、驾驶手册和性能测试</summary>

下列操作和数据对应各自版本。V3.0 的按键、完整比赛与存档方式请参阅[快速开始](Docs/v3.0.0/快速开始.txt)。

## v2.8.5 新增 14 套赛道调校

| 赛前先套用，再微调 | 练习赛回到 P 房，直接换方案 |
| --- | --- |
| ![蒙扎干地推荐调校与参数](Images/Setup285-Monza.jpg) | ![新加坡小雨，G920 在 P 房选择湿地调校](Images/Setup285-Singapore.jpg) |
| 按 **G** 打开赛前设置，再按 **Y** 进入驾驶调校。确认参数后返回赛前设置保存。 | P 房底部的按钮会立即应用并保存，赛车仍留在车位。排位赛开始后调校锁定。 |

选干地或湿地，键盘用 **1 / 2**，G920 用 **LSB / RSB**，手柄用 **LB / RB**。套用后启用模拟驾驶，换挡和驾驶辅助偏好保持不变。轮胎需单独选择。

## AI 过弯和用电有何变化？

AI 入弯时逐渐松刹车，出弯时根据后轮滑移补油。长直道前会考虑晚弯心，额外放电也会参考下一处制动点和剩余电量。积水、胎温和磨耗会影响 AI 与玩家看到的建议线。

| 专业难度，晴天硬胎 | v2.8.4 | v2.8.5 | 单圈缩短 |
| --- | ---: | ---: | ---: |
| 斯帕 | 2:04.666 | 2:03.171 | 1.495 秒 |
| 蒙扎 | 1:37.938 | 1:36.357 | 1.581 秒 |
| 上海 | 1:50.431 | 1:48.917 | 1.514 秒 |
| 铃鹿 | 1:49.534 | 1:47.030 | 2.504 秒 |
| 新加坡 | 1:53.977 | 1:52.678 | 1.299 秒 |

本年 F1 迈凯伦使用默认调校，关闭磨耗与损伤，无其他赛车干扰。离线仿真排除起步圈，每条赛道取连续三个飞驰圈。五条赛道等权平均，AI 每圈快 **1.679 秒**。成绩因难度和车况而异。湿地调校优先考虑稳定性，未必能缩短圈速。

## v2.8.4 交叉线攻防

在斯帕一号弯，红车先在外侧制动，等前车跑宽，再从车尾后方切回内侧。发车区按 **F7** 选择第 4 项，按回车观看或接管，按空格从头驾驶。

[上一版 v2.8.4](https://github.com/charleshuang337/ApexGT/releases/tag/v2.8.4)　·　[历史版本 2.8.2 和 2.8.3](https://github.com/charleshuang337/ApexGT/releases/tag/archive-win64-04)　·　[历史版本 2.7.0 至 2.8.1](https://github.com/charleshuang337/ApexGT/releases/tag/archive-win64-03)

**一条直道，极速争锋。** 在斯帕沿赛车线贴近前车，借尾流缩短距离，向右抽头。等车身完全领先，再回到绿色赛车线。

[![斯帕直道。座舱跟车，抽头超越，再回到赛车线](Images/slipstream.webp)](https://github.com/charleshuang337/ApexGT/releases/download/v2.6.0/ApexGT-v2.6.0-Gameplay-60s.mp4)

*PC 单机赛车游戏，支持简体中文、中文工程师语音、键盘、手柄和 G920。上方动图取自 v2.6.0 宣传片第 11–17 秒，点击可下载 1080p60 完整版。*

[查看三个同步机位的超车时刻](Images/ApexGT-v2.2.0-Pass.jpg)

## 2.6.0 · 三节排位与失控救车

**从发车区到计时线**。用方向键和回车、鼠标或 G920 十字键和 A 操作。选好车辆与赛道后，按画面右下角的红色按钮逐步前进。油门、W 和 N 都不会在菜单里发车。

| 发车区 | 赛道学习准备 | 比赛模式确认 |
|---|---|---|
| ![选车、赛道与设置](Images/flow260_home.jpg) | ![赛前设置、通用设置和演示](Images/flow260_event.jpg) | ![选择排位，核对时长后确认](Images/flow260_qual.jpg) |
| 选好赛车和赛道，进入「赛道学习准备」。 | 设天气、难度和轮胎。可先看演示，再选「比赛模式确认」。 | 选择练习赛、排位赛或正赛，再点「确认开赛」。 |

想单独刷圈，选练习赛。想在车流里抢一圈干净的赛道，选排位赛。用 **− / +** 或 G920 左右拨片调整时长或正赛圈数。练习赛限时不限圈，排位赛有两种时长。

| 排位方案 | Q1 | Q2 | Q3 | 出场 |
|---|---:|---:|---:|---|
| 短程 · 斯帕、戴通纳 | 6 分钟 | 5 分钟 | 4 分钟 | 计时线前错开 |
| 短程 · 萨尔特 | 9 分钟 | 8 分钟 | 7 分钟 | 计时线前错开 |
| 标准 · 全赛道 | 18 分钟 | 15 分钟 | 13 分钟 | 从各自的维修位放行 |

**怎样晋级**。排位赛至少有 3 辆 AI。满编时 12 辆车争 9 个 Q2 席位，6 辆进入 Q3 争夺杆位。只计有效飞驰圈，四轮越界、进站或复位会取消当圈成绩。方格旗出现时可跑完已经开始的有效飞驰圈。每节重新计时，赛道积水继续变化。无有效成绩或已退赛的车辆不能晋级。

| 查看黄线以上的晋级区 | 对照三节成绩，准备正赛 |
|---|---|
| ![斯帕排位计时榜，包含飞驰与冷却圈](Images/qrun260_q1_timing.jpg) | ![同场三轮排位成绩](Images/qrun260_q3_results.jpg) |

按 **Tab** 或 **RSB** 看计时榜。按 **T → 2** 查询最快圈、当前排名及差距。**T → 8** 可放弃飞驰圈转入冷却，也能在出场或冷却时指定下一圈的状态。G920 按十字键上，选择电台最后一项。冷却车避让飞驰车，轮到你让车时工程师会提示方位，操作仍由你掌握。

选「准备正赛」可把名次带回第三页，确认后才发车。如果在 Q1 或 Q2 止步，以当时的完整成绩表排位。发车顺序在本次游戏中保留，换赛道、换车、改号码或改对手设置会清除它。

**晚反打 0.25 秒，会差多少**。下图从相同的 178 km/h、7° 侧滑和初始偏航角速度开始，使用同一套模拟方向盘输入策略，只改变开始纠正的时间。及时修正能把赛车带回路面，晚 0.25 秒则撞上右墙。换一个弯、胎况或操作，结果都会变化。

[![斯帕即时反打与延迟反打的实机对照](Images/Recovery-260.webp)](Images/ApexGT-Recovery-260.jpg)

速度表按赛车相对地面的移动速度读数。横滑时车轮可以倒转，车仍会沿原来的方向滑行。擦墙后保留沿墙速度，正面重撞仍可能退赛。爆胎阻力也随轮下速度改变方向。两车并排进站时，维修区接管会先调整车速，再依次汇入。

标准三节时长参考 [FIA 2026 运动规则 B2.4](https://www.fia.com/system/files/documents/fia_2026_f1_regulations_-_section_b_sporting_-_iss_06_-_2026-04-28.pdf#page=21)，席位数按游戏场地规模调整。驾驶模型参考 [平面车辆动力学](https://www.mathworks.com/help/vdynblks/ref/vehiclebody3dof.html)和 [Chrono 轮胎模型](https://api.projectchrono.org/6.0.0/wheeled_tire.html)。这些工程参数和演示结果仅描述本游戏。

[排位与驾驶测试](Testing.md) · [斯帕六圈对照](Images/ApexGT-Spa-260.jpg) · [12 车干湿地帧时间](Images/ApexGT-FrameTime-260.jpg) · [下载六圈逐帧记录](https://github.com/charleshuang337/ApexGT/releases/download/v2.6.0/ApexGT-v2.6.0-Spa-Frames.zip)

## 2.5.0 · 夜赛、随机天气与换胎决策

| 斯帕 · 雨夜跟车 | 萨尔特 · 499P 座舱 |
|:---:|:---:|
| ![夜间起步，雨雾中跟车](Images/night250_f1rain.jpg) | ![雨夜驾驶舱与灯光](Images/night250_499prainseat.jpg) |

**跑一场夜赛。** 发车区按 **G** 进入赛前设置，选择「环境光照」中的「夜间」。正赛时，「AI 对手强度」就在对手数量下方。三条赛道都布置了夜间照明。封闭式赛车有车灯，方程式赛车依靠赛道灯组。

**让天气随机变化。** 在「赛道天气」中选「动态」，把「天气过程」切到「随机」。按回车或 G920 的 A 保存。赛前只提示当前天气和起步胎，你也可以手动选胎。同场重试保留天气，结束后另开一场会重新生成。

| 赛前天气与对手 | TR 换胎方案 |
|:---:|:---:|
| ![选择随机天气、夜间和对手强度](Images/week250_weather.jpg) | ![磨耗、进站损失和短期换胎方案](Images/week250_plan.jpg) |

**让工程师帮你决策。** 按 T 再按数字，或按 G920 十字键上，选择项目后按 A。

| 按键 | 会听到什么 |
|---|---|
| 1 或 3 | 车损与轮胎。工程师会一起报告胎温、磨耗、受损位置、抓地损失和当前胎种是否合适。 |
| 2 或 5 | 前后车差距与最新单圈比较。优先用实际通过时间差，采样不足时用米数。 |
| 4 | 查看预计寿命、进站时间损失、停车时间和可选方案。按 1、2、3 对应屏幕选项，Esc 关闭列表，驾驶中按 B 取消计划。 |
| 6 | 请求更换前翼。车头结构损伤无法在维修区修复。 |
| 7 | 天气预报、轮胎适配和建议换胎圈次。固定天气也能问，动态天气变化时工程师会主动提醒。 |

**胎耗和雨势一起考虑。** 如果当前胎预计撑不到雨来，TR 会建议先换一套适合短距离的干胎，并告诉你预计何时换半雨胎或全雨胎。你可以提前确定进站圈次。临时检修会保留原定的后续预约。

**退出游戏。** 新版从「设置 → 更多设置 → 退出游戏」进入。G920 可在首页用 MENU 打开设置。确认框默认继续游戏。

### 斯帕第 5、6 圈的画面卡顿

499P 的自动光照会随比赛逐渐进入黄昏。太阳角度降低时，重叠树片反复绘制阴影。新版保留可见的树木、车镜和自动光照，用按实际树形生成的简化轮廓投影。树叶会随风摆动，阴影不会逐片跟随。建议线复用静态坐标，颜色仍依实时车速和抓地力变化。

| 圈次 | 2.4.0 · 1080p 平均 FPS | 2.5.0 · 1080p 平均 FPS | 2.5.0 · 2048×1081 平均 FPS | 2.4.0 超 50 ms | 2.5.0 超 50 ms | 2.5.0 · 2048×1081 超 50 ms |
|---|---:|---:|---:|---:|---:|---:|
| 1 | 82.4 | 99.8 | 96.0 | 0 | 0 | 0 |
| 5 | 52.0 | 96.6 | 92.9 | 587 | 0 | 0 |
| 6 | 38.5 | 95.4 | 91.6 | 537 | 0 | 0 |

用 499P、6 辆标准对手、座舱视角、动态阵雨、全程建议线和极致画质从发车跑到第六圈冲线。三次共 283,559 帧。旧版六圈有 1131 帧超过 50 毫秒，新版两次分别为 0 和 0 帧。第六圈 5700–5800 米处，同分辨率平均帧率从 9.2 提到 82.8。

测试机为 i5-10400F、RTX 3060、32 GB 内存。旧版使用加入计时的独立副本，新版使用 Windows 发行程序。测试按实际时间离屏驾驶，模拟方向盘和换挡，包含实时混音，未连接实体方向盘。电脑配置和后台活动都会影响帧率。

[![斯帕六圈帧时间和分段帧率](Images/ApexGT-Spa-250.jpg)](https://github.com/charleshuang337/ApexGT/releases/download/v2.5.0/ApexGT-v2.5.0-Spa-Frames.zip)

[下载交互曲线和三份逐帧记录](https://github.com/charleshuang337/ApexGT/releases/download/v2.5.0/ApexGT-v2.5.0-Spa-Frames.zip) · [查看测试条件和帧时间](Testing.md) · [开发路线](Roadmap.md)

### 车外视角下的 12 车对照

使用同一辆 F1 在斯帕与 11 辆最高难度对手跑完整圈。1080p 高清画质、模拟驾驶、车外视角，显示四轮遥测和弯道建议线。白天与夜间的同天气测试采用相同输入和轮胎。

| 光照与天气 | 整圈平均 FPS | P99 帧耗时 | 最长一帧 | 停滞 | 位置突跳 |
|---|---:|---:|---:|---:|---:|
| 白天 · 晴天 | 98.1 | 14.23 ms | 21.70 ms | 0 | 0 |
| 白天 · 大雨 | 76.1 | 16.61 ms | 24.73 ms | 0 | 0 |
| 夜间 · 晴天 | 95.7 | 14.27 ms | 27.16 ms | 0 | 0 |
| 夜间 · 大雨 | 74.3 | 16.97 ms | 22.20 ms | 0 | 0 |

[查看 2.4.0 和 2.5.0 的干湿地逐段对照图](Images/ApexGT-FrameTime-250.jpg)

## 2.4.0 · 座舱视野、换挡与进站

[![上一版和本版的 GT86 与 NASCAR 座舱](Images/ApexGT-Cockpit-240.jpg)](Images/ApexGT-Cockpit-240.jpg)

**先试 GT86。** 在发车区按 J，选 JDM 和 Toyota GT86。驾驶时按 C 或 G920 的 Y 进入座舱，按 I 或方向盘 A 打开建议线。16 辆公路车保留圆盘，抬高视点并降低盘沿。F1、F2、耐力原型和 NASCAR 使用低上沿的竞技方向盘。

**听见换挡时机。** 在 F9 控制页选择手动挡。红黄慢闪时准备升挡，蓝白快闪时到达转速上限。维持油门会听到断续的点火声，收油或升挡就会消退。G920 的右拨片默认升挡，左拨片降挡。升挡灯显示在虚拟方向盘和右下仪表，实体 G920 没有转速灯带。

[打开 37 辆车的离线试听包](https://github.com/charleshuang337/ApexGT/releases/download/v2.4.0/ApexGT-v2.4.0-Engines.zip) · [实机灯光对照](Images/ApexGT-Rev-240.jpg) · [声源及许可](Credits/Limiter-Credits.txt)

试听页可以记下一辆车做对照，也可以点波形直接跳到升挡或断油。游戏采用 20 份高转录音作为声源，13 辆以同车系录音为主，24 辆使用相近声源。断油节奏跟随游戏转速合成，不代表真实车辆的发动机标定。

**雨什么时候来，路面什么时候干？** 发车区按 Y，选「动态」和天气过程。TR 会报预计降雨、转大雨或停雨时间，并单独估计赛车线何时湿滑、积水或转干。按 T 再按 7，或用 G920 十字键上打开电台，选「天气预报」按 A。查询不会改变进站预约。固定天气下不显示雷达。

**直接驶入维修区。** 电脑会接管转向和限速，停车时方向盘回正，驶离时按路线反打。四位技师抱着新胎迎车，交接后带走旧胎。没提前通知会多等 1 至 3 秒。提前按 B 或十字键下可以预约。

| 方向盘电台与天气雷达 | 技师抱胎迎车 |
|:---:|:---:|
| ![天气雷达](Images/rim240radmenu.jpg) | ![临时进站](Images/bay240late.jpg) |

### 本版 12 车高速车外视角

| 斯帕整圈 | 平均帧/秒 | 250 km/h 以上帧/秒 | P99 帧耗时 | 超过 50 ms 的帧数 | 停滞 / 位置突变 |
|---|---:|---:|---:|---:|---:|
| 晴天 · 软胎 | 92.0 | 92.9 | 15.1 ms | 0 | 0 / 0 |
| 大雨 · 全雨胎 | 72.1 | 73.5 | 17.3 ms | 0 | 0 / 0 |

上表取首轮数据。晴天首轮有 5 帧超过 25 毫秒，另两轮分别有 6 帧和 0 帧。在同一段高速区复测，未重复出现首轮的长帧。[查看三次完整结果](Testing.md)

在 i5-10400F、RTX 3060、32 GB 内存上用 1080p 高清画质测量。车外视角打开抓地遥测和弯道建议线，固定时间步宣传片不计入上表。实测会受后台负载和设备影响。方向盘测试使用模拟输入，尚未在实体 G920 上复测。

[![斯帕 12 车干湿地帧时间对照](Images/ApexGT-FrameTime-240.jpg)](Testing.md)

## 2.3.1 · 满编比赛性能

[![斯帕 12 车干湿地帧耗时](Images/ApexGT-FrameTime-231.jpg)](Testing.md)

高速弯与下压力的变化延续 2.3.0。四轮联合滑移、胎温和差速器改由编译后的 C 代码求解，建议线复用固定的路面几何。前方路段的可用抓地、制动和颜色仍按当前轮胎与水膜重新计算。物理更新保持 120 Hz。

| 满编实测 | 2.3.0 | 2.3.1 |
|---|---:|---:|
| 晴天 · 平均帧/秒 | 60.5 | 88.1 |
| 晴天 · P99 帧耗时 | 23.1 ms | 15.6 ms |
| 晴天 · 250 km/h 以上平均帧/秒 | 62.1 | 89.5 |
| 晴天 · 超过 50 ms 的帧数 | 0 帧 | 0 帧 |
| 大雨 · 平均帧/秒 | 46.7 | 69.4 |
| 大雨 · P99 帧耗时 | 29.5 ms | 19.5 ms |
| 大雨 · 250 km/h 以上平均帧/秒 | 47.2 | 70.5 |
| 大雨 · 超过 50 ms 的帧数 | 1 帧 | 0 帧 |

Windows 发行版离屏运行。斯帕整圈、车外视角、12 辆 F1、全程打开抓地遥测和弯道建议线。测试机使用 i5-10400F、RTX 3060 和 32 GB 内存，高清画质、1920 × 1080、120 帧上限。两版采用相同的测试车手和 AI 难度。P99 表示 99% 的帧耗时不超过该值。真实帧率受电脑和后台负载影响。

用同一条 6,814 帧的方向盘和踏板输入复跑，除帧耗时外，两版保存的车辆和操作遥测逐帧一致。顶部提示遇到没有额外弯速限制的路段，会显示「高速弯」，避免把车辆上限误读成建议速度。

[![雷迪永实机关卡中的高速弯提示与四轮负荷](Images/rimforcehill.jpg)](Testing.md)

## 在斯帕找出轮胎的极限

发车区选择 **F1**，按 **F6** 或 G920 的 **LSB** 切到模拟驾驶。在赛道上按 **H** 或方向盘**十字键右**，打开四轮抓地。新存档的 F1 默认使用模拟驾驶，已有设置会保留。

[斯帕完整实机圈 · 中文字幕](https://github.com/charleshuang337/ApexGT/releases/download/v2.3.0/ApexGT-v2.3.0-Spa.mp4)　·　[互动曲线和遥测表](https://github.com/charleshuang337/ApexGT/releases/download/v2.3.0/ApexGT-v2.3.0-Grip.zip)　·　[与排位赛对照](Grip.md)　·　[录像署名](Credits/ApexGT-v2.3.0-Spa-Credits.txt)

[![斯帕普洪弯的四轮受力、车速、后轴扭矩与下压力](Images/force23pouhon.jpg)](Grip.md)

在一号弯试试晚一点给满油。在普洪双左弯盯住前轮，看相同转角下，清洁气流、紧跟前车与前翼受损会怎样改变车头的反应。右侧的四个点表示轮胎当前受力，越靠近圆周，留给另一个方向的余量越小。进入滑动区后，受力可能回落。注意轮圈变色和失稳提示。

| 差速锁止分开调 | 被积水削弱的附着 |
|:---:|:---:|
| ![设置加速和滑行差速锁止](Images/rimforcesetup.jpg) | ![全雨胎与轮下水量](Images/force23wetin.jpg) |
| **后轮空转** | **制动回收** |
| ![出弯给油太早](Images/force23spin.jpg) | ![刹车时查看实际回收功率](Images/rimforcebraking.jpg) |

车辆速度、气动负荷和胎温会改变可用抓地。尽量回正再给油，按空格或 G920 的 X 主动请求更多电力。模拟比赛的 AI 也受四轮抓地、后轴扭矩与能量约束。经典驾驶、星辰示范圈和 F7 演示保留原来的驾驶体验。

## 先接手一小段，再跑完整场

在发车区按 **U**，跟着星辰一圈看示范。按 **Enter** 亲自操作当前主题，按 **K** 选择节点。关卡会等你完成实际动作。以 ERS 为例，单独按键无法通关，踩住油门、成功放电后才算完成。只有 F1 会出现这一关。

[2.2 版的六张实机图](Images/ApexGT-v2.2.0-Overview.jpg)　·　[驾驶学院、练习赛与进站实机片段](https://github.com/charleshuang337/ApexGT/releases/download/v2.2.0/ApexGT-v2.2.0-Academy.mp4)　·　[教学界面演变](Images/ApexGT-Academy-220.jpg)　·　[短片署名](Credits/ApexGT-v2.2.0-Academy-Credits.txt)

| 选一段学习 | 看电弧，亲自放电 |
|:---:|:---:|
| ![关卡列表](Images/acadnodes.jpg) | ![实操中的电量和进度](Images/acaders.jpg) |

用 **Tab** 把比赛模式切换到「练习赛」，按 **G** 设置 5 到 90 分钟的时长。练习中不限圈，左上角显示倒计时。按 **Tab** 查看最近八圈和差值。可以在暂停菜单提前结束，只计算完整圈。下图右侧来自戴通纳 5 分钟实测，开启了轮胎磨耗。

| 正在计时 | 练习结束 |
|:---:|:---:|
| ![时钟与最近单圈](Images/stinttable.jpg) | ![练习成绩和分段时间](Images/stintdone.jpg) |

G920 在示范中按 **A** 接手，**VIEW** 选关。选关时 **X** 观看。实操时 **LSB** 重试，**MENU** 暂停，练习赛中 **RSB** 查圈速。

## 看出抓地变化，处理碰撞后的故障

按 **G**、**Y** 打开驾驶调校。选择「模拟」后，可以调整空气动力、平衡、悬架硬度以及前后胎压。按 **H** 或十字键右查看胎体温度、压力和水温。转向反馈根据方向盘行程和前胎状态变化。[查看调校演变](Images/ApexGT-Chassis-210.jpg) · [2.2 版回正信号](Images/ApexGT-G920-220.jpg)

| 调校选项 | 实时数据 |
|:---:|:---:|
| ![调校底盘和两轴胎压](Images/rig210setup.jpg) | ![车辆数据](Images/rig210tele.jpg) |

前翼损伤达到 25% 时，TR 提醒进站并准备新翼。轻伤也能按 **T** 再按 **6** 提前要求更换。散热回路受损后，长时间重油门可能导致过热、限功率和退赛。可以先松油降温，再进站检修。检修散热另加 4.2 秒，车头结构损伤保留。

| 碎片随碰撞抛出 | 车组检修散热回路 |
|:---:|:---:|
| ![撞击碎片](Images/faultchip.jpg) | ![车组检修散热](Images/faultservice.jpg) |

所有画面来自游戏。为了便于对照，截图和短片使用预设的起始位置、车速、损伤和轮胎状态。拼接了不同场次和工序，音轨包含原创配乐与实机声音。[宣传片署名与许可](Credits/Trailer.txt)

## 选好音乐，再上赛道

[![发车区与赛道路线](Images/dashboardbg.jpg)](https://github.com/charleshuang337/ApexGT/releases/download/v2.0.0/ApexGT-v2.0.0-Radio.mp4)

[看主菜单与驾驶电台实机片段](https://github.com/charleshuang337/ApexGT/releases/download/v2.0.0/ApexGT-v2.0.0-Radio.mp4) · [对照改版前后](Images/ApexGT-Radio-200.jpg) · [原创音乐说明](Credits/Music-Credits.txt) · [影片署名](Credits/ApexGT-v2.0.0-Radio-Credits.txt)

按 **F10** 打开「音乐与电台」。主菜单和驾驶各有独立开关、音量和选曲，首次使用时均关闭。菜单有 3 首曲目，车载电台有 4 个频道、8 首曲目。11 首原创器乐总长约 20 分钟，无需联网。TR 说话时会自动压低音乐音量。

| 主菜单音乐 | 车载电台 |
|:---:|:---:|
| ![波形与曲目选择](Images/jukeboxmenu.jpg) | ![驾驶电台与曲目列表](Images/jukeboxrace.jpg) |

驾驶时用 `[` 或 `]` 切歌，反斜杠键开关音乐。**M** 切换总静音。G920 在发车区按 **RSB** 打开音乐页，行驶中按 **MENU**，选择「音乐与电台」。

## 看台与赛道工作站

按 **F5** 进入摄影模式，再用 **F3** 开始参观。按 **C** 在看台、工作站、维修区、观赛平台和赛道视野之间切换，按 **F6** 保存照片。G920 拍摄时用 MENU 切换场景，Y 换机位，A 拍摄。

| 赛道工作站 | 车库外准备 | 戴通纳内场 |
|:---:|:---:|:---:|
| ![蓝色套圈信号](Images/postspablue.jpg) | ![车组和摄影师](Images/paddocksarthe.jpg) | ![车库上方的观赛平台](Images/clubdaytona.jpg) |

三条赛道有 76 个工作站，工作人员、摄影师和来宾分别建模。近距离争夺和超车会引起局部欢呼。信号灯、观众和播报都跟随比赛时间。场景依据本作赛道设计。[人物模型来源](Credits/Crowd-Credits.txt) · [1.9 赛场细节对照](Images/ApexGT-Trackside-190.jpg)

## 天空和雨后反光

![同一处积水修复前后的对比](Images/ApexGT-Wet-Road-200.jpg)

云层随模拟时钟漂移。黄昏可以看到近处暖色太阳光和远处的雾气。雨天的水膜使用周期连续的纹理，图中的对照取自同一台车、同一机位和同一车速。

## 从维修区带一副新前翼回来

[![两名技师把新前翼对准车头](Images/wingfit.jpg)](https://github.com/charleshuang337/ApexGT/releases/download/v1.8.1/ApexGT-v1.8.1-PitLane.mp4)

[观看 25 秒进站实机](https://github.com/charleshuang337/ApexGT/releases/download/v1.8.1/ApexGT-v1.8.1-PitLane.mp4)　·　[同一时刻看两个版本](Images/ApexGT-PitLane-181.jpg)　·　[短片署名](Credits/ApexGT-v1.8.1-PitLane-Credits.txt)

在斯帕巴士站或勒芒福特弯前靠右，戴通纳四号弯后靠左。沿着白色标线驶入，车队会接管限速和停靠。也可以提前按键盘 **B** 或方向盘十字键下预约。没打招呼就进站，工程师会提醒，车组准备需要多等 1 至 3 秒。

| 进站安排 | 已预约的停车时间 | 怎么操作 |
|---|---:|---|
| 更换四条轮胎 | 2.6 秒 | 停车前按 **V** 或十字键左选胎 |
| 换胎并更换前翼 | 10.4 秒 | 按 **T** 再按 **6**，或用十字键上打开电台，选择「要求更换前翼」后按 A |

前翼损伤达到 25% 时，工程师会主动提示并安排更换。是否驶入维修区仍由车手决定。车头结构损伤会保留。在跟车镜头下停稳，可以看到轮胎离车、前翼拆装和锁紧检查。

## 试一圈小雨

在发车区打开「赛道天气」选择「小雨」。推荐绿色 **I 半雨胎**，也可以自行选胎。起步、轮下水量、AI、两种示范圈和建议走线都使用这套条件。小雨单独记录圈速。想看排水，按 **F4** 切前轮，或按 **Shift + F4** 切左后轮。

| 赛前选胎 | 后轮排水 |
|:---:|:---:|
| ![小雨和绿色半雨胎](Images/drizzlesetup.jpg) | ![雨战后轮水雾](Images/wetlabrear.jpg) |

[放大对比轮胎水幕、湿路和雨刷](Images/ApexGT-Rain-180.jpg)

## 先把方向盘调顺手

[下载 2.2 版 G920 离线转向预览](https://github.com/charleshuang337/ApexGT/releases/download/v2.2.0/ApexGT-v2.2.0-G920.zip)，解压后用浏览器打开 `index.html`。选车后拖动虚拟方向盘的角度滑块，比较 360° 和 320° 的前轮响应。页面下方可以按帧对照晴雨回正信号、车速和横向位置。全程不连接设备，也不会更改硬件或游戏设置。

启动时识别到 G920，主菜单、驾驶提示、教学语音和电台会使用方向盘按键。中央 **Xbox 键** 切换建议走线，**MENU** 打开比赛菜单。若系统拦截标志键，可用键盘 I 切换走线。**VIEW** 打开控制设置。反馈强度可调至零。前轮滑移、载荷减轻、积水和单侧驶上草地都会改变手感。

| G920 比赛菜单 | 车队电台 |
|:---:|:---:|
| ![方向盘比赛菜单](Images/rimpause.jpg) | ![通过电台选择更换前翼](Images/rimtr.jpg) |

[![雨天驾驶舱，右下角是放电及踏板读数](Images/chargewet.jpg)](https://github.com/charleshuang337/ApexGT/releases/download/v1.7.3/ApexGT-v1.7.3-Cockpit.mp4)

[看车手和拨片实机片段](https://github.com/charleshuang337/ApexGT/releases/download/v1.7.3/ApexGT-v1.7.3-Cockpit.mp4)　·　[查看手部改动](Images/ApexGT-Finger-173.jpg)　·　[方向盘指南](G920操作指南.txt)　·　[从存档找回旧版](Archive/)

按 **F9**，或在发车区按 G920 的 **VIEW**，切换「键盘与手柄」和「G920 方向盘」。两种方案分别保存转向和变速箱设置。方向盘配置可继续使用键盘。开车后按 F9 只显示左下角的实时输入。

| 方向盘与踏板 | 手动挡与自动挡 |
|:---:|:---:|
| ![测试输入的转角和三个踏板读数](Images/padright.jpg) | ![键盘与手柄配置](Images/padkeyboard.jpg) |

F1 与 F2 默认有效总转角为 **360°**，从中心向左或向右各 180°。转向幅度太大时可以选 320°。页面中的 G HUB 总转角请与驱动设置保持一致。两种驾驶模型均可选择手动换挡。默认右拨片升挡，左拨片降挡，支持交换。

- 驾驶中按住 **B** 回溯。菜单里按 B 返回。按住 **X** 后视，按住 **A** 部署主动 ERS，放电时仪表外缘出现蓝色电弧。绿条是油门，红条是制动。
- 按 **Y** 切换视角，按 **MENU** 暂停。十字键上打开 TR，左右选择问题，A 确认。十字键右查看数据，下预约进站，左选胎。
- 按 **F8** 观察拇指如何按键、食指怎样配合拨片。手部近景为临时机位，再按一次即可返回。

| 手部近景 | 拨片背面 | 车手与头盔 |
|:---:|:---:|:---:|
| ![手套与握把](Images/grip_ferrari_rest.jpg) | ![右手食指扣住拨片](Images/knucklesiderightpull.jpg) | ![车手、头盔和进气口](Images/grip_ferrari_helmet.jpg) |

[1.7 的车身与座舱对比](Images/ApexGT-Driver-170.jpg) · [1.7.1 的手部结构](Images/ApexGT-Grip-171.jpg) · [短片署名](Credits/ApexGT-v1.7.3-Cockpit-Credits.txt)

## 从谷底跑上山顶

[![斯帕红河弯、耐力塔和坡顶看台](Images/site_806_0.jpg)](https://github.com/charleshuang337/ApexGT/releases/download/v1.6.0/ApexGT-v1.6.0-Spa.mp4)

在发车区按 **K** 选斯帕，按 **O** 开启星辰一圈，再按 **F3** 切到场边转播。过源泉弯下坡时，左侧看台的屋顶和右侧维修楼先进入视野。接近谷底，抬头能看到耐力塔的大屏幕和坡顶看台。按 **F3** 回到车上，用 **C** 切换座舱或车鼻。

[观看 32 秒斯帕实机片段](https://github.com/charleshuang337/ApexGT/releases/download/v1.6.0/ApexGT-v1.6.0-Spa.mp4)　·　[对照 5 处场景改动](Images/ApexGT-Spa-160.jpg)　·　[地形和植被数据](Credits/Spa-Terrain-Credits.txt)　·　[片段署名](Credits/ApexGT-v1.6.0-Spa-Credits.txt)

| 低角度转播 | 黄昏的耐力直道 | 林间草坡 |
|:---:|:---:|:---:|
| ![从路边看赛车](Images/site_811_5.jpg) | ![黄昏的看台](Images/site_780_0_dusk.jpg) | ![护栏外的草坡](Images/site_3060_0.jpg) |

## 亲自跑一遍宣传片里的对决

在发车区按 **F7** 或手柄 **RB**。左右选择，按 **Enter** 或手柄 **A** 观看。想自己跑，可以从菜单按空格直接驾驶，也可以等前车靠近，再按一次回车接管。**N** 重试，**Esc** 返回。每场采用预设的位置和车速，切镜根据比赛进度触发，成绩不写入个人纪录。

[![斯帕直道、戴通纳倾斜弯道和萨尔特冲线的实战演示](Images/moments.jpg)](https://github.com/charleshuang337/ApexGT/releases/download/v1.5.1/ApexGT-v1.5.1-F7.mp4)

[观看 20 秒游戏内演示](https://github.com/charleshuang337/ApexGT/releases/download/v1.5.1/ApexGT-v1.5.1-F7.mp4)　·　[查看镜头切换前后对照](Images/History/ApexGT-Camera-Cuts.jpg)

| 斯帕 · 抽头超车 | 戴通纳 · 弯中并排 | 萨尔特 · 只差 0.095 秒 |
|:---:|:---:|:---:|
| ![超越前车](Images/momentpass.jpg) | ![留出一辆车的空间](Images/momentbank.jpg) | ![紧跟前车冲线](Images/momentfinish.jpg) |

## 从这里发车（v2.8.5）

下载 **[Win64.zip](https://github.com/charleshuang337/ApexGT/releases/download/v2.8.5/ApexGT-v2.8.5-Win64.zip)**，完整解压后打开顶层的 `ApexGT.exe`。请保留同级的 ApexGT 和 Engine 目录。需要 Windows x64、支持 DirectX 12 和 Shader Model 6 的显卡，以及 Microsoft Visual C++ x64 运行库。解压后可以离线游玩。

首次进入可以观看示范、直接实操、选择关卡或跳过。**Esc** 返回发车区，**U** 重新进入。教学会临时启用辅助转向和自动换挡，退出后恢复正式比赛设置。

| 发车区 | 选择赛道 |
|:---:|:---:|
| ![发车区入口](Images/ready.jpg) | ![三条赛道的实机预览和线路](Images/track.jpg) |
| **首次教学** | **实时车辆数据** |
| ![是否进入新手教学](Images/welcome.jpg) | ![跟随示范车打开数据面板](Images/teachdata.jpg) |

| 目标 | 操作 |
|---|---|
| 选车、选赛道、天气、赛前设置 | J、K、Y、G |
| 确认开赛、油门、制动、转向 | 第三页确认、W、S、A / D |
| F1 部署 ERS | 加速时按住空格，或手柄 X |
| 切换跟车、座舱和车鼻，切换高位和轮侧 | C、F4 |
| 切换建议线、查看四轮及损伤 | I、H |
| 询问车况、比较上圈、选择进站策略 | T 后按 1、2 或 4 |
| 查询天气、适合的轮胎和进站圈次 | T、数字 7 |
| 退出游戏 | 首页 Esc → 更多设置 → 退出游戏 |
| 进入下一页、调整时长或圈数、赛前设置 | Tab、− / +、G |
| 查看排名、选择下一套轮胎、预约或取消进站 | Tab、V、B |
| 回溯、暂停、切换画质、摄影 | 按住 R、Esc、F1、F5 |

## 下雨之后怎么选胎

发车前按 **Y**，或在 **G** 的赛前设置里找到「赛道天气」。点选晴天、阴天、小雨、雨天或动态。选动态后再选择阵雨、晴转雨、先雨后晴或随机，按回车保存。想看到从干地到湿地再转干，可以先试 5 圈阵雨。

| 赛前预计雨量 | 湿地原型车 |
|:---:|:---:|
| ![赛前选动态天气和变化过程](Images/setupfront.jpg) | ![车轮排水和湿路反光](Images/photowetback.jpg) |

小雨或雨后过渡可以用绿色 **I** 半雨胎，深水用蓝色 **W** 全雨胎。按 V 选择，B 预约或取消进站。雨停后常用走线先干，变线时注意轮下积水。

## 在哪里损失时间

- **轮胎**　四轮按各自位置判断沥青、标线、路肩、混凝土、草地、砂石和维修区边道。抓地、滚阻、跑偏、声音和排水都会随接地点变化。[高速轮侧与爆胎对照](https://github.com/charleshuang337/ApexGT/releases/download/v1.5.0/ApexGT-Tyre-Review-150.mp4)
- **车损**　前翼全损会削弱前轴下压力。进站能换翼和换胎，车头结构损伤会保留，严重时会强制退赛。
- **车队电台**　双方都完成同一圈后，前车比你快或慢超过一秒、后车比你快超过一秒，工程师会主动说明。车队也会提示爆胎、前翼受损和进站窗口。
- **最新单圈**　数字 5 播报本人、后车、前车和领跑车的单圈及差值。数字 2 单独询问当前相距多远。

| 单侧压草 | 前翼和车头分别计损 |
|:---:|:---:|
| ![四轮独立地面读数](Images/grassdata.jpg) | ![车损数据及维修建议](Images/wingloss.jpg) |

## 画面演变

24 个 Windows 版本，224 张 1080p 实机截图。解压离线版后打开 `index.html`，选择版本和机位，拖动白线。每个机位有两处细节可以同步放大。

[![各版本同位置与代表画面](Images/History/ApexGT-Evolution.jpg)](Images/History/)

[放大比较树木、看台、车身、水雾和轮胎](Images/History/ApexGT-Details.jpg)　·　[按版本查看完整截图](Images/History/)　·　[下载离线滑动对比页](https://github.com/charleshuang337/ApexGT/releases/download/v2.6.0/ApexGT-Visual-History-v2.6.0.zip)

</details>

## 下载历史版本

[v2.8.5 · 赛道调校](https://github.com/charleshuang337/ApexGT/releases/tag/v2.8.5)　·　[v2.8.4 · 交叉线攻防](https://github.com/charleshuang337/ApexGT/releases/tag/v2.8.4)　·　[v2.8.2 和 v2.8.3](https://github.com/charleshuang337/ApexGT/releases/tag/archive-win64-04)　·　[v2.7.0 至 v2.8.1](https://github.com/charleshuang337/ApexGT/releases/tag/archive-win64-03)

[旧版 v2.6.0](https://github.com/charleshuang337/ApexGT/releases/tag/v2.6.0)　·　[历代画质对比](Images/History/)

[2.5.0 · 夜赛、随机天气与策略](https://github.com/charleshuang337/ApexGT/releases/tag/v2.5.0) · [2.4.0 · 座舱、天气雷达和进站](https://github.com/charleshuang337/ApexGT/releases/tag/v2.4.0) · [2.3.0 实机片](https://github.com/charleshuang337/ApexGT/releases/download/v2.3.0/ApexGT-v2.3.0-Gameplay-60s.mp4) · [2.3.1 · 满编优化](https://github.com/charleshuang337/ApexGT/releases/tag/v2.3.1) · [2.3.0 · F1 抓地与空气动力](https://github.com/charleshuang337/ApexGT/releases/tag/v2.3.0) · [2.2.0 · 驾驶学院与练习赛](https://github.com/charleshuang337/ApexGT/releases/tag/v2.2.0)

[23 版还原工具](https://github.com/charleshuang337/ApexGT/releases/download/v2.6.0/ApexGT-Restore-23.zip) · [单独下载各版游戏](Archive/README.md) · [历史校验值](Archive/SHA256SUMS.txt)

从 1.0.0 到 2.5.0 的历史游戏包都经过回下载、逐文件比对和离线启动检查。解压还原工具并运行 `Restore.cmd`，选择编号即可。它只下载选中的版本，不覆盖已有的还原目录。分享时也可以直接把对应的 Win64 链接发给朋友。

## 公开源码的开发与测试（v2.6.0）

[物理模型与公开资料](Grip.md) · [完整复现步骤](Testing.md)

[画面与驾驶研究](Driving.md)　·　[发行版实测](Testing.md)　·　[v2.8.5 游戏完整性校验](https://github.com/charleshuang337/ApexGT/releases/download/v2.8.5/ApexGT-v2.8.5-Win64.zip.sha256)

以下构建说明和公开源码配套资源对应 v2.6.0。游玩 V3.0.2 请使用页面顶部的基础包和更新包。

配套工程包含 Unreal Engine 5.8 C++ 模块、竞赛逻辑、材质代码、QuickJS-ng 依赖和回归测试。开发者下载 [v2.6.0 源码](https://github.com/charleshuang337/ApexGT/archive/refs/tags/v2.6.0.zip)，将 [Content.zip](https://github.com/charleshuang337/ApexGT/releases/download/v2.6.0/ApexGT-v2.6.0-Content.zip) 解压到工程根目录。确认 `ApexGT.uproject` 同级有 `Content/Drive/simulation.js`。资源包包括已经生成的赛道、赛车、声音和材质。原始建模输入、开发者个人文件、游戏存档与网页项目不在仓库内。

使用 Visual Studio 2022 C++ 工具集、Windows SDK 和 Unreal Engine 5.8，在工程目录运行以下 PowerShell 命令。

```powershell
.\Tools\build-vm.cmd
.\Tools\probe.exe Content/Drive/simulation.js Tools/desktop-suite.js
powershell -ExecutionPolicy Bypass -File Tools/ue.ps1 build
powershell -ExecutionPolicy Bypass -File Tools/ue.ps1 check -Scenario ready+chase+wheelrain
powershell -ExecutionPolicy Bypass -File Tools/ue.ps1 play
```

离屏测试在独立环境里运行。用场景 `controls` 检查键盘、手柄和模拟 G920 导航，`qrun260` 自动跑完整场排位，`qrun260_knockout` 检查被淘汰后能否按名次进入正赛。更多测试请看 [实测报告](Testing.md)。

修改 `Simulation/` 源码时可用 Node.js 22.15 或更新版本安装开发依赖，运行 `npm run build` 重新生成运行时脚本，`npm test` 检查车辆、天气、教程、实战演示、策略、失控恢复和排位。此版本在 `%LOCALAPPDATA%\ApexGT\Saved\Driver.json` 读写。V3.0 使用同目录的 `Driver-v3.0.json`，首次启动时可继承旧版设置与成绩。

这是一款独立制作的非官方赛车模拟。赛车、赛道与性能是游戏近似值。项目和厂商、车队、赛事组织没有官方合作关系。

[试玩协议](Player-Terms.txt) · [游戏署名](Credits/Credits.txt) · [声音来源](Credits/Audio-Credits.txt) · [路面和雨声](Credits/Track-Sounds.txt) · [影片署名](Credits/Trailer.txt) · [实战演示署名](Credits/Interactive.txt) · [第三方许可](Credits/Web-project-notices.txt) · [QuickJS-ng](ThirdParty/quickjs-0.11.0/LICENSE) · [UE 许可](https://www.unrealengine.com/eula/unrealengine)

Apex GT uses Unreal® Engine. Unreal® is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere. Unreal® Engine © 1998–2026, Epic Games, Inc. All rights reserved.
