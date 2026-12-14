# M88-Custom

English | [日本語](README.ja.md)

A PC-8801 emulator for Windows, built on cisc's M88 and made to take the fuss out of running your software.
Open a game straight from a zip file, swap disks with a click, and see what the machine is doing while you play.

![M88-Custom with its panels around the main window](docs/images/main-en.png)

## What it does

**Easy to start**

- Opens disk images (.d88, .fdx) and tapes directly, or from inside zip and 7z files. Drag and drop works too.
- Choose a machine from a list, from the first PC-8801 to the PC-8801MC, and M88-Custom sets itself up to match.
- **Find BIOS Files** recognises your BIOS files by their contents and copies each into the right folder.
- Menus, settings and messages are in English and Japanese, and switch without a restart.

**Safe with your files**

- A zip or 7z file is never changed. Games run from a working copy, and your saves are kept there.
- CD-ROM images are only read.
- The one exception: a plain .d88 or .fdx file you open directly is written to, like a real disk. Play from a copy.

**CD-ROM games without a CD drive**

- Plays PC-8801MC games from .cue, .ccd and .iso images, with the CD music.

**See and hear more**

- **Disk drives**: both drives and every disk in the zip file, one click apart.
- **Game info**: title, year, maker and machine, looked up from the disk. The database is still growing, so many games are missing.
- **Sound meter** and **Volume mixer**: every sound channel as it plays, with faders.
- **Memory & CPU**, **Overview** and **Quick buttons**, and two **Workspace** windows to arrange them all in. Save the arrangement as a layout.

<p>
<img src="docs/images/sound-meter.png" width="420" alt="Sound meter">
<img src="docs/images/disk-windows-en.png" width="225" alt="Disk browser and Disk drives">
</p>

![Volume mixer](docs/images/volume-mixer.png)

**The picture**

- Built-in CRT effects, rotation and full screen. RetroArch's .slangp shaders also work, with a librashader.dll you supply.
- Screenshots as PNG files and video recording as MP4.

**Closer to the real machine**

- The timing of the memory, disk drive, sound chips and processor has been checked and corrected with our own test disk, which is included in the source code.
- If a game prefers the original M88's timing, one setting brings it back.

**For the curious**

- A debugger with breakpoints, trace, memory and video views. It's hidden until you turn it on.
- An API that lets other programs control the emulator. See [docs/api.md](docs/api.md).

## Getting started

1. Unzip M88-Custom into a folder of its own. Don't use Program Files, or the folder of another M88.
2. Start M88.exe. The welcome window shows which machines are ready.
   Windows may show "Windows protected your PC" the first time, because the program isn't signed. If you downloaded it from this page, choose **More info**, then **Run anyway**.
3. Choose **Extra -> Find BIOS Files...** and point it at your BIOS files.
4. Drop a disk image or zip file on the window.

You need the BIOS files from your own PC-8801. They aren't included, and please don't ask for them.

| Key | What it does |
|---|---|
| F12 | Reset |
| Alt+Enter | Full screen |
| Alt+F2 | Screenshot |
| Alt+F10 / Alt+F1 | Save / load a snapshot |

**Extra -> Shortcuts** lists the rest, and **Extra -> FAQ** answers the common questions.

## What you need

Windows 10 or 11 and almost any PC from the last 10 years. It's tested on Windows 11 only.
Details: [docs/requirements.md](docs/requirements.md).

## Building it

Open `M88_2022.sln` in Visual Studio 2022 and build Release | Win32, or:

```
MSBuild.exe M88_2022.sln -p:Configuration=Release -p:Platform=Win32
```

The program is written to `build\Release\M88.exe`.

## Credits

M88-Custom stands on the work of many people. Thank you.

- **cisc**: [M88](http://retropc.net/cisc/m88/) and the fmgen sound engine. M88 is copyright (C) cisc.
- **rururutan**: the [private version of M88](https://github.com/rururutan/m88) that the later ones build on.
- **GIMONS**: [M88g](http://retropc.net/gimons/emulators/), with support for .fdx disks.
- **蕎麦P**: [M88am](https://www.ambientworks.jp/m88am/), the source of the debugger and several fixes.
- **YagenNankoz**: M88gn, the version M88-Custom starts from. [Its page](https://github.com/yagennankoz/M88gn).
- **M88 kai (M88改)**: the idea behind many of the convenience features.
- **arearea** (N80/SR mode) and **Tatsuyuki Satoh** (fm.c), whose work cisc's M88 drew on.
- **Igor Pavlov**: the LZMA SDK, which opens 7z files.

Please don't send them questions about M88-Custom.

What each version added: [M88gn](README_M88gn.md), [M88g](README_M88g.md), [rururutan's version](README_RuRuRu.md) and the [original M88](readme.txt) (all in Japanese).
What's new in short: [CHANGELOG.md](CHANGELOG.md). Everything changed in M88-Custom: [CHANGES-CUSTOM.md](CHANGES-CUSTOM.md).

## License

- M88-Custom is free software and comes with its source code. It comes with no warranty.
- It contains M88's source code, so M88's terms apply. They include using only BIOS data taken from a PC-8801 you own, and asking cisc before any commercial use.
- Code added in M88-Custom is under the 2-clause BSD license.
- The full terms are in [README_M88gn.md](README_M88gn.md#ライセンス), and fmgen's are in [src/devices/readme.txt](src/devices/readme.txt).
