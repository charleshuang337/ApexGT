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

## 转向与手部操作

玩家的驱动总行程和游戏的赛车转角是分开的。方向盘的原始轴值先换算成转动角度，再去掉中心死区，按有效总转角映射。默认灵敏度 100% 时这一步为线性。轮胎转向在大幅输入和高速时有平滑限幅。界面不写入硬件配置。

设置方式参考了 [Forza 的方向盘调校说明](https://support.forza.net/hc/en-us/articles/21423900676371-Forza-Motorsport-Advanced-Wheel-Tuning)，方程式赛车 360° 预设参考 [EA 的 F1/F2 方向盘行程设置](https://careers.ea.com/able/resources/f1-22/steam/vibration-force)。[罗技 G920 说明书](https://www.logitech.com/assets/54557/g920-driving-forcetm-racing-wheel.pdf)可用于核对物理按键。各类赛车选取的转角和输入曲线均是本作的调校值。

手套的虎口与指节共用一个连续表面。拇指抬起后触及按钮，食指末节围绕拨片转动，手腕跟随转向。造型参考了[赛车手套的外缝线和预弯手指](https://blog.demon-tweeks.com/motorsport/how-to-choose-race-gloves-boots/)和[车队对方向盘按钮及拨片的介绍](https://www.mercedesamgf1.com/news/how-does-an-f1-steering-wheel-work)。赛车服、手套网格和图案单独制作。
