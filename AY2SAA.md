# AY → SAA1099 转换器

在发布包解压目录打开 PowerShell。可先运行 .\ay2saa.exe example.ym converted.vgm。下面的原盘曲目和验证器需另备。

    .\ay2saa.exe DNK-1.pt3 DNK-1.vgm
    .\ay2saa.exe JimPow1.YM JimPow1.vgm
    .\ay2saa.exe dnk-ay.vgm converted.vgm
    .\ay2saa.exe roundtrip.ym demo.vgm
    .\verify.exe DNK-1.vgm JimPow1.vgm

指定的输出文件会被覆盖。建议使用本机代码页能表示的短路径。输入小于 128 MiB，时长上限两小时。输出为未压缩 VGM 1.71，0xC8 写 8000000，0xBD 写单颗 SAA1099，按 44100 Hz 时间线保存等待与循环，不复制 GD3。

## 解码

* PT2、PT3 和其他 tracker 由本机 ZXTune 的 win32_player/build/bin/test_vgm_simple.exe 离线录制。发布包不包含此工具。优先使用环境变量 ZXTUNE_VGM 指定完整 exe 路径，也可放在转换器旁边。其他格式取决于该工具能否导出单 AY 寄存器。中间文件用完自动删除。此工具有时漏写结束符或把循环偏移写入 GD3，程序识别标签边界，并在需要时用循环长度恢复位置。时间沿用录制输出，可能与原曲有偏差，例如 PITON 指定 3 秒时得到 3.22 秒。
* YM3!、YM3b 默认 2 MHz、50 Hz。YM5!、YM6! 读取时钟、帧率和交错标志。循环帧 0 按无循环处理。单文件 LH5 使用 Windows 系统 tar.exe 流式解包。未实现数字鼓、特殊效果和 YM2149 的 32 级包络细分。
* 单 AY VGM/VGZ 要求有 AY 时钟和数据偏移，支持 A0、61、62、63、70–7F、66。双 AY、混合芯片和数据块不支持。

## 声像和硬件包络

    .\ay2saa.exe --stereo ACB DNK-1.pt3 DNK-1-ACB.vgm
    .\ay2saa.exe --stereo sam DNK-1.pt3 DNK-1-sam.vgm
    .\ay2saa.exe --stereo mono DNK-1.pt3 DNK-1-mono.vgm
    .\ay2saa.exe --soft --stereo ABC DNK-1.pt3 soft.vgm

默认 ABC，字母从左到右排列。可用全部六种排列。边声部向对侧混入约 1/4，中央每侧约 3/4。ACB 下 C 居中。sam 采用更新版的三张常规音量表，在 libvgm 低四位为左的约定下，A 右、B 中、C 左。mono 左右等幅。--soft 放在 --stereo 之前，关闭硬件包络。ZXTune 的 protracker3_compiled.cpp 中 RawHeader 没有标准声像排列字段，录制的 AY 写入也没有声像，故使用显式选择。

## 磁盘研究与实现依据

位置均从 SAM 文件去掉 9 字节头后计，依据静态代码和表数据，未运行原机播放器。

* 两张 AY Emulator 的 pt3player 在 0x0CE0 和 0x0E4E 分别设置端口和寄存器输出表，均有 R18/R19（十六进制）的写出位置。更新版在三次声部调用前切换音量查表地址，表在 0x32C0、0x32D0、0x32E0。更新版与 ZX DemoPack 的 pt3player 去头后相同，不能算两份独立证据。
* ZX DemoPack 的 ay-saa2 在 0x0133 后按 AY 周期乘二查表。0x25F0 起的 48 字节与更新版上述三表相同。sam 复用这组量化曲线，包络和噪声分配仍使用本项目算法。音高直接按 AY 时钟 / (16 × 周期) 与 8000000 × 2^八度 / (512 × (511 − 频率字)) 换算，以适应不同 AY 时钟，超范围钳位。
* DTA 的 ayym    .O 在 0x0FCA 从 0x1900 输出寄存器，0x1084 综合混音和包络使能，按 0x1600 的跳表分支。0x1105 路径将两路音调放在 2 和 5，可用 0/3 产生噪声时钟、1/4 产生包络时钟。0x1375 路径在 0x1385、0x139F、0x13BD 分别写 2、5、3 的音量，0x13EC 写 0 的频率，0x1425 设置 1 的噪声位。五路分工是其中一种状态，另有第六路参与的情况。

## 合并策略与限制

普通三声部按 2、5、3 排列，第三声部的噪声独立走 1，0 可为第一组噪声提供时钟。第三音调空闲时 3 也可产生第二组噪声时钟，否则第二组取近似固定速率。1 被包络占用时第三声部噪声并回 3。固定噪声按本机 libvgm 的 62500、31250、15625 Hz 选择。混合门控和噪声序列与 AY 有差异。

R13 触发且包络可由硬件生成时，对六种声部排列评分，优先安排硬件包络、可变噪声时钟，并降低换路次数，声像始终跟随 AY 身份。1、4 为 2、5 提供包络时钟，方波频率为 AY 时钟 / (32 × 包络周期)。同形重触发先关闭再打开。形状 0–3、9 用单衰减，4–7、15 用单上升，8、12、14 用重复衰减、上升、三角。10、11、13 或超范围周期用软件跟踪。VB 只调制 2、5，MAME 会调制整组，故第二组有第三声部冲突时回退软件，直至下次触发。软件路径保留相位，快速调制存在混叠。硬件路径使用 SAA 线性包络，不能精确复现 AY 对数曲线及相位。音调和噪声都关闭时保留包络输出。该路径依赖 VB 核心的直流电平处理，MAME 核心可能仍无声。普通定音量 DAC 采样回放仍不支持。详见 [音频对比](AUDIO.md)。

## 重建与验证

运行 .\build.bat，使用 D:\msys64\ucrt64 的 GCC 及静态 zlib。验证器单独使用 libvgm 的 MAME 核心，可用以下命令重建。

    $v='E:\working\vscode-projects\Reference_Project\vgm_libs\libvgm-master'
    & D:\msys64\ucrt64\bin\gcc.exe -O2 -static -I "$v" verify.c "$v\emu\logging.c" -o verify.exe

verify.exe 仅用于本工具输出，检查头、长度、命令、等待总数及仿真非静音。active 是 62500 Hz 仿真输出非零样本数，samples 是 44100 Hz 时间单位。该测试不能判定听感或音色保真度。

DNK-1.pt3 来自 AY_Emulator_Updated.mgt，JimPow1.YM 来自 YM-Player 双层压缩盘。dnk-ay.vgm 为 ZXTune 中间文件。piton.vgm 和 mizerna.vgm 分别由本机 ZXTune 示例 PITON.pt2、Mizerna-Cicha.pt3 生成。


在验证器编译命令中加入 -DVB 并将输出名改为 verify-vb.exe，可切换至 VB 核心。stereo 表示左右数值不同的渲染样本数，hw 表示写入启用态包络控制的次数，peakLR 是左右绝对值之和的峰值。运行 python test_ay2saa.py 可复核盘内表、六种排列、噪声及包络回退。DNK-1 的 ABC、ACB、sam、mono 四版均由同一 AY 时间线生成。
