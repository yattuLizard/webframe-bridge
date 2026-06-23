# WebFrameBridge

WebFrameBridgeは、URL動画をQt 6 GUIで読み込み、libmpv render APIで描画したOpenGLフレームをPreview/NDI/Spout2へ分配するC++/CMakeアプリです。1プロセス=1動画=1出力ソースとして動作するため、複数プロセスを同時起動して別々のURLと別々の出力名で使えます。

## すぐ試す

SDKなしスタブ構成でビルドして起動する場合:

```powershell
cmake -S . -B build -DFRAMEBRIDGE_WITH_NDI=OFF -DFRAMEBRIDGE_WITH_SPOUT2=OFF
cmake --build build
.\build\WebFrameBridge.exe
```

WindowsでQtのMinGWパッケージを使う場合は、configure時に `-G "MinGW Makefiles"` を追加してください。

NDI/Spout2 SDKを使う場合は [ビルドと依存関係](docs/build.md) を参照してSDK有効構成を作成してください。

`Qt6Core.dll` などが見つからない場合は、Qtの `bin` を `PATH` に追加するか、ビルドした実行ファイルへ次のデプロイを実行します。

```powershell
windeployqt --compiler-runtime --force build\WebFrameBridge.exe
```

## 主な機能

- MP4 URL、HLS URL、YouTube URLをlibmpv render APIで再生
- YouTube URLはmpvのytdl hookから `yt-dlp` または `youtube-dl` をCookieなしで利用
- Preview、NDI、Spout2、NDI + Spout2 の出力方式
- Spout2はWindowsのみ有効。Linux/macOSで指定しても警告して継続
- URL、Load、Play、Pause、Stop、Volume、Mute、Loop、Audio output、Name、Output、Width、Height、FPSのGUI操作
- 再生位置バーのクリック/ドラッグseek
- 再生位置バーのホバーサムネイル表示
- JSON設定保存とファイルログ出力
- NDI/Spout2 SDKなしでもビルドできるスタブ構成

## ドキュメント

- [使い方](docs/usage.md): GUI操作、OBS受信、CLI例、トラブルシュート
- [ビルドと依存関係](docs/build.md): Qt/ffmpeg/NDI/Spout2の導入、CMakeオプション、デプロイ
- [公開パッケージ方針](docs/public-release.md): release assetに含めるruntimeとライセンス文書
- [開発状況](docs/mvp-status.md): 実装済み、既知の制限、次にやること
- [Third-party notices](THIRD_PARTY_NOTICES.md): 配布物に同梱する正式なthird-party notice
- [Source offer](SOURCE_OFFER.md): LGPL/GPL系コンポーネントのsource/relinking情報

## CLIクイック例

NDI + Spout2へ同時出力:

```powershell
.\build\WebFrameBridge.exe --url "https://example.com/video.mp4" --name "Program" --output ndi-spout --width 1920 --height 1080 --fps 30 --autoplay --audio on
```

Previewのみ:

```powershell
.\build\WebFrameBridge.exe --url "https://example.com/video.mp4" --output preview --autoplay
```

受け付けるCLI引数:

- `--url <url>`
- `--name <source name>`
- `--output preview|ndi|spout|ndi-spout`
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
| `ndi` | NDIへ映像を送信 | OpenGL FBOからPBO readbackして送信。実送信にはNDI SDK/runtimeが必要 |
| `spout` | Spout2へ映像を送信 | Windowsのみ。OpenGL textureをSendTextureで送信 |
| `ndi-spout` | NDIとSpout2へ同じ映像を同時送信 | 非WindowsではSpout2を警告してNDI継続 |

出力名が既存senderと重複する場合は `Name`、`Name-2`、`Name-3` のように自動採番します。

## 重要な制限

- Spout2は映像専用です。NDI音声送信はmpv render経路では未接続です。
- YouTube再生は `yt-dlp` / `youtube-dl` と対象URLの公開状態に依存します。Cookieが必要なURLは既定方針では扱いません。
- ffmpegはホバーサムネイル生成と旧キャプチャ実装に残っていますが、通常のPreview/NDI/Spout2映像送出の主経路では使いません。
- インストーラや配布パッケージは未実装です。

## 公開配布時のライセンスについて

WebFrameBridge本体はApache-2.0です。標準のpublic binary packageには [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)、[SOURCE_OFFER.md](SOURCE_OFFER.md)、`licenses/` を同梱します。ローカルのビルドディレクトリはそのまま公開配布物にしません。FFmpeg command-line executableとNDI runtime DLLは、標準公開パッケージには含めない方針です。

アプリ内では `Help` > `Licenses...` からWebFrameBridge本体のライセンス本文、third-party notices、source offer、各ライセンス本文を確認できます。

## ビルドの確認

SDKなし構成:

```powershell
cmake -S . -B build -DFRAMEBRIDGE_WITH_NDI=OFF -DFRAMEBRIDGE_WITH_SPOUT2=OFF
cmake --build build
ctest --test-dir build --output-on-failure
```

SDKあり構成:

```powershell
cmake -S . -B build-sdk -DFRAMEBRIDGE_WITH_NDI=ON -DFRAMEBRIDGE_WITH_SPOUT2=ON -DNDI_ROOT="C:\Program Files\NDI\NDI 6 SDK" -DSPOUT2_ROOT=C:\SDK\Spout2
cmake --build build-sdk
ctest --test-dir build-sdk --output-on-failure
```
