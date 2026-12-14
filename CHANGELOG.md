# Version notes / 更新履歴

## 1.0.0 (2026-12-14)

### English

The first public version of M88-Custom. It starts from M88gn, and this is what's new compared with it.

**New**

- Open disks and tapes straight from zip and 7z files. The archive is never changed, and your saves are kept in the Saves folder.
- Choose your machine from a list, from the first PC-8801 to the PC-8801MC.
- Find BIOS Files recognises your BIOS files and puts each in the right folder.
- Play CD-ROM games from .cue, .ccd and .iso images, with the CD music.
- New windows: Disk drives, Game info, Disk browser, Sound meter, Volume mixer, Memory & CPU, Overview, Quick buttons, Shortcuts and FAQ.
- Two Workspace windows to arrange them in, and layouts to save the arrangement.
- Menus, settings and messages in English or Japanese, switched without a restart. Some windows are still in English only.
- Screenshots as PNG files, with a notice and a shutter sound.
- RetroArch .slangp shaders. You supply the 32-bit librashader.dll.
- A write-protect switch for each disk, and a notice when a game can't save because of it.
- The PC-8801 mouse, romaji input, file history, and choosing which game controller to use.
- Four more colour themes: Ocean, Violet, Forest and Crimson.
- An add-on manager that shows why an add-on didn't load.

**Closer to the real machine**

- The main processor ran slightly too fast. It now keeps the right speed.
- Memory, disk drive, sound chip, tape and processor details corrected, and checked with our own test disk.
- Small ticks in the sound are gone.

**Good to know**

- Give M88-Custom its own folder. Don't share M88.ini or snapshots with another M88.
- A few games may prefer the old timing. See "A game works in another M88 but not here" in Extra -> FAQ.
- The game database is still growing. Many games are missing, and some details may be wrong.
- Tested on Windows 11 only.

### 日本語

M88-Customの最初の公開版です。M88gnをもとにしており、M88gnからの主な変更点は以下のとおりです。

**新機能**

- zipや7zファイルから、ディスクとテープを直接開けます。元のファイルは変更されず、セーブデータはSavesフォルダーに保存されます。
- 初代PC-8801からPC-8801MCまで、一覧から機種を選択できます。
- [BIOSファイルを探す]で、BIOSファイルを識別し、適切なフォルダーに配置できます。
- .cue、.ccd、.iso形式のイメージから、CD-ROMのゲームを起動できます。CDの音楽も再生されます。
- 新しいウィンドウ：ディスクドライブ、ゲーム情報、ディスクブラウザ、サウンドメーター、ボリュームミキサー、メモリとCPU、概要、クイックボタン、ショートカット、FAQ
- 各ウィンドウをまとめて配置できる2つのワークスペースと、配置を保存できるレイアウト機能を追加しました。
- メニュー、設定、メッセージが日本語と英語に対応しました。再起動せずに切り替えられます。一部のウィンドウは英語表示のみです。
- スクリーンショットをPNG形式で保存できます。保存時にお知らせとシャッター音で確認できます。
- RetroArchの.slangp形式のシェーダーに対応しました。32ビット版のlibrashader.dllは別途用意してください。
- ディスクごとに書き込み禁止を切り替えられます。書き込み禁止が原因でセーブできなかった場合は、お知らせが表示されます。
- PC-8801のマウス、ローマ字入力、ファイルの履歴、使用するゲームコントローラーの選択に対応しました。
- テーマを4つ追加しました（オーシャン、バイオレット、フォレスト、クリムゾン）。
- アドオンの管理画面を追加しました。読み込めなかった理由も表示されます。

**実機に近い動作**

- メインCPUがわずかに速く動作していた問題を修正しました。
- メモリ、ディスクドライブ、音源、テープ、CPUの細かな動作を修正し、自作のテストディスクで確認しました。
- 音に混じる小さなノイズを解消しました。

**ご注意**

- M88-Customは専用のフォルダーで使用してください。M88.iniやスナップショットを、別のM88と共有しないでください。
- 一部のゲームは、以前のタイミングの方が合う場合があります。[拡張] → [FAQ]の「別のM88では動作するゲームがこちらでは動作しない」をご覧ください。
- ゲームデータベースは整備中です。登録されていないゲームが多数あり、一部の情報が間違っている場合があります。
- 動作確認はWindows 11のみで行っています。

---

Every change in detail: [CHANGES-CUSTOM.md](CHANGES-CUSTOM.md) (English). / すべての変更の詳細は[CHANGES-CUSTOM.md](CHANGES-CUSTOM.md)（英語）をご覧ください。
