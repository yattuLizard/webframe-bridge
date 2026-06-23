# MVPステータス

このメモは、現在のWebFrameBridge MVPの実装状況をまとめたものです。使い方は [usage.md](usage.md)、ビルド手順は [build.md](build.md) を参照してください。

## 実装済み

- Qt 6 Widgetsアプリとして起動
- `--url`、`--name`、`--output`、`--width`、`--height`、`--fps`、`--autoplay`、`--loop`、`--audio` のCLI解析
- `QStandardPaths::AppConfigLocation/settings.json` へのJSON設定保存
- `QStandardPaths::AppDataLocation/logs/WebFrameBridge.log` へのファイルログ出力
- `OutputManager` / `IOutputSink` によるPreview/NDI/Spout2抽象化
- SDKなしでもビルドできる `StubNdiOutput` / `StubSpoutOutput`
- Windows以外でSpout2を指定した場合に警告して継続する `UnsupportedSpoutOutput`
- 出力名重複時の `Name`、`Name-2`、`Name-3` 形式の自動採番
- NDIとSpout2の同時出力モード `ndi-spout`
- libmpv render APIで描画したOpenGLフレームをPreviewへ表示する再生経路
- Spout2へOpenGL textureを `SendTexture` で送信するGPU経路
- NDIへOpenGL FBOからPBO readbackした `VideoFrame` を送信する経路
- mpvによるローカル音声再生とミュート/音量制御
- MP4 URL / HLS URLの再生
- YouTube URLをmpvのytdl hookから `yt-dlp` / `youtube-dl` でCookieなし再生する暫定対応
- 再生位置バーのクリック/ドラッグseek
- 再生位置バーのホバーサムネイル表示
- GUI操作:
  - URL
  - Load
  - Play
  - Pause
  - Stop
  - Position
  - Volume
  - Mute
  - Loop
  - Audio output
  - Name
  - Output
  - Width / Height / FPS
- NDI SDK / Spout2 SDKを検出して実装クラスへ切り替えるCMake骨格
- SDK有効時の実NDI送信
- Windows SDK有効時の実Spout2送信

## 既知の制限

- NDI音声送信はmpv render経路では未接続です。
- NDI映像はPBO readbackを使いますが、GPU zero-copyではありません。
- durationを取得できないライブ配信などでは、seekとホバーサムネイルは無効になります。
- Cookieや認証が必要なYouTube URLは、Cookieを使わない方針の範囲では再生できない場合があります。
- Spout2はWindows専用です。Spout2音声出力はありません。
- ffmpegはホバーサムネイル生成と旧キャプチャ実装に残っています。
- インストーラや配布パッケージは未実装です。

## 確認済みコマンド

この環境では、Qt 6.8.3 / MinGW / NDI SDK / Spout2 SDKを使った構成で次を確認しています。

```powershell
cmake -S . -B build -DFRAMEBRIDGE_WITH_NDI=OFF -DFRAMEBRIDGE_WITH_SPOUT2=OFF
cmake --build build
ctest --test-dir build --output-on-failure
cmake -S . -B build-sdk -DFRAMEBRIDGE_WITH_NDI=ON -DFRAMEBRIDGE_WITH_SPOUT2=ON -DNDI_ROOT="C:\Program Files\NDI\NDI 6 SDK" -DSPOUT2_ROOT=C:\SDK\Spout2
cmake --build build-sdk
ctest --test-dir build-sdk --output-on-failure
```

`build` はSDKなしスタブ構成、`build-sdk` はNDI/Spout2 SDK有効構成の例です。

## 次にやること

1. NDI音声をmpv render経路へ接続する方式を決める。
2. NDI receiver / Spout2 receiverを使った手動確認手順を、環境別の検証メモとして蓄積する。
3. PBO readback頻度、FBOサイズ、Spout2 invert設定を実機OBSで調整する。
4. Windows/macOS/Linux向けの配布パッケージを作成する。
5. Cookieを使わない範囲で、認証が絡むURLの扱い方針を整理する。
