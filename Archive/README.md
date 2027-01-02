# 赛道极速 · Windows 恢复目录

[当前正式版](https://github.com/charleshuang337/ApexGT/releases/tag/v4.54.1)　·　[下载全版本讲解与实机短片](https://github.com/charleshuang337/ApexGT/releases/download/v4.54.1/ApexGT-PC-v1.0.0-to-v4.54.1.html)

除当前 V4.54.1 游玩版外，公开恢复目录保留以下五个大版本。其他小版本的画面、改动和中文旁白仍可在全版本讲解中查找。

| 版本 | 内容 | 游戏包 | 压缩大小 | 解压大小 | 文件数 |
| --- | --- | --- | ---: | ---: | ---: |
| V1.0.0 | 从斯帕的发车格起步 | [ZIP](https://github.com/charleshuang337/ApexGT/releases/download/archive-win64-01/ApexGT-v1.0.0-Win64.zip) | 0.51 GB | 0.65 GB | 42 |
| V2.0.0 | 发车区也有自己的声音 | [ZIP](https://github.com/charleshuang337/ApexGT/releases/download/v2.0.0/ApexGT-v2.0.0-Win64.zip) | 1.20 GB | 1.34 GB | 60 |
| V3.0.0 | 完整比赛周末与传奇赛车 | [1/2](https://github.com/charleshuang337/ApexGT/releases/download/v3.0.0/ApexGT-v3.0.0-Win64-1of2.zip) · [2/2](https://github.com/charleshuang337/ApexGT/releases/download/v3.0.0/ApexGT-v3.0.0-Win64-2of2.zip) | 3.49 GB | 4.45 GB | 92 |
| V4.0.0 | 东京住宅和多存档 | [1/2](https://github.com/charleshuang337/ApexGT/releases/download/v4.0.0/ApexGT-v4.0.0-Win64-part1.zip) · [2/2](https://github.com/charleshuang337/ApexGT/releases/download/v4.0.0/ApexGT-v4.0.0-Win64-part2.zip) | 3.83 GB | 4.98 GB | 93 |
| V4.50.0 | F1 年度大奖赛 | [1/2](https://github.com/charleshuang337/ApexGT/releases/download/v4.50.0/ApexGT-v4.50.0-Win64-part1.zip) · [2/2](https://github.com/charleshuang337/ApexGT/releases/download/v4.50.0/ApexGT-v4.50.0-Win64-part2.zip) | 3.84 GB | 4.99 GB | 93 |

## 恢复游戏

1. 选一个版本。若有两包，请将两个独立 ZIP 分别解压到同一个新建的空目录，允许合并同名文件夹。
2. 打开该版本的 Win64 文件夹，双击 ApexGT.exe。保留游戏和随包许可的目录结构。
3. [校验清单](SHA256SUMS.txt)列出每一包的 SHA-256。游戏包不含个人存档。各版本的存档兼容性可能不同。

## 使用 PowerShell

把 Restore-ApexGT.ps1 和 ApexGT-Archive-Index.json 下载到同一目录，再用 PowerShell 执行。脚本会检查分包和完整目录。

```powershell
.\Restore-ApexGT.ps1 -Version 4.0 -Destination .\Recovered -CheckOnly
.\Restore-ApexGT.ps1 -Version 4.0 -Destination .\Recovered
```

检查模式只验包。实际恢复不会覆盖已有游戏目录，也不会修改个人存档。
