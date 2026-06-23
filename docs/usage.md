# 使い方

このページは、WebFrameBridgeを起動してURL動画をPreview/NDI/Spout2へ送るための操作メモです。ビルドやSDK導入は [build.md](build.md) を参照してください。

## 起動

まずSDKなしスタブ構成でビルドして起動できます。

```powershell
cmake -S . -B build -DFRAMEBRIDGE_WITH_NDI=OFF -DFRAMEBRIDGE_WITH_SPOUT2=OFF
cmake --build build
.\build\WebFrameBridge.exe
```

NDI/Spout2をOBSで受信したい場合は、NDI SDK / Spout2 SDKを指定してSDK有効構成をビルドします。

```powershell
cmake -S . -B build-sdk -DFRAMEBRIDGE_WITH_NDI=ON -DFRAMEBRIDGE_WITH_SPOUT2=ON -DNDI_ROOT="C:\Program Files\NDI\NDI 6 SDK" -DSPOUT2_ROOT=C:\SDK\Spout2
cmake --build build-sdk
.\build-sdk\WebFrameBridge.exe
```

SDKなし構成は実際のNDI/Spout2 senderを作らないため、OBS受信確認には使えません。

## GUI操作

1. `URL` にMP4、HLS、YouTubeなどのURLを入力します。
2. `Name` にNDI/Spout2へ出すソース名を入力します。
3. `Output` で `Preview`、`NDI`、`Spout2`、`NDI + Spout2` を選びます。
4. 必要に応じて `Width`、`Height`、`FPS` を設定します。
5. `Load` でURLを読み込みます。
6. `Play`、`Pause`、`Stop` で再生を操作します。
7. `Volume`、`Mute`、`Loop`、`Audio output` を必要に応じて切り替えます。
8. `Position` バーをクリックまたはドラッグすると、その位置へseekします。
9. `Position` バーにカーソルを合わせると、その位置のサムネイルが表示されます。

`Audio output` をOFFにすると、mpvのローカル音声再生をミュートします。Spout2は映像専用です。NDI音声送信はmpv render経路では未接続です。

ライセンス情報は `Help` > `Licenses...` から確認できます。WebFrameBridge本体のApache-2.0本文、third-party notices、source offer、各ライセンス本文をアプリ内に埋め込んで表示します。

## 出力方式

| Output | 送信内容 | 対象OS |
| --- | --- | --- |
| `Preview` | アプリ内Previewのみ | Windows / Linux / macOS |
| `NDI` | NDI映像 | Windows / Linux / macOS |
| `Spout2` | Spout2映像 | Windowsのみ |
| `NDI + Spout2` | NDI映像 + Spout2映像 | Spout2はWindowsのみ |

Linux/macOSでSpout2を選んだ場合、アプリは警告を出してクラッシュせず継続します。`NDI + Spout2` の場合は、Spout2を無効化してNDI側だけ継続します。

## OBSで受信する

### NDI

NDIを選択する場合は、NDI/Vizrtの技術を使用します。NDI情報とruntime/toolsは <https://ndi.video/> を参照してください。`NDI® is a registered trademark of Vizrt NDI AB`。

1. WebFrameBridgeで `Output` を `NDI` または `NDI + Spout2` にします。
2. `Name` にOBSで見つけやすい名前を入れます。
3. `Load` して `Play` します。
4. OBSでNDI Sourceを追加し、WebFrameBridgeのソース名を選びます。

遅延が大きい場合は、OBS側のNDI Source設定で低遅延系の設定やバッファ無効化を試してください。ネットワーク越しではなく同一PC内でも、OBS側のバッファ設定で遅延が増えることがあります。

### Spout2

1. WindowsでSDK有効構成の `WebFrameBridge.exe` を起動します。
2. `Output` を `Spout2` または `NDI + Spout2` にします。
3. `Name` を設定し、`Load` して `Play` します。
4. OBSでSpout2 Sourceを追加し、WebFrameBridgeのソース名を選びます。

ソースが見つからない場合は、SDK有効構成で起動しているか、出力名が自動採番されていないか、OBS側でソース一覧を再選択できるかを確認してください。

## CLI例

Previewだけで自動再生:

```powershell
.\build\WebFrameBridge.exe --url "https://example.com/video.mp4" --output preview --autoplay
```

NDIへ送信:

```powershell
.\build-sdk\WebFrameBridge.exe --url "https://example.com/video.mp4" --name "Program" --output ndi --width 1920 --height 1080 --fps 30 --autoplay --audio on
```

Spout2へ送信:

```powershell
.\build-sdk\WebFrameBridge.exe --url "https://example.com/video.mp4" --name "SpoutProgram" --output spout --width 1920 --height 1080 --fps 30 --autoplay
```

NDIとSpout2へ同時送信:

```powershell
.\build-sdk\WebFrameBridge.exe --url "https://example.com/video.mp4" --name "ProgramBoth" --output ndi-spout --width 1920 --height 1080 --fps 30 --autoplay --audio on
```

ループ再生、音声OFF:

```powershell
.\build\WebFrameBridge.exe --url "https://example.com/live.m3u8" --name "LoopPreview" --output preview --autoplay --loop --audio off
```

CLI引数:

- `--url <url>`
- `--name <source name>`
- `--output preview|ndi|spout|ndi-spout`
- `--width <pixels>`
- `--height <pixels>`
- `--fps <rate>`
- `--autoplay`
- `--loop`
- `--audio on|off`

`--output` は `spout2`、`both`、`all`、`ndi+spout` などの別名も受け付けます。

## YouTube URL

YouTube URLは、mpvのytdl hookから `yt-dlp` または `youtube-dl` を使って再生します。Cookieは既定で使いません。

解決に失敗する場合は、次を確認してください。

- `yt-dlp` がインストールされているか
- `yt-dlp` が古くないか
- 対象URLがログイン、年齢確認、地域制限、メンバー限定などCookieや認証を要求していないか
- 必要に応じて `FRAMEBRIDGE_YTDLP_EXTRACTOR_ARGS` でCookieを使わない範囲のextractor設定を渡せるか

## 複数起動と出力名

WebFrameBridgeはシングルインスタンス制御を入れていません。複数のアプリプロセスを同時に起動できます。

同じ `Name` を使った場合は、既存senderとの衝突を避けるため `Name`、`Name-2`、`Name-3` のように自動採番します。OBSで見えている名前が想定と違う場合は、アプリ下部の出力ステータス表示を確認してください。

## 設定とログ

設定ファイル:

- `QStandardPaths::AppConfigLocation/settings.json`

ログファイル:

- `QStandardPaths::AppDataLocation/logs/WebFrameBridge.log`

実際の保存先はOSやQtの設定により変わります。設定保存時のステータス表示、またはログ先頭の `Logger initialized:` 行で実パスを確認できます。

## トラブルシュート

### Qt DLLが見つからない

Qtの `bin` を `PATH` に追加するか、次を実行します。

```powershell
windeployqt --compiler-runtime --force build\WebFrameBridge.exe
```

### OBSでNDI/Spout2が見えない

- SDK有効構成の `WebFrameBridge.exe` を使っているか確認します。
- `Output` が `Preview` になっていないか確認します。
- `Name` が自動採番されていないか、アプリ下部の出力ステータスを確認します。
- OBS側でソース一覧を再選択、またはOBSを再起動します。
- NDI runtime、OBS NDI plugin、Spout2 pluginが導入済みか確認します。
- Spout2はWindowsのみです。
- ログにNDI/Spout2 sender開始や警告が出ていないか確認します。

### 画面が黒い、または途中で止まる

- まずMP4の直リンクで再生できるか確認します。
- HLSやYouTubeの場合は、ffmpeg/yt-dlpの解決に失敗していないかログを確認します。
- 解像度やFPSを下げて負荷を落とします。
- OBS側のバッファ設定や低遅延設定を見直します。

### seekやサムネイルが使えない

ライブ配信などdurationを取得できないURLでは、再生位置バーとホバーサムネイルは無効になります。
