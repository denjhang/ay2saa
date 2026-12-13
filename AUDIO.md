# AY 与 SAA 音频回归

## 运行

Windows x64，MSYS2 UCRT64 GCC、静态 zlib、Python 3.10+、NumPy 和 libvgm 源码。render.c 直接引用 libvgm 内部接口，本机使用的分支需要同时有 emu/cores/ay8910.c 和 saa1099_vb.c。渲染器不随发布包分发二进制。将 v1.0.0 的 ay2saa.exe 另存为 baseline.exe 即可做版本对照。

    $env:LIBVGM = 'E:\working\vscode-projects\Reference_Project\vgm_libs\libvgm-master'
    .\build.bat
    .\build-render.bat
    python test_ay2saa.py
    python test_audio.py
    python compare.py --baseline baseline.exe example.ym

不传 --baseline 时只跑当前版和 --soft。可一次输入多个文件。--out 指定输出目录，默认 dist/ab。每个输入各有 AY 参考、基线、当前版、强制软件包络的 VGM 和 WAV。再次运行会覆盖同名结果。render.exe 只接受本工具规范化的单芯片输出，按一次播放渲染，不展开循环。长曲需要较多内存和磁盘空间。

    .\ay2saa.exe --ay-reference song.pt3 ay.vgm
    .\ay2saa.exe ay.vgm saa.vgm
    .\render.exe ay.vgm ay.wav
    .\render.exe saa.vgm saa.wav

--ay-reference 只保留寄存器、等待时间和循环信息。YM 文件按 YM2149 解释，VGM 头类型 0x10 选 YM2149，其他按 AY 处理。每首只解码一次，三个变体共用参考流。PT2/PT3 的录制时序误差不会被这组对比检出。

## 测量方法

libvgm MAME AY 参考采用 ZX ABC 声像，SAA 使用 Valley Bell 核心和转换器默认 ABC。按原生采样率渲染后采用区间均值重采样至 44100 Hz，随后去直流，输出 16 位双声道 PCM。高频与立体声差异可能受核心、重采样和默认串音影响。比较结果见 [benchmarks.csv](benchmarks.csv)，没有将各指标合并为音质分数。

- spectrum 将每 100 ms 的 Hann 窗频谱按半音分带，左右能量求和再开方，计算余弦相似度并按参考强度加权。范围 0 到 1，越高越相近。
- envelope_db 是 20 ms 双声道 RMS 相对参考的平均绝对 dB 误差，先扣除中位增益差 gain_db。只计算参考高于最大帧 RMS 1% 的片段。目标全静音时两列留空。
- balance_error 是左右 RMS 差除以两侧之和后，对参考的平均绝对误差。onset_cosine 比较相邻帧 RMS 的正增量。无起音时返回 0。
- lost_ms 统计参考有效而目标双声道联合 RMS 小于 1 个 PCM 单位的时长。clipped 统计触及 16 位边界的目标样本数。末帧补零。
- test_audio.py 用四个独立的一秒下降锯齿包络及三路独奏，借助加窗 FFT 插值估计基频，并验证左右方向。纯包络输入也可用 python -c "from test_audio import bass,Path; bass(Path('bass.ym'))" 重建。

## 本次结果

| 输入 | 频谱 v1.0.0 → rc1 | 包络误差 dB | 参考有效但输出静音 |
| --- | --- | --- | --- |
| 纯包络低音 | 0 → 0.991 | 无声 → 0.17 | 4000 → 0 ms |
| DNK-1 录制流 | 0.764 → 0.962 | 1.62 → 0.79 | 20 → 0 ms |
| PITON.pt2 | 0.939 → 0.983 | 1.12 → 0.74 | 0 → 0 ms |
| Mizerna-Cicha.pt3 | 0.912 → 0.912 | 1.25 → 1.25 | 0 → 0 ms |
| JimPow1.YM | 0.975 → 0.975 | 0.83 → 0.83 | 0 → 0 ms |
| roundtrip.ym | 0.979 → 0.979 | 0.60 → 0.60 | 0 → 0 ms |
| example.ym | 0.966 → 0.966 | 0.68 → 0.68 | 0 → 0 ms |

PITON 起音相似度由 0.944 降至 0.941。DNK-1 软件包络的频谱相似度为 0.968，文件约为自动模式的 11 倍。保留自动模式作为默认值。纯包络依赖 VB 的无门控电平输出，旧版 MAME SAA 核心可能静音。这些结果尚未经过实机或主观盲听验证。
