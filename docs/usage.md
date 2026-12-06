# 使い方

このページはWebFrameBridgeを起動してURL動画をPreview/NDI/Spout2へ送るための操作メモです。ビルドやSDK導入は [build.md](build.md) を参照してください。

## 起動

NDI/Spout2をOBSで受信したい場合は、実SDK入りの実行ファイルを使います。

```powershell
.\build-real\WebFrameBridge.exe
```

SDKなしの動作確認だけなら、スタブビルドでも起動できます。

```powershell
.\build-mingw\WebFrameBridge.exe
```

`build-mingw` は実際のNDI/Spout2 senderを作らないため、OBS受信確認には使えません。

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

`Audio output` をOFFにすると、mpvのローカル音声再生をミュートします。Spout2とSyphonは映像専用です。NDI音声送信はmpv render経路では未接続です。

ライセンス情報は `Help` → `Licenses...` から確認できます。WebFrameBridge本体のApache-2.0本文、third-party notices、source offer、各ライセンス本文をアプリ内に埋め込んで表示します。

## 出力方式

| Output | 送信内容 | 対象OS |
| --- | --- | --- |
| `Preview` | アプリ内Previewのみ | Windows / Linux / macOS |
| `NDI` | NDI映像 | Windows / Linux / macOS |
| `Spout2` | Spout2映像 | Windowsのみ |
| `NDI + Spout2` | NDI映像 + Spout2映像 | Spout2はWindowsのみ |
| `Syphon` | Syphon映像 | macOSのみ |
| `NDI + Syphon` | NDI映像 + Syphon映像 | SyphonはmacOSのみ |

Spout2はWindows、SyphonはmacOSで使う、同じPC内のGPUテクスチャ共有です。対応していないOSでSpout2やSyphonを選んだ場合、アプリは警告を出し、クラッシュせずにPreviewとして動作を続けます。`NDI + Spout2` や `NDI + Syphon` を選んだ場合は、対応していない側を無効化し、NDIの出力だけを続けます。

## OBSで受信する

### NDI

1. WebFrameBridgeで `Output` を `NDI`、`NDI + Spout2`、`NDI + Syphon` のいずれかにします。
2. `Name` にOBSで見つけやすい名前を入れます。
3. `Load` して `Play` します。
4. OBSでNDI Sourceを追加し、WebFrameBridgeのソース名を選びます。

ネットワーク越しではなく同一PC内で受信していても、OBS側のバッファ設定によって遅延が増えることがあります。遅延が大きい場合は、OBS側のNDI Source設定で低遅延系の設定やバッファ無効化を試してください。

#### NDI runtime

NDI出力にはNDI runtimeが必要です。標準版ZIPにはNDI runtimeが入っていないので、NDI公式のNDI Runtime（またはNDI Tools）をインストールしてください。WebFrameBridgeは、NDI Runtimeのインストーラーが設定する環境変数 `NDI_RUNTIME_DIR_V6` からインストール先を見つけます。

macOSでは、NDI ToolsまたはNDI Runtimeのインストール先（`/usr/local/lib/libndi.dylib`）と、NDI SDK for Appleの `lib/macOS/` を探します。

macOSで初めてNDI出力を始めると、「ローカルネットワーク上のデバイスの検出」を許可するか尋ねられます。許可しないとOBSなどの受信側からソースが見えません。あとから変更する場合は、システム設定の「プライバシーとセキュリティ」→「ローカルネットワーク」でWebFrameBridgeをオンにしてください。

メニューの `Tools` → `NDI Runtime...` で、見つかったNDI runtimeのバージョンと場所、実際に使うruntimeを確認できます。

- アプリ同梱のruntimeとインストール済みのruntimeが両方ある場合は、バージョンが新しいほうを使います
- `Download NDI Runtime...` を押すと、NDI公式のNDI Runtimeインストーラーの配布ページ（Windowsは `http://ndi.link/NDIRedistV6`、macOSは `http://ndi.link/NDIRedistV6Apple`）をブラウザで開きます。インストール時にNDIのライセンスへの同意が必要です
- NDI runtimeをインストールまたは更新したあとは、WebFrameBridgeを再起動してください
- 環境変数 `FRAMEBRIDGE_NDI_RUNTIME` にDLL（macOSでは `libndi.dylib`）の絶対パスを指定すると、バージョンに関係なくそのruntimeを使います

### Spout2

1. Windowsで `build-real\WebFrameBridge.exe` を起動します。
2. `Output` を `Spout2` または `NDI + Spout2` にします。
3. `Name` を設定し、`Load` して `Play` します。
4. OBSでSpout2 Sourceを追加し、WebFrameBridgeのソース名を選びます。

ソースが見つからない場合は、`build-real` を使っているか、出力名が自動採番されていないか、OBS側でソース一覧を再選択できるかを確認してください。

### Syphon

1. macOSで `WebFrameBridge.app` を起動します。
2. `Output` を `Syphon` または `NDI + Syphon` にします。
3. `Name` を設定し、`Load` して `Play` します。
4. OBSで「Syphon Client」ソースを追加し、`WebFrameBridge` のサーバーから出力名を選びます。

Syphonは受信側が接続しているあいだだけフレームを送ります。ソースが一覧に出ない場合は、OBS側でソース一覧を再読み込みしてください。

## CLI例

Previewだけで自動再生:

```powershell
.\build-real\WebFrameBridge.exe --url "https://example.com/video.mp4" --output preview --autoplay
```

NDIへ送信:

```powershell
.\build-real\WebFrameBridge.exe --url "https://example.com/video.mp4" --name "Program" --output ndi --width 1920 --height 1080 --fps 30 --autoplay --audio on
```

Spout2へ送信:

```powershell
.\build-real\WebFrameBridge.exe --url "https://example.com/video.mp4" --name "SpoutProgram" --output spout --width 1920 --height 1080 --fps 30 --autoplay
```

NDIとSpout2へ同時送信:

```powershell
.\build-real\WebFrameBridge.exe --url "https://example.com/video.mp4" --name "ProgramBoth" --output ndi-spout --width 1920 --height 1080 --fps 30 --autoplay --audio on
```

macOSでNDIとSyphonへ同時送信:

```bash
./build-mac/WebFrameBridge.app/Contents/MacOS/WebFrameBridge --url "https://example.com/video.mp4" --name "ProgramMac" --output ndi-syphon --width 1920 --height 1080 --fps 30 --autoplay
```

ループ再生、音声OFF:

```powershell
.\build-real\WebFrameBridge.exe --url "https://example.com/live.m3u8" --name "LoopPreview" --output preview --autoplay --loop --audio off
```

CLI引数:

- `--url <url>`
- `--name <source name>`
- `--output preview|ndi|spout|ndi-spout|syphon|ndi-syphon`
- `--width <pixels>`
- `--height <pixels>`
- `--fps <rate>`
- `--autoplay`
- `--loop`
- `--audio on|off`

`--output` は `spout2`、`both`、`all`、`ndi+spout`、`ndi+syphon` などの別名も受け付けます。`both` と `all` は `ndi-spout` の意味です。

## YouTube URL

YouTube URLはmpvのytdl hookから `yt-dlp` または `youtube-dl` を使って再生します。Cookieは既定で使いません。

解決に失敗する場合は、次を確認してください。

- `yt-dlp` がインストールされているか
- `yt-dlp` が古くないか
- `app
ode
ode.exe` があるか
- 対象URLがログイン、年齢確認、地域制限、メンバー限定などCookieや認証を要求していないか
- 必要に応じて `FRAMEBRIDGE_YTDLP_EXTRACTOR_ARGS` でCookieを使わない範囲のextractor設定を渡せるか

yt-dlpはYouTubeの解析にJavaScript実行環境（Node.js）を使います。見つからないと多くの形式が取得できず、`HTTP 403` で失敗します。公開ZIPには同梱しています。別の場所のNode.jsを使う場合は環境変数 `FRAMEBRIDGE_NODE` に `node.exe` の絶対パスを、Denoを使う場合は `FRAMEBRIDGE_DENO` に `deno.exe` の絶対パスを指定します。

### yt-dlpの更新

YouTube側の仕様変更により、古い `yt-dlp` では急に再生できなくなることがあります（ログに `HTTP error 403 Forbidden` が出るなど）。メニューの `Tools` → `Check yt-dlp Updates...` から更新できます。

- ダイアログを開くと、アプリが使用している `yt-dlp` のパス、インストール済みバージョン、GitHub上の最新バージョンを表示します
- `Update yt-dlp` は `yt-dlp -U`（yt-dlp自身の更新機能。公式リリースを取得してチェックサムを検証します）を実行し、完了後にバージョンを再確認します
- `yt-dlp.exe` のあるフォルダに書き込み権限が必要です。`Program Files` など書き込めない場所に置いている場合は、書き込めるフォルダへ移すか手動で差し替えてください
- 自己更新は `yt-dlp` のみ対応です。`youtube-dl` やpip / パッケージマネージャーで入れた `yt-dlp` は、それぞれの方法で更新してください
- 更新後の `yt-dlp` は次に読み込むURLから使用されます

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
windeployqt --compiler-runtime --force build-real\WebFrameBridge.exe
```

### OBSでNDI/Spout2/Syphonが見えない

- `build-real\WebFrameBridge.exe` を使っているか確認します。
- `Output` が `Preview` になっていないか確認します。
- `Name` が自動採番されていないか、アプリ下部の出力ステータスを確認します。
- OBS側でソース一覧を再選択、またはOBSを再起動します。
- NDI runtime、OBS NDI plugin、Spout2 pluginが導入済みか確認します。NDI runtimeは `Tools` → `NDI Runtime...` で確認できます。
- Spout2はWindowsのみ、SyphonはmacOSのみです。
- macOSでNDIが見えない場合は、ローカルネットワークの許可を確認します（[NDI runtime](#ndi-runtime) 参照）。
- ログにNDI/Spout2 sender開始や警告が出ていないか確認します。

### 画面が黒い、または途中で止まる

- まずMP4の直リンクで再生できるか確認します。
- HLSやYouTubeの場合は、ffmpeg/yt-dlpの解決に失敗していないかログを確認します。
- 解像度やFPSを下げて負荷を落とします。
- OBS側のバッファ設定や低遅延設定を見直します。

### macOSで「開発元を検証できません」と表示される

公開ZIPのアプリはad hoc署名で、Appleの公証（notarization）を受けていません。Finderで `WebFrameBridge.app` をControlキーを押しながらクリックし、「開く」を選んでください。それでも開けない場合は、次を実行します。

```bash
xattr -dr com.apple.quarantine /Applications/WebFrameBridge.app
```

### seekやサムネイルが使えない

ライブ配信などdurationを取得できないURLでは、再生位置バーとホバーサムネイルは無効になります。
