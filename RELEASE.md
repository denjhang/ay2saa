# ay2saa v1.1.0-rc1

Local test build. Restores pure envelope bass with libvgm VB, scores six voice assignments at retriggers and adds --ay-reference. See AUDIO.md for optional measurement tools and limitations.

Windows x64 converter for stereo 8 MHz SAA1099 VGM.

- Converts YM3/3b/5/6 and single AY VGM/VGZ. LH5 needs Windows tar.
- Six stereo layouts, SAM volume tables and mono.
- Dynamic noise clocks, hardware envelopes and software fallback.
- Includes an original eight-second YM test pattern and reference VGM.

PT2/PT3 require a separate compatible ZXTune test_vgm_simple.exe recorder. No tracker decoder is bundled. See README.md for setup and limitations.

Extract the archive and run in PowerShell

    .\ay2saa.exe example.ym converted.vgm

中文用户请参阅压缩包内的 AY2SAA.md。PT2、PT3 需要另配 ZXTune 录制工具。
