# MVPステータス

このメモは現在のWebFrameBridge MVPの実装状況をまとめたものです。使い方は [usage.md](usage.md)、ビルド手順は [build.md](build.md) を参照してください。

## 実装済み

- Qt 6 Widgetsアプリとして起動
- `--url`、`--name`、`--output`、`--width`、`--height`、`--fps`、`--autoplay`、`--loop`、`--audio` のCLI解析
- `QStandardPaths::AppConfigLocation/settings.json` へのJSON設定保存
- `QStandardPaths::AppDataLocation/logs/WebFrameBridge.log` へのファイルログ出力
- `OutputManager` / `IOutputSink` によるPreview/NDI/Spout2/Syphon抽象化
- SDKなしでもビルドできる `StubNdiOutput` / `StubSpoutOutput`
- Windows以外でSpout2を指定した場合に警告して継続する `UnsupportedSpoutOutput`
- 出力名が重複したときの `Name`、`Name-2`、`Name-3` 形式の自動採番
- NDIとSpout2の同時出力モード `ndi-spout`
- macOSのSyphon出力 `syphon` と、NDIとの同時出力モード `ndi-syphon`（macOS以外では警告して継続）
- libmpv render APIで描画したOpenGLフレームをPreviewへ表示する再生経路
- Spout2へOpenGL textureを `SendTexture` で送信するGPU経路
- NDIへOpenGL FBOからPBO readbackした `VideoFrame` を送信する経路
- mpvによるローカル音声再生とミュート/音量制御
- MP4 URL / HLS URLの再生
- YouTube URLをmpvのytdl hookから `yt-dlp` / `youtube-dl` でCookieなし再生する暫定対応
- yt-dlpにJavaScript実行環境として同梱のNode.jsを `--js-runtimes` で渡すYouTube再生
- `Tools` → `Check yt-dlp Updates...` によるyt-dlpの更新確認と自己更新
- インストール済みNDI runtimeの検出と、`Tools` → `NDI Runtime...` によるバージョンと場所の表示
- `Help` → `Licenses...` によるライセンス文書の表示
- `scripts/package-public-release-windows.ps1` によるWindows x64向け公開ZIP（標準版、NDI同梱版）とsource ZIPの作成
- `scripts/package-public-release-macos.py` によるmacOS向け公開ZIP（標準版、NDI同梱版）とsource ZIPの作成
- macOSでのNDI runtime（`libndi.dylib`）の検出とバージョン表示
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
- macOSでSyphon.framework有効時の実Syphon送信（SyphonOpenGLServer）

## 既知の制限

- NDI音声送信はmpv render経路では未接続です。
- NDI映像はPBO readbackを使いますが、GPU zero-copyではありません。
- durationを取得できないライブ配信などでは、seekとホバーサムネイルは無効になります。
- Cookieや認証が必要なYouTube URLは、Cookieを使わない方針の範囲では再生できない場合があります。
- Spout2はWindows専用、SyphonはmacOS専用です。どちらも音声出力はありません。
- ffmpegはホバーサムネイル生成と旧キャプチャ実装に残っています。
- インストーラは未実装です。配布パッケージはWindows x64向けとmacOS向けのZIPです。
- macOS版はad hoc署名で、Appleの公証（notarization）を受けていません。初回起動時にGatekeeperの確認が必要です。
- macOSの公開ZIPは、ビルドしたMacと同じCPUアーキテクチャ向けです（Universal Binaryではありません）。

## 確認済みコマンド

この環境では、Qt 6.8.3 / MinGW / NDI SDK / Spout2 SDKを使った構成で次を確認しています。

```powershell
cmake --build build-mingw
ctest --test-dir build-mingw --output-on-failure
cmake --build build-real
ctest --test-dir build-real --output-on-failure
windeployqt --compiler-runtime --force build-real\WebFrameBridge.exe
```

`build-mingw` はSDKなしスタブ構成、`build-real` はNDI/Spout2 SDK有効構成です。`windeployqt` は成功しますが、この環境では `dxcompiler.dll` / `dxil.dll` が見つからない警告が残る場合があります。

macOS（Apple Silicon、Homebrew の Qt 6、NDI SDK for Apple、Syphon.framework）では次を確認しています。

```bash
cmake --build build-mac
ctest --test-dir build-mac --output-on-failure
```

`build-mac` はNDI/Syphon有効構成です。NDI受信側とSyphonクライアントで、映像の解像度と上下の向きが正しいことを確認しています。

## 次にやること

1. NDI音声をmpv render経路へ接続する方式を決める。
2. NDI receiver / Spout2 receiverを使った手動確認手順を、環境別の検証メモとして蓄積する。
3. PBO readback頻度、FBOサイズ、Spout2 invert設定を実機OBSで調整する。
4. Linux向けの配布パッケージを作成する。macOS版の公証（notarization）とUniversal Binary化を検討する。
5. Cookieを使わない範囲で、認証が絡むURLの扱い方針を整理する。
