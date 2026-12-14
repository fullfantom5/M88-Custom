# System requirements / 動作環境

## English

| | Minimum | Recommended |
|---|---|---|
| Windows | Windows 10 | Windows 11 |
| Processor | Intel or AMD, dual-core 2 GHz | Any PC from about the last 10 years |
| Memory | 2 GB (M88-Custom uses about 60 MB) | 4 GB or more |
| Graphics | Any | Direct3D 11 |
| Screen | 1024x768 | 1920x1080 or larger |
| Free disk space | 50 MB, plus your disk images and saves | Same |

M88-Custom is tested on Windows 11. It should also run on Windows 10, but that hasn't been tested yet.
If Direct3D 11 isn't available, M88-Custom draws in a simpler way, without the CRT effects and shaders.

**You also need**

- The BIOS files of a PC-8801. They aren't included. If you have them, Extra -> Find BIOS Files sorts them for you.
- A folder M88-Custom can write to, such as one in Documents. Don't put it in Program Files: settings and saves are kept next to M88.exe.

**Optional**

- Sound Board II drum sounds: the YM2608 rhythm samples (2608_*.wav), in the SBIIwav folder.
- CRT shaders: the 32-bit librashader.dll and .slangp presets.
- Video recording: included in Windows. The N editions need Microsoft's free Media Feature Pack.
- A game controller: an Xbox-type controller, or one Windows recognises as a joystick. Plug it in before starting M88-Custom, and turn on Tools -> Configure... -> Other -> Use a joypad.

## 日本語

| | 最低 | 推奨 |
|---|---|---|
| Windows | Windows 10 | Windows 11 |
| CPU | IntelまたはAMDの2コア、2GHz | ここ10年ほどのPC |
| メモリ | 2GB（M88-Customの使用量は約60MB） | 4GB以上 |
| グラフィック | 制限なし | Direct3D 11対応 |
| 画面 | 1024x768 | 1920x1080以上 |
| ディスクの空き容量 | 50MB（ディスクイメージとセーブデータは別） | 同左 |

M88-CustomはWindows 11で動作を確認しています。Windows 10でも動作するはずですが、まだ確認していません。
Direct3D 11を使用できない場合は、簡易な方法で画面を表示します。その場合、CRT効果とシェーダーは使用できません。

**必要なもの**

- PC-8801のBIOSファイルが必要です。M88-Customには含まれていません。お持ちの場合は、[拡張] → [BIOSファイルを探す]で自動的に整理できます。
- 書き込みができるフォルダー（ドキュメント内など）に配置してください。設定とセーブデータをM88.exeと同じフォルダーに保存するため、Program Filesには配置しないでください。

**必要に応じて使用するもの**

- サウンドボードIIのリズム音を鳴らすには、YM2608のリズム音源ファイル（2608_*.wav）をSBIIwavフォルダーに配置してください。
- CRTシェーダーを使用するには、32ビット版のlibrashader.dllと.slangp形式のプリセットが必要です。
- 録画にはWindowsの標準機能を使用します。WindowsのNエディションでは、Microsoftが無料で配布しているMedia Feature Packが必要です。
- ゲームコントローラーは、Xbox互換のもの、またはWindowsがジョイスティックとして認識するものを使用できます。M88-Customを起動する前に接続し、[ツール] → [設定] → [その他]の[ジョイパッドを使う]をオンにしてください。
