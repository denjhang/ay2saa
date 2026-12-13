# ay2saa

Convert AY-3-8910 and YM2149 register streams into stereo Philips SAA1099 VGM files on Windows x64. The C converter targets one 8 MHz SAA1099 and writes VGM 1.71. Its channel allocation draws on SAM Coupé music players.

[Download the latest Windows release](https://github.com/denjhang/ay2saa/releases/latest) · [中文使用说明与算法](AY2SAA.md) · [SAA → AY 研究笔记](SAA2AY.md)

## Quick start

Extract the ZIP, open PowerShell in the extracted folder and run

```powershell
.\ay2saa.exe example.ym my-song.vgm
.\ay2saa.exe --stereo ACB example.ym alternate.vgm
.\ay2saa.exe --soft --stereo sam example.ym software-envelope.vgm
```

Play the output with a VGM player that supports SAA1099. The ZIP includes the original eight-second test pattern and its expected default output. Use distinct output filenames. Existing output files are overwritten.

| Input | Requirements |
| --- | --- |
| YM3, YM3b, YM5, YM6 | Built in. YM3 defaults to 2 MHz and 50 Hz. No digidrums or special effects. |
| Single AY VGM / VGZ | Built in. AY writes and standard waits only. No mixed chips or TurboSound. |
| Single YM in an LH5 archive | Windows System32 tar.exe |
| PT2, PT3 and other trackers | External ZXTune VGM recording helper, supplied separately by the user |

For trackers, put the compatible **test_vgm_simple.exe** beside ay2saa.exe or set the environment variable below. This is a custom ZXTune helper that accepts input path, duration in seconds and output VGM path. A standard ZXTune player alone does not provide that interface. You can also export a single AY VGM separately and convert it directly.

```powershell
$env:ZXTUNE_VGM = 'C:\tools\test_vgm_simple.exe'
.\ay2saa.exe --stereo ABC music.pt3 music.vgm
```

## Sound

ABC is the default left, centre, right order. All six permutations work. The sam preset uses the SAM player volume curves, with A on the right, B centred and C on the left. Use mono for identical left and right levels.

The converter allocates tone, noise and envelope clocks dynamically. It falls back to software envelope tracking for resource conflicts and unsupported shapes. Use --soft before --stereo to force this path. Envelope timing, noise mixing and volume quantization are approximate. Tracker timing follows the external recorder. Metadata is omitted.

## Audio regression tools

The development build adds --ay-reference to export the decoded register timeline, a libvgm renderer and a NumPy comparison tool. See [audio tests and measurements](AUDIO.md). The published v1.0.0 binary predates these changes.

## Build and test

Use Windows with MSYS2 UCRT64 GCC and static zlib available on PATH. Run the following from the repository root with Python 3 installed.

```powershell
.\build.bat
python test_ay2saa.py
python example.py
.\ay2saa.exe example.ym check.vgm
```

The register tests run without disk images. Supplying the four research disks also enables table comparisons. The optional verify.c harness uses a separate libvgm checkout. See [the research notes](AY2SAA.md) for build commands and the disk inventory. The reverse-direction saa2ay.py experiment is independent of the Windows converter.

The Windows binary links zlib statically. See [zlib notices](ZLIB-LICENSE.txt). Third-party tools and music are not required for the included example.
