# 传奇车系列

在车库选「F1 历代最强年车型」，确认后选择「传奇车系列」。进入车型列表后可切换两位车手的历史号码，或输入自定义号码。历史名字只标记车号。驾驶员使用本游戏的通用头盔和服装。

本组允许四车跨代同场。超过四辆时会复用车型，自动分配不重复的车号。2020 和 2025 赛季继续使用各自的同年车队。

## 驾驶差异

| 赛车 | 车手号码 | 发动机与传动 | 游戏内动力与能量 |
|---|---|---|---|
| 1988 迈凯伦 MP4/4 | 12 塞纳，11 普罗斯特 | Honda RA168E，1,494 cc 双涡轮 V6，6 速 | 约 511 kW，12,300 rpm，换挡动力中断约 188 毫秒。重新踩下油门时需要等待增压建立。 |
| 2004 法拉利 F2004 | 1 舒马赫，2 巴里切罗 | Ferrari 053，2,997 cc 自然吸气 V10，7 速 | 18,300 rpm 时达到 636 kW。干胎有四道纵向沟槽，尾翼固定。 |
| 2013 红牛 RB9 | 1 维特尔，2 韦伯 | Renault RS27，2.4 L 自然吸气 V8，7 速 | 内燃机约 559 kW，KERS 60 kW，每圈最多 400 kJ。用满约 6.67 秒。抬油时排气导流减弱。 |
| 2018 法拉利 SF71H | 5 维特尔，7 莱科宁 | Ferrari 062 EVO，1.6 L 涡轮 V6，8 速 | 内燃机标定 552 kW，MGU-K 120 kW。每圈电池向电机最多释放 4 MJ，制动回收至电池最多 2 MJ，另计 MGU-H 能量路径。 |

在具备电能系统的两台车上，按住空格或 G920 的 A 请求放电。RB9 右下角 KERS 条显示本圈还能全功率放电的秒数。低于或等于 2 秒时显示为琥珀色，放电期间仍显示闪电效果。按 H 或 G920 十字键右可查看电池电量和本圈余下的 kJ。制动回收只补电池，已用掉的单圈额度要过计时线才会恢复。 车队无线电按发话时的储能、单圈余量和 60 kW 上限计算秒数，实时表可能随操作继续变化。两台早期赛车没有额外电机扭矩。换挡方式沿用玩家设置，MP4/4 的车内动作采用右侧挡杆，键盘和方向盘拨片均可操作。

## 规格和取舍

* [本田 MP4/4 馆藏资料](https://global.honda/en/F1/machine/1988_McLarenHondaMP44/)给出的轴距为 2,875 毫米，前后轮距为 1,824 和 1,670 毫米。引擎标定按 685 hp 换算。车库展示 540 千克，物理计算额外计入假设的 70 千克车手质量。[本田技术回顾](https://global.honda/en/technical-review/PDF/F1-SP2/F1-SP2e.pdf#page=20)解释了早期最低车重与含车手车重的区别。
* [法拉利 F2004 档案](https://www.ferrari.com/en-EN/formula1/f2004)给出发动机功率、转速和含车手质量 605 千克。[发布资料](https://au.motorsport.com/f1/news/ferrari-launches-f2004-at-maranello/1108359/)给出的轴距为 3,050 毫米，前后轮距为 1,470 和 1,405 毫米。干胎沟槽参照 [2004 赛事规则存档](https://www.jomenvisst.de/fia/2004SportingRegulations/F1ReglementSportif-a_2004.pdf#page=10)。
* [红牛 RB9 车队档案](https://www.redbullracing.com/int-en/cars/rb9)给出的 750 hp 对应约 559 kW，最高转速为 18,000 rpm。[2013 FIA 技术规则](https://www.fia.com/sites/default/files/regulation/file/2013%20F1TECHNICAL%20REGULATIONS%20-%20PUBLISHED%20ON%2004.07.2013.pdf)规定不含燃油的整车最低质量为 642 千克，并限制每圈 KERS 的输出。变速箱和车轮参照 [RB9 规格表](https://www.f1technical.net/f1db/cars/995/red-bull-rb9)。模拟采用 3,100 毫米的估算轴距。可用储能窗口和每圈回收预算各按 400 kJ 建模。
* [法拉利 SF71H 档案](https://www.ferrari.com/en-EN/formula1/sf71h)给出 733 千克含车手质量和 8 个前进挡。电机规则参照 [FIA 2018 附录 3](https://www.fia.com/sites/default/files/1-2018_technical_regulations_2017-12-19_0.pdf#page=105)。内燃机功率采用[公开估计](https://www.ultimatecarpage.com/spec/7046/Ferrari-SF71H.html)。使用 [Autosport 的轴距分析](https://www.autosport.com/f1/news/the-secret-behind-floor-tunnels-on-ferraris-sf71h-2018-f1-car-5320906/5320906/)所列的 3,678 毫米。游戏换挡转速按有效功率区设置，低于规则的 15,000 rpm 上限。

发动机曲线、传动比、增压时间、换挡中断、摩擦和空气动力参数均为本作调校。燃油质量按固定工况处理。各年代沿用本作的天气、轮胎选择、比赛安全规则和驾驶辅助开关。DRS 采用所选赛道在本作中的区域，按检测点、圈数、天气和制动自动控制。模型依据公开尺寸和实车外观自行构建，涂装保留队色与本作标识。引擎声由现有授权声层和按转速、燃烧频率生成的声音合成。

## 驾驶舱

- MP4/4 在三辐方向盘后保留固定的琥珀色数字仪表和右侧换挡杆。[迈凯伦车队的仪表回顾](https://www.mclaren.com/racing/heritage/hidden-details-2459762/)说明了当时从机械表向数字仪表的演进。游戏中拨片或按键触发换挡后，右手先接触球头，挡杆经过空挡再进入下一挡。动力中断时长和手回到方向盘所需的时间分别计算。
- F2004 使用随方向盘转动的浅色液晶屏和分组旋钮。参照 [2005 年拍摄的藏品照片](https://www.flickr.com/photos/rathsack/53504719)和 [Autosport 的驾驶舱技术回顾](https://www.autosport.com/general/news/technical-knockout-5077195/5077195/)。
- RB9 在座舱前沿固定显示器，方向盘中央布置五个旋钮。可对照 [新加坡 2013 周六的赛场照片](https://www.f1technical.net/gallery/2013/singapore-saturday/jm1321se343)。
- SF71H 使用随盘转动的彩色显示器与红色头部保护架。四车均保留游戏分段计时、圈速差、轮胎温度配色和换挡提示。仪表内容、旋钮和按键根据游戏操作重新编排。固定仪表在部分转角会被手套遮住，可同时查看右下角的挡位。

## 从追车视角识别四辆车

- MP4/4 使用圆形雨灯、中央尾翼支柱、外露的变速箱壳和两片主要导流板。构造参考 [Morio 拍摄的本田收藏馆底盘 5 号实车](https://commons.wikimedia.org/wiki/File:McLaren_MP4-4_diffuser_Honda_Collection_Hall.jpg)。
- F2004 的上扬排气出口、散热鳃和分区扩散器采用赛季前段的外观。[Atlas F1 赛季技术回顾](https://www.atlasf1.com/2004/nov03/scarborough.html)记录了赛季中的散热部件改动。
- RB9 有排气引导斜坡、尾翼横梁、中央小翼和三列灯珠。布局参考 [赫雷斯测试中的车尾](https://www.f1technical.net/gallery/2013/jerez-f1-test-6/jm1306fe194)及 [Autosport 的侧箱与风道分析](https://www.autosport.com/f1/news/under-the-skin-of-the-red-bull-rb9-5101946/5101946/)。
- 四辆传奇车的雨灯都固定在车尾中央。MP4/4 采用圆形常亮灯，F2004、RB9 和 SF71H 使用不同形状的灯阵。另三代 F1 还有随尾翼变形和脱落的左右端板灯。灯位根据实际游戏网格提取，雾中光晕与路面倒影共用灯珠位置。参考 [F1 关于 2019 年端板灯的规则说明](https://www.formula1.com/en/latest/article/f1-rules-and-regulations-what%27s-new-for-2019.2DIt7TEs9YqI8IY6mEcwsM)与 [FIA 关于 2026 年后灯的技术规定](https://www.fia.com/system/files/documents/fia_2026_f1_regulations_-_section_c_technical_-_iss_19_-_2026-06-25.pdf#page=152)。脉冲频率、光晕范围与积水中的倒影属于本作的视觉调校。
- SF71H 采用双尾翼支柱，中央排气两侧各有一条小管。选择的是上下堆叠方案试验前的外观。可对照 [F1 技术回顾](https://www.formula1.com/it-IT/latest/article/tech-tuesday-analysing-ferraris-airflow-mastery.5ACshiraFyQEkMW8McAaug)。
 
导流面和管路依据公开照片及技术描述制作。隐藏结构、管径和零件厚度等采用游戏中的近似尺寸。没有把参考照片嵌入游戏。
