# Public release package policy

このページは、WebFrameBridgeのpublic release assetを作るときの配布物方針です。ライセンス通知として実際に同梱する正本は [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md)、[SOURCE_OFFER.md](../SOURCE_OFFER.md)、`licenses/` です。

## 標準公開パッケージに含めるもの

- `WebFrameBridge.exe`
- 実行に必要なQt 6 DLLとQt plugin
- Qt MultimediaがデプロイするFFmpeg backend DLL
- LGPL互換ビルドであることを確認した `libmpv-2.dll`
- YouTube URL対応用の `yt-dlp.exe`
- WindowsのSpout2出力を含める場合の `SpoutLibrary.dll`
- MinGW runtime DLL
- `LICENSE`
- `THIRD_PARTY_NOTICES.md`
- `SOURCE_OFFER.md`
- `licenses/`

## 標準公開パッケージに含めないもの

- Local dependency cache directories
- `CMakeFiles/`
- `Testing/`
- `framebridge_tests.exe`
- `libframebridge_core.a`
- `*.obj`, `*.obj.d`
- `CMakeCache.txt`, `cmake_install.cmake`, `CTestTestfile.cmake`, `Makefile`
- 開発・検証用サンプル動画
- ローカル開発用のFFmpeg command-line executable
- NDI runtime DLL

ローカルのビルドディレクトリは開発・実機確認用です。そのままzip化してpublic releaseにしません。

## FFmpeg CLIの扱い

開発環境に置いたFFmpeg command-line executableは、標準公開パッケージには含めません。

サムネイル生成などでFFmpeg CLIが必要な場合、WebFrameBridgeはユーザーが別途インストールしたFFmpegを `FRAMEBRIDGE_FFMPEG`、`FRAMEBRIDGE_FFMPEG_ROOT`、または `PATH` から探索します。

FFmpeg CLI同梱版を別途出す場合は、そのrelease asset内で次を明記します。

- FFmpegの正確なバージョン
- LGPL/GPLどちらのビルドか
- configure line
- 対応するソース入手先
- `licenses/` に追加するライセンス本文

## NDI runtimeの扱い

標準公開パッケージにはNDI runtime DLLを含めません。NDI出力を使うユーザーは、NDI/Vizrtが提供するruntimeまたはtoolsを別途インストールします。

NDI runtime同梱版を別途出す場合は、NDI SDK/runtimeの再配布条件に従い、SDKに含まれるライセンス文書をrelease assetへ含めます。NDI Toolsは含めません。

NDI runtime同梱版には次を追加します。

- `Processing.NDI.Lib.x64.dll`
- `Processing.NDI.Lib.Licenses.txt`
- `licenses/NDI/NDI SDK License Agreement.pdf`

NDI runtime同梱版のアプリUI、Webサイト、ドキュメントでは <https://ndi.video/> へのリンクをNDI使用箇所の近くに置き、`NDI® is a registered trademark of Vizrt NDI AB` を表示します。公開前に利用可能なNDI SDK最新版を確認し、product releaseで使うSDKが30日以内の要件を満たすか確認します。

## libmpvの扱い

標準公開パッケージに含める `libmpv-2.dll` は、LGPLv2.1-or-later互換ビルドであることを確認したものに限定します。GPLビルドのlibmpvを含めるreleaseは標準公開パッケージとは別扱いにし、release notesとlicense noticeでGPLビルドであることを明示します。

## release asset作成時の確認

```powershell
Get-ChildItem -Recurse path\to\release-package | Select-Object FullName,Length,LastWriteTime
```

公開前に、release package内のファイル一覧がこのページの方針と一致していることを確認します。
