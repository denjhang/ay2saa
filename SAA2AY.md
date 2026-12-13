# SAM Coupé SAA1099 → AY-3-8910 研究记录

运行 python inventory.py 重建 catalog.csv。脚本针对本目录的磁盘布局，按柱面交错读取两面，沿每扇区末两字节追踪文件。哈希覆盖扇区有效区，含文件头和末尾填充。两张 AY Emulator 各 64 项，同名文件仅 pt3player 有变化。ZX DemoPack 有 67 项，仍是 SAMDOS 目录。YM-Player 外层 ZIP 内的 .dsk 实际也是 ZIP，内含 79 项的 MGT，76 项在文件头后带 LH5 标记。

## 实验

Windows 上运行 python experiment.py，使用系统 tar 在内存中读取 JimPow1.YM 的 LH5 解压结果。YM3b 去掉头尾各 4 字节后是 14 列、4370 帧。按 50 Hz 约 87.4 秒。

ZX DemoPack 的 ay-saa2 去除 9 字节文件头后，偏移 0x133 附近可见 5E 23 56 EB 29 11 00 85 19，即读取周期、乘二并加 0x8500。按装载地址 0x8000，表偏移为 0x500，每项依次为频率字与八度。例，周期 128 对应 DF 04。实验只取该表，未执行整段 Z80 程序。将三个音调放入 SAA 0 至 2，左右等幅，包络音按满音量，略去噪声。roundtrip.saa 是合成快照，roundtrip.ym 是回转结果。

12748 个音调开启、音量寄存器非零且周期非零的声道帧，按 1200 × |log2(回算周期 / 原周期)| 统计，中位 4.28，P95 12.97，最大 22.55 音分。只评价查表及逆公式，不评价实际播放器时钟、声道位置或听感。脚本另检查静音、六路同时发声和 YM6 数据排列。

## 转换器

运行 python saa2ay.py roundtrip.saa output.ym。输入每秒 50 帧，每帧 32 字节，按 0x00 至 0x1F 排列完整寄存器，未使用位置补零。输出未压缩 YM6，寄存器分列。假定 SAA 8 MHz、AY 1773400 Hz。方波完整周期包含两次翻转，故 AY 周期取整并限制在 1 至 4095。

    P = round(32 × AY时钟 × (511 − 频率字) / (SAA时钟 × 2^八度))

左右平均后按约 3 dB 一级映射音量。保留原声道时评分加 12%，选前三路并保持已有槽位。两组噪声共用最高评分噪声声道的周期。未模拟 SAA 硬件包络、立体声、帧内写入和混合波形差异。下一步需从原生 SAM 音乐程序记录带时间戳的 SAA 写入，再比较单 AY 与双 AY 的声部损失。

参考 [MAME SAA 计数器](https://github.com/mamedev/mame/blob/master/src/devices/sound/saa1099.h)、[波形与噪声](https://github.com/mamedev/mame/blob/master/src/devices/sound/saa1099.cpp)、[AY 实现](https://github.com/mamedev/mame/blob/master/src/devices/sound/ay8910.cpp)。
