# WebFrameBridge

WebFrameBridgeはURL動画をQt 6 GUIで読み込み、libmpv render APIで描画したOpenGLフレームをPreview/NDI®/Spout2/Syphonへ分配するC++/CMakeアプリです。1つのプロセスが扱う動画と出力ソースは1つずつなので、複数のプロセスを同時に起動すれば、それぞれ別のURLと出力名で使えます。

![WebFrameBridgeのメイン画面。上部のPreviewにテストパターン映像が表示され、下部にURL、再生操作、出力名、出力方式、解像度、FPS、キューの欄が並んでいる](docs/images/main-window.png)

## 主な機能

- MP4 URL、HLS URL、YouTube URLの再生
- Preview、NDI、Spout2、NDI + Spout2、Syphon、NDI + Syphonの出力方式
- Spout2出力はWindowsのみ、Syphon出力はmacOSのみで有効化し、対応していないOSでは警告を出してクラッシュせずに継続
- URL、再生、一時停止、停止、音量、ミュート、ループ、音声出力、出力名、出力方式、幅/高さ/FPSのGUI操作
- 再生位置バー、クリック/ドラッグseek、ホバーサムネイル
- JSON設定保存とファイルログ
- NDI/Spout2/Syphon SDKなしでもビルドできるスタブ構成

![再生位置バーにカーソルを合わせ、01:02の位置のサムネイルがポップアップで表示されている画面](docs/images/hover-thumbnail.png)

## ダウンロード

最新版は [Releases の Latest](https://github.com/yattuLizard/webframe-bridge/releases/latest) からダウンロードでき、以前のバージョンは [Releases](https://github.com/yattuLizard/webframe-bridge/releases) にあります。ファイル名の `<version>` には `1.2.2` のようなバージョンが入ります。

### Windows（x64）

| ファイル | 内容 |
| --- | --- |
| `WebFrameBridge-v<version>-windows-x64.zip` | 標準版。NDI runtimeは含みません。NDI出力を使う場合は [NDI Tools / Runtime](https://ndi.video/tools/) を別途インストールしてください |
| `WebFrameBridge-v<version>-windows-x64-ndi.zip` | NDI runtime同梱版。同梱のNDI runtimeにはNDI License Agreementが適用されます |
| `WebFrameBridge-v<version>-lgpl-runtime-source.zip` | Windows版に同梱しているFFmpeg / libmpvのソースとビルド記録、yt-dlpのソース、LGPL / GPLの条項を含むMSYS2依存パッケージのソース |
| `WebFrameBridge-v<version>-third-party-source.zip` | Windows版に同梱しているQt、GCC runtime、Node.js、`yt-dlp.exe` 内のコピーレフトなパッケージのソース |

### macOS（Apple Silicon、macOS 27.2以降）

| ファイル | 内容 |
| --- | --- |
| `WebFrameBridge-v<version>-macos-arm64.zip` | 標準版。NDI runtimeは含みません。NDI出力を使う場合は [NDI Tools / Runtime](https://ndi.video/tools/) を別途インストールしてください |
| `WebFrameBridge-v<version>-macos-arm64-ndi.zip` | NDI runtime同梱版。同梱のNDI runtimeにはNDI SDK License Agreementが適用されます |
| `WebFrameBridge-v<version>-macos-lgpl-runtime-source.zip` | macOS版に同梱しているFFmpeg / libmpv、yt-dlp、Syphonのソースとビルド記録 |
| `WebFrameBridge-v<version>-macos-third-party-source.zip` | macOS版に同梱しているQt、Homebrew由来のライブラリ、Node.js、`yt-dlp_macos` 内のコピーレフトなパッケージのソース |

macOS版はAppleの公証（notarization）を受けていません。初回はZIP内の `START_HERE.txt` の手順で開いてください。Intel Macと、27.2より前のmacOSでは動きません。

NDI runtimeのバージョンと場所は、アプリの `Tools` → `NDI Runtime...` で確認でき、そこからNDI公式のNDI Runtimeインストーラーを入手できます。

YouTubeが再生できなくなった場合は、アプリの `Tools` → `Check yt-dlp Updates...` から同梱のyt-dlpを更新してください。同梱している公式のyt-dlp（Windowsは `yt-dlp.exe`、macOSは `yt-dlp_macos`）はGPL-3.0-or-laterで配布されています。YouTubeの解析に必要なJavaScript実行環境として、公式のNode.jsも同梱しています。詳しくは [Third-party notices](THIRD_PARTY_NOTICES.md) を参照してください。

## 利用上の注意

WebFrameBridgeは、利用者が正当にアクセスでき、使用する権利を持つ映像・音声を処理するためのツールです。配信サービスの利用規約、著作権法、コンテンツのライセンス条件を守って使用してください。

## すぐ試す

Windowsの公開ZIPを使う場合は、ZIPを必ず展開してから `Start-WebFrameBridge.cmd` を起動してください。ZIPビューアの中から直接 `WebFrameBridge.exe` を起動すると、同梱DLLが見つからず何も起こらないことがあります。アプリ本体は `app\WebFrameBridge.exe` で、標準ZIPには `app\Qt6Core.dll` などのQt runtimeと `app\platforms\qwindows.dll` を同梱します。

macOSの公開ZIPを使う場合は、展開した `WebFrameBridge.app` を「アプリケーション」フォルダなどに移してから起動してください。

実SDK入りのNDI/Spout2出力を確認する場合:

```powershell
.\build-real\WebFrameBridge.exe
```

SDKなしスタブビルドを確認する場合:

```powershell
.\build-mingw\WebFrameBridge.exe
```

OBSでNDI/Spout2の受信を確認するときは `build-real\WebFrameBridge.exe` を使います。`build-mingw` はSDKなしのスタブ出力なので、アプリ上は動いて見えても実際のNDI/Spout2 senderは作られません。

`Qt6Core.dll` などが見つからない場合は、Qtの `bin` を `PATH` に追加するか、次を実行してください。

```powershell
windeployqt --compiler-runtime --force build-real\WebFrameBridge.exe
```

## CLI例

NDI + Spout2へ同時出力:

```powershell
.\build-real\WebFrameBridge.exe --url "https://example.com/video.mp4" --name "Program" --output ndi-spout --width 1920 --height 1080 --fps 30 --autoplay --audio on
```

Previewのみ:

```powershell
.\build-real\WebFrameBridge.exe --url "https://example.com/video.mp4" --output preview --autoplay
```

受け付けるCLI引数:

- `--url <url>`
- `--name <source name>`
- `--output preview|ndi|spout|ndi-spout|syphon|ndi-syphon`
- `--width <pixels>`
- `--height <pixels>`
- `--fps <rate>`
- `--autoplay`
- `--loop`
- `--audio on|off`

## 出力方式

| Output | 内容 | 備考 |
| --- | --- | --- |
| `preview` | アプリ内Previewのみ | libmpv render APIで描画 |
| `ndi` | NDIへ映像を送信 | 実送信にはNDI SDK/runtimeが必要 |
| `spout` | Spout2へ映像を送信 | Windowsのみ。OpenGL textureを送信 |
| `ndi-spout` | NDIとSpout2へ同じ映像を同時送信 | 非WindowsではSpout2を警告してNDI継続 |
| `syphon` | Syphonへ映像を送信 | macOSのみ。OpenGL textureを送信 |
| `ndi-syphon` | NDIとSyphonへ同じ映像を同時送信 | macOS以外ではSyphonを警告してNDI継続 |

出力名が既存senderと重複する場合は `Name`, `Name-2`, `Name-3` のように自動採番します。

## 公開配布とライセンス

WebFrameBridge本体はApache-2.0です。public binary packageには `LICENSE`、`THIRD_PARTY_NOTICES.md`、`SOURCE_OFFER.md`、`licenses/`、`runtime-manifest.json`、`package-verification.json` を同梱します。アプリ内では `Help` → `Licenses...` からライセンス文書を確認できます。

Windows公開ZIPに同梱する `ffmpeg.exe` と `libmpv-2.dll` は、`scripts/build-lgpl-runtimes-windows.ps1` でLGPL構成として自前ビルドしたものだけを使います。`scripts/package-public-release-windows.ps1` は `--enable-gpl`、`--enable-nonfree`、`libx264`/`libx265`/`libxvid` などのGPL/非フリー構成や依存DLL名を検出すると失敗します。libmpv/ffmpegが必要とするMSYS2 MinGW64 DLLは再帰的にたどって同梱します。このときQt用MinGW runtimeとDLL名が衝突しないよう、FFmpeg/libmpv側のDLLだけを `fbstdcxx-6.dll` などのprivate alias名へ切り替えます。MSYS2側のlicense directoryも `licenses/MSYS2-MinGW64/` に含めます。標準ZIPにはQt runtime、`app/yt-dlp/yt-dlp.exe`、`app/node/node.exe`、`app/SpoutLibrary.dll` も含め、各ファイルのSHA-256を `package-verification.json` に記録します。

配布ZIPは `NDIなし標準版` と `NDI同梱版` を分けます。開発用の `build-real` ディレクトリはそのまま公開配布物にしません。特にローカル確認用の `build-real\ffmpeg.exe` はGPLv3-or-later表示のため、公開ZIPには含めません。NDI同梱版は `app/Processing.NDI.Lib.x64.dll`、`licenses/NDI/NDI License Agreement.pdf`、`licenses/NDI/Processing.NDI.Lib.Licenses.txt` を追加して作成します。作成するのは、NDI SDK/runtimeの再配布条件を確認し、EULAの要求をアプリ内表示、README/docs、Release notes、同梱ライセンス文書でカバーした場合だけです。NDI DLLはアプリフォルダに置き、Windows system pathへインストールしません。NDI Toolsは同梱しません。

macOS公開ZIPに同梱する libmpv と FFmpeg も、`scripts/build-lgpl-runtimes-macos.sh` でLGPL構成として自前ビルドしたものだけを使います。HomebrewのFFmpegはGPL構成なので同梱しません。libmpvが使うHomebrewのライブラリは `WebFrameBridge.app/Contents/Frameworks/` にコピーし、formula、バージョン、ライセンスを `licenses/Homebrew/BUNDLED-PACKAGES.txt` と `package-verification.json` に記録します。GPLのみのライセンスのライブラリが混ざると、package scriptは失敗します。Syphon.frameworkはBSD-3-Clauseで、ライセンス文書を `licenses/Syphon/` に入れます。

NDI® is a registered trademark of Vizrt NDI AB. NDI information and tools are available from <https://ndi.video/> and <https://ndi.video/tools/>.

## ドキュメント

- [使い方](docs/usage.md): GUI操作、OBS受信、CLI例、トラブルシュート
- [ビルドと依存関係](docs/build.md): Qt、NDI、Spout2、Syphon、libmpv、ffmpeg、公開ZIP作成（Windows / macOS）
- [公開配布ポリシー](docs/public-release.md): release assetに含めるruntimeとライセンス文書
- [MVPステータス](docs/mvp-status.md): 実装済み、既知の制限、次にやること
- [Third-party notices](THIRD_PARTY_NOTICES.md): 配布物に同梱するthird-party notice
- [Source offer](SOURCE_OFFER.md): LGPL系コンポーネントのsource/relinking情報

## 開発確認

SDKなし構成:

```powershell
cmake -S . -B build-mingw -DFRAMEBRIDGE_WITH_NDI=OFF -DFRAMEBRIDGE_WITH_SPOUT2=OFF
cmake --build build-mingw
ctest --test-dir build-mingw --output-on-failure
```

SDKあり構成:

```powershell
cmake --build build-real
ctest --test-dir build-real --output-on-failure
```

macOS:

```bash
cmake -S . -B build-mac -G Ninja -DCMAKE_PREFIX_PATH="$(brew --prefix qt)" -DFRAMEBRIDGE_WITH_NDI=ON -DFRAMEBRIDGE_WITH_SYPHON=ON
cmake --build build-mac
ctest --test-dir build-mac --output-on-failure
```
