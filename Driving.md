# 赛道极速 · 画面和驾驶验证

这次复查从三种场景出发。第一种是坐在 F1 座舱里跟车，轮胎和护栏应该传达速度，车手仍能辨认前车和刹车点。第二种是进入湿地时，近处水珠和远处水雾应有不同的轨迹。第三种是撞坏前翼后，在相同车速下，车手能感到前轴抓地发生变化。

## 公开实机参考

- [EA SPORTS F1 25 的 2026 赛季功能说明](https://www.ea.com/sports/news/f1-25-features-deep-dive)和[2026 赛季实机评测](https://www.altchar.com/reviews/f1-25-2026-season-pack-review-a-new-era-of-racing-arrives-with-madrid-and-a-fresh-grid-in-tow-aImtC4W3FWv2)用于核对驾驶位的信息层次。新手教学把电量、车速、轮胎数据和电台分别带进自动驾驶的示范圈。主动 ERS 只在 F1 的课程出现。游戏延续自身的电量和翼面控制规则。
- [Forza Motorsport 开发演示](https://forza.net/news/forza-motorsport-developer-direct)和[湿地实机评测](https://vgtimes.ru/articles/101573-obzor-forza-motorsport.-vse-esche-ne-simulyator-no-uzhe-i-ne-arkadnaya-gonka.html)用于比较车群可见度、场地纵深、草坪和湿地高光。参考范围为公开描述和实机图。这里没有使用商业游戏模型、录像或程序。
- [倍耐力关于 2026 年轮胎的介绍](https://www.pirelli.com/tyres/es-ar/news/2025/12/09/pirelli-presenta-los-neumaticos-de-f1-para-2026-un-nuevo-diseno-del-logotipo-y-nuevos-compuestos)用于核对 18 英寸轮圈和胎宽变化。精确的侧偏刚度、胎体刚度与磨耗曲线仍是本项目的模拟参数。

## 轮速与接地点

模型导出时记录 37 款车各自的四轮位置和半径。计算接地点时使用车身朝向、纵向位置、实际轮距和局部弯曲程度。赛道边缘按与渲染相同的两米分段判断。黄色双线之间保留沥青，维修通道分流和汇入处按侧别取消相应路肩。

| 路面 | 干地基准抓地系数 | 基础滚阻项 | 检查重点 |
|---|---:|---:|---|
| 赛道沥青 | 1.96 | 0.20 | 基准制动和加速 |
| 标线 | 1.59 | 0.22 | 湿地抓地下降 |
| 路肩 | 1.38 | 0.88 | 起伏跟随轮下位置 |
| 赛道外混凝土 | 1.27 | 0.78 | 保留硬地反馈，避免扬起砂石 |
| 维修区边道 | 1.47 | 0.50 | 合流与赛道线衔接 |
| 草地 | 0.53 | 4.90 | 降低牵引，单侧压草时向对应方向偏航 |
| 砂石 | 0.71 | 7.40 | 高速拖滞，低速时保留驶回赛道的能力 |

表中是游戏归一化基准值。实际轮胎力还取决于车型、载荷、纵向与侧向滑移、温度、胎面磨损和积水。砂石对速度的影响与草地不同，两者采用随车速变化的阻力。手动驾驶可以直接感受差异，转向辅助会尝试修正部分偏航。

高速轮胎采用固定轮廓和随实际转角滚动的纹理。低速时可看到旋转轮辐和静止卡钳。在单帧内旋转距离接近轮辐间距时，材质对这一段角度的覆盖率积分。爆胎后 0.21 秒内逐步降低有效半径，胎圈位置保留，橡胶在接地处侧向鼓出。该过程也保存在回溯历史里。

## 车损与车队电台

前翼和车头结构分别计损。单座车前翼全损时，前轴气动项最多减少 73.5%。这是游戏标定，不代表真实赛车测得的损失。机械载荷仍然存在，车身、后翼和其他车轮各自结算。换翼恢复前翼效率，车头结构不会随之恢复。车头等关键部件达到 90% 损伤时强制退赛。

圈速使用最近一个完整单圈，播报到千分之一秒。手动查询和自动提醒用同一计时来源。自动提醒仅比较双方都完成的同圈，前车差值绝对值超过一秒时提醒，后车仅在更快且超过一秒时提醒。

进站窗口根据玩家经过后车当前位置的实际时间估算。无有效记录时不预报。离线模拟 37 款车在三条赛道和五档抓地条件下进出维修区，得出畅通时的换胎损失。临时换翼会增加估计用时，放车等待、堵塞和后车改变配速都会影响结果。

## 直线标定

选择斯帕里程 4,666 米附近接近水平的路面，逐步更新车轮、换挡、空气阻力和加速度。每步将纵向采样位置放回该处，等效于重复同一段路面。使用 120 Hz、干地中性胎、默认自动换挡、ABS 和牵引力控制。测速时采用插值记录跨越速度阈值的时刻。极速为长时间全油门的结果。为防止换挡时误判达到极速，要求低加速度持续至少一秒。

| 车型及参考 | 0–100 参考 / 模拟，秒 | 0–200 参考 / 模拟，秒 | 模拟末速，km/h |
|---|---:|---:|---:|
| [Porsche 911 GT3 RS](https://download.newsroom.porsche.com/dam/jcr%3A1d390f77-93c3-49c0-89c7-634f5f02b26a/S22_3515_en.pdf#page=4) | 3.2 / 3.198 | 10.6 / 10.625 | 295.6 |
| [Porsche 918 Spyder](https://newsroom.porsche.com/dam/jcr%3A7af1ffc6-a30b-4326-bd02-54922fc4e451/2013_Porsche%20AG%20-%20Annual%20and%20Sustainability%20Report%202013.pdf#page=14) | 2.6 / 2.598 | 7.3 / 7.228 | 344.8 |
| [BMW M5 Competition](https://www.press.bmwgroup.com/global/article/attachment/T0295532EN/430426#page=4) | 3.3 / 3.302 | 10.8 / 10.777 | 304.6 |
| [Audi RS 7 Sportback](https://www.audi-mediacenter.com/en/high-performance-at-its-most-beautiful-the-audi-rs-7-sportback-and-the-rs-7-sportback-performance-12082/facts-and-figures-12084) | 3.6 / 3.614 | 12.0 / 11.965 | 303.7 |

这些数值用于调校换挡重叠、起步扭矩和轮上功率。调校和验证使用同一组公开目标，实际比赛会受到坡度、气温、积水和操作影响。表格只覆盖四款公路车的直线工况。F1、原型车和其他车型仍为游戏模型，没有车队私有数据。

## 画面与声音

320 个赛道位置各采集六个世界方向。运行时按车身位置取前后两组采样，并根据观察方向、云量和积水混合。停车摄影仍可使用局部反射探头。移动时不做逐帧的六面渲染。路边观众使用 32 种形体和姿势，每种模型具备三级几何细节，另有空座。蕨类、灌木、草地和混凝土贴图来自 [Poly Haven](https://polyhaven.com/license)，条目见游戏的 Credits 目录。

[挡风玻璃](https://bigsoundbank.com/rain-on-car-windshield-s1295.html)、[车顶](https://bigsoundbank.com/big-rain-on-car-roof-s1294.html)、[轮胎打滑](https://bigsoundbank.com/screeching-tires-4-s2371.html)、[碎石滚动](https://bigsoundbank.com/bike-on-gravel-mtb-2-s1285.html)、[草地](https://bigsoundbank.com/wind-in-tall-grass-s0908.html)和[积水声](https://bigsoundbank.com/rain-on-puddle-s1290.html)是独立的 CC0 音频层。碎石来自自行车轮录音，草地来自风吹高草。游戏按速度、轮下地面和视角混音。

## 2.0 的环境和声音

新一版将晴天和低云的环境采样与缓慢变化的薄云合成。不同太阳高度下调整雾气、天空颜色和车漆明暗。雨战里曾经能看见横跨路面的反光接缝。排除轮迹和屏幕空间反射后，定位到积水起伏纹理没有按每层网格自身的周期重复。现在在两个轴上单独闭合，路面相邻分块也共享同一套表面法线。历代雨中画面可在[全版本讲解](https://github.com/charleshuang337/ApexGT/releases/download/v3.1.0/ApexGT-PC-v1.0.0-to-v3.1.0.html)的「画面对比」里按机位查看。

看台和车组的人物头颈、手部取自 [MakeHuman hm08 的 CC0 网格](https://github.com/makehumancommunity/makehuman/blob/master/makehuman/data/3dobjs/base.obj)。只保留需要的区域，调整比例、顶点色、衣装和动作。[资产许可](https://github.com/makehumancommunity/makehuman/blob/master/LICENSE.ASSETS.md)和[制作说明](Credits/Crowd-Credits.txt)随版本保留。赛道工作站的位置经过行车路线和转播视线核对。赛道建筑、来宾和赛事呈现经过再设计。

[音乐生成程序](Tools/Radio/compose.py)使用确定性音符合成和程序打击乐。以 48 kHz 立体声写出母带后压制成 Ogg Vorbis。播放速度以音频样本计数，独立于示范圈倍速。音乐使用独立的音量和包络控制，TR 开始讲话时短暂压低伴奏。主菜单和车载电台可分别关闭。详见[音乐署名](Credits/Music-Credits.txt)。

## 2.1 的悬架、胎压和空气动力

[弹簧与减振器的分工](https://www.racecar-engineering.com/tech-explained/springs-and-dampers/)用于设计车身俯仰、侧倾和回弹。位置按每辆车的四个轮心计算。模拟驾驶以每秒 120 次更新轴荷转移和每个车轮的路肩响应，弹簧硬度影响压缩和回弹时间。经典驾驶保留较简单的模型。

[分层轮胎温度研究](https://www.iris.unina.it/handle/11588/562754)提供了区分胎面、胎体和内部热量的思路。这里实现简化的热交换与充气压力模型。空转、制动、湿路和换胎会改变数值。轮胎变热后，胎压还有继续变化的过程。爆胎只让对应轮胎迅速失压。

[斯帕和蒙扎的空力设置取舍](https://www.formula1.com/en/latest/article/tech-tuesday-how-the-teams-adjust-from-highspeed-spa-to-even-quicker-monza.LThKnzAdsaT5FlDGve7j3)用于区分可调下压力、前后平衡和直线阻力。尾流减阻与乱流降低附着力分别计算。以 81 m/s 的游戏内台架测试为例，默认设置的前轴气动载荷相当于整车重的 1.412 倍，完全损失前翼后为 0.374 倍。弹簧频率、胎压范围和气动参数都按本作调校。没有使用车队的内部测量数据。

## 2.2 的方向盘、损伤与练习

[罗技 G920 盘面图](https://www.logitech.com/assets/54557/g920-driving-forcetm-racing-wheel.pdf#page=6)标明下方的 Xbox 键。[Windows 设备对照表](https://www.pcgamingwiki.com/wiki/Controller%3ALogitech_G920_and_G29)将此键列为按钮 11。本机 G HUB 接口可枚举到 4 个轴、18 个按钮和一个十字键。程序使用按钮 11 或 MENU，避免把额外的排挡杆输入作为系统键。若系统截获标志键，仍可使用 MENU。

转向信号对照测试固定车速和轮载，逐步增加接触面利用率与滑移，并比较相同轮胎数据在不同有效行程下的输出。系数来自接地点、前轴载荷、滑移、抱死、轮胎损伤和路面。转向行程补偿提高了小角度指令的分辨率。系统沿用 DirectInput 弹簧效果，设置了幅度上限和 150 毫秒失效时间。自动检查仅对合成输入读取软件指令。实物按键和转向感受需要在驾驶台上另行核实。

前翼独立于车头，单独脱落不会触发结构退赛。碰撞碎片有两面外皮和断边，按撞击时的车速、方向、路面坡度与倾角更新抛物线、二次弹跳和落地滑动。回溯可消除或重现同一组碎片。它们暂时只影响画面。散热回路破损后，驾驶负荷、进气速度、降雨与进站停留会影响温度和限功率。检修仅修复回路，保留结构损伤。这些设定是游戏取舍，故障概率和作业时长没有对照厂队数据。

驾驶学院用本机模拟的星辰一圈作为示范。实操根据车辆状态和真实输入判定。限时练习采用同一比赛时钟，回溯时会恢复逐圈记录、轮胎、积水和倒计时。