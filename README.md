<h1 align="center">3DS Recorder</h1>

<p align="center">
  Record everything on your Nintendo 3DS — games, the HOME Menu and apps, both screens with sound.<br>
  Made in Ukraine 🇺🇦
</p>

<p align="center">
  <b>English</b> · <a href="README.uk.md"><b>Українська</b></a>
</p>

<p align="center">
  <img src="docs/screenshots/en/record.png" width="260" alt="Recording tab">
  <img src="docs/screenshots/en/gallery.png" width="260" alt="Gallery">
  <img src="docs/screenshots/en/download.png" width="260" alt="Download to a phone">
</p>

## Yu ver.y03

3DS Recorder v1.5.0（BolgarMaxym97）の改変版です。[最新のリリース](https://github.com/Yu08083/3ds-recorder/releases/latest)からCIAを入手できます。

<p align="center">
  <img src="docs/screenshots/ja/record.png" width="200" alt="録画タブ">
  <img src="docs/screenshots/ja/recording.png" width="200" alt="録画中">
  <img src="docs/screenshots/ja/select.png" width="200" alt="ギャラリーの複数選択">
  <img src="docs/screenshots/ja/settings.png" width="200" alt="設定">
</p>

1. CIAをFBIで導入します。リリースのQRコードを使う場合は「Remote Install」→「Scan QR Code」を選びます。
2. SELECTを押しながら本体を起動し、Lumaの「Enable loading external FIRMs and modules」を有効にしてSTARTで保存します。
3. HOMEメニューから「3DS Recorder」を開きます。録画モジュールは自動で起動します。

**ver.y03の変更**

- 録画タブのボタンで録画を開始・停止できます。R＋SELECTも引き続き使えます。
- 画面下のタブ（録画・ギャラリー・設定・ヘルプ）を、LとRまたはタッチで切り替えます。
- ギャラリー: タッチでのスクロール、SELECTで複数選択、まとめて消去、縮小画像の先読みに対応しました。
- 再生: 左右で10秒、上下で1分の移動、LとRで前後の録画に切り替えできます。
- 設定を1画面にまとめ、選んだ項目の説明を上画面に表示します。
- 押したままの連続移動とスライドパッドに対応しました。
- 設定を保存中に電源が切れても、設定ファイルが失われないようにしました。
- 録画の停止時、変換や書き込みの処理が終わる前にメモリを解放することがある問題を修正しました。
- 途中で切れた録画の復旧などで録画モジュールの起動が遅いときも、最長2分待って録画を始めます。
- 上流版にあった統計情報とログの自動送信を削除しました。外部へは何も送信しません。

**Luma3DS v13.6Yとの連携**

[Luma3DS v13.6Y](https://github.com/Yu08083/Luma3DS-13.4Y) ver.y23以降では、Rosalinaの `SD録画...` から録画の開始・停止、設定の変更、直前30秒の保存ができます。同じ録画モジュールを使うため、互いに上書きしません。本家Luma3DS 13.xでも動作しますが、Rosalinaからは操作できません。

CTRPluginFrameworkのメニューを開いたときも、上下画面の表示を録画に取り込みます。Old 3DSの拡張メモリ用ゲームではゲーム用3GXが優先され、起動後の録画の自動再開が使えない場合があります。

画面と操作はエミュレーター、録画の処理は自動テストで確認しています。ver.y03の実機での動作は未確認です。

## Demo

<!-- the demo video: docs/demo.mp4 (kept locally), uploaded as a GitHub attachment -->

https://github.com/user-attachments/assets/122e7c76-d4c6-4f60-9426-aeed7d322776

*Recorded on an Old 3DS with 3DS Recorder itself: Mario Kart 7, both screens with sound — the MP4 the console made,
as it is (400 × 480), only cut shorter.* More, as they came out:
[Old 3DS — HOME Menu and a Mario Kart 7 race](https://github.com/BolgarMaxym97/3ds-recorder/releases/download/v1.0.0/demo-old3ds-mk7.mp4) (2 min 19 s, 32 MB) ·
[New 3DS XL — Resident Evil Revelations](https://github.com/BolgarMaxym97/3ds-recorder/releases/download/v1.0.0/demo-new3ds-re-revelations.mp4) (55 s, 11 MB).

## What it does

- Records the **whole console**: any game, the HOME Menu, system apps — both screens (or one) with the game sound,
  up to 30 fps on an Old 3DS.
- One button combination starts and stops it, anywhere, and so does the button in the app. The app can be closed: the
  recorder runs in the background.
- **Replay** keeps the last 30 seconds all the time, so a moment that already happened can still be saved as a clip.
- The console turns each recording into a small **MP4**, and you get it on your phone by scanning a QR code. No PC,
  no capture card.

## What you need

- A Nintendo 3DS, 3DS XL, 2DS, New 3DS, New 3DS XL or New 2DS XL with **Luma3DS** custom firmware.
- **FBI** to install the `.cia` (or the Homebrew Launcher for the `.3dsx`).
- Free SD space: up to **~320 MB a minute** in 3D games (both screens, 30 fps; menus and 2D games take much less).
  The MP4 is about 25 MB a minute. Replay needs 700 MB free.
- For the phone: the phone and the console on the same Wi-Fi (the console uses 2.4 GHz).

## Install

1. Download the CIA from the [latest Yu release](https://github.com/Yu08083/3ds-recorder/releases/latest).
2. Copy the CIA to the SD card and install it in FBI, or scan the release's QR code in FBI's Remote Install.
3. Turn the console on holding **SELECT**. In the Luma menu turn on **Enable loading external FIRMs and modules**
   and save with **START**.
4. Open **3DS Recorder**, choose your language and read the short guide. The recorder starts by itself: the LED
   glows blue for a moment.

**To update,** install the new `.cia` over the old one (or replace the `.3dsx`) and open the app. Settings and
recordings stay.

## How to use

| | |
|---|---|
| **Record** | The red button on the Recording tab, or **R + SELECT** anywhere, starts a recording; the same again saves it. |
| **Replay** | Turn **Replay 30 s** on in the Recording tab; in a game, **X + SELECT** saves the last 30 seconds as a clip. |
| **Watch** | Gallery → **A**. ← → skip 10 seconds, ↑ ↓ a minute, **L** / **R** open the previous and next recording. |
| **Delete** | Gallery → **X**. Several at once: **SELECT**, mark them with **A**, then **X**. |
| **To the phone** | Gallery → **Y** on a recording, scan the QR code with the phone's camera, tap **Save the video**. iPhone and Android, nothing to install. |
| **From the SD card** | `/3ds/recorder/recordings/`: an `.mp4` next to each converted `.r3d`. Only an `.r3d`? Drop it on the [converter page](https://bolgarmaxym97.github.io/3ds-recorder/) — the browser makes the MP4, nothing is uploaded. |

The tabs at the bottom — Recording, Gallery, Settings, Help — change with **L** / **R** or a tap.

**The LED:** blue for a moment — ready · red, breathing — recording · faint blue — Replay is on · green twice — saved ·
red three times — something went wrong (usually a full SD card), open the app to see why.

**After each power-on, open the app once** to start the recorder again — or turn on Settings → Recorder →
**Launch On Startup** and it starts with the console (needs Luma's **Enable game patching** too).

## Settings

<p align="center">
  <img src="docs/screenshots/en/settings.png" width="260" alt="Settings">
  <img src="docs/screenshots/en/startup.png" width="260" alt="Launch On Startup">
  <img src="docs/screenshots/en/language.png" width="260" alt="Language">
</p>

- **Recording:** frame rate (15 / 20 / 30 fps), screens (both, top, bottom), Bottom Screen FPS (record a still bottom
  screen less often, so the top one gets more of the console), quality, sound.
- **Recorder:** the two hotkeys (recording, Replay clip), the LED, Launch On Startup.
- **App:** Convert To MP4 (automatically, or only the recording you download), Work With Lid Closed, Language, Uninstall
  recorder.
- **Languages:** English, Українська, Deutsch, Español, Français, Italiano, Português (Brazil), 日本語, 简体中文,
  繁體中文. The first run offers the console's own language; the phone page follows the app's language.

**Quality: Auto** stores a picture that changes all over (a 3D game in motion) the way video does, so both screens keep
up to 30 fps on an Old 3DS; menus and 2D stay exact. **Lossless** keeps every frame exact, but in 3D games the SD card
cannot take every frame.

## Good to know

- **DS and GBA games can't be recorded** — they run in a separate mode of the console.
- Leaving System Settings or starting a DS / GBA game **restarts the console**, and turning it off stops the recorder
  too: the recording is saved there.
- **Applets** (Internet Browser, Friend List…) need the recorder's memory: the recording is saved first and goes on
  when the applet closes.
- **Closing the lid** pauses a recording; the parts become one recording again in the app. While the app converts or
  saves clips, the lid can be closed: the work goes on, then the console sleeps.
- **Games that need extra memory on an Old 3DS** (Smash Bros, Pokémon Sun / Moon, Monster Hunter…) need Luma's
  **Plugin Loader** on for the recorder to come back inside them, and record fewer frames there.
- Long recordings continue in a new file every 4 GB or every hour (FAT32).

More: [the guide](docs/guide.md) — Replay, Launch On Startup, applets, extended-memory games, limits.

## Problems and feedback

The original 1.5.0 was tested on an Old 3DS and a New 3DS XL with Luma3DS 13.5; ver.y03 has not been on a console yet. If something
goes wrong, open an [issue](../../issues/new): what you did, what happened, the console and the game, and the logs
(the phone page → **Log for the developer**, or `/3ds/recorder/app.log` and `recorder.log`).

**A game does not start or freezes with the recorder?** Switch **Recorder** off on the Recording tab and play without
it — and please tell us in an issue.

**Nothing is sent anywhere:** the statistics of the original app are not in this edition.

## Remove

Settings → App → **Uninstall recorder**: the recorder, its settings, logs and the app go; recordings stay unless you
tick the box. Luma settings are not changed.

## Building

[docs/building.md](docs/building.md) — a Docker image with devkitARM builds everything.

## Thanks

[Luma3DS](https://github.com/LumaTeam/Luma3DS), [devkitPro / libctru / citro2d](https://devkitpro.org),
[minih264](https://github.com/lieff/minih264), [vo-aacenc](https://github.com/mstorsjo/vo-aacenc) (Apache 2.0),
[QR Code generator](https://www.nayuki.io/page/qr-code-generator-library) (MIT),
[mp4-muxer](https://github.com/Vanilagy/mp4-muxer) (MIT), [Inter](https://rsms.me/inter/) and
[Noto Sans JP / SC / TC](https://fonts.google.com/noto) fonts (SIL OFL).
Their licenses are next to their code in `third_party/`, `web/vendor/` and `app/assets/fonts/`.

## License

[MIT](LICENSE). The third-party parts keep their own licenses.
