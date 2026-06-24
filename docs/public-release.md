# Public Release Policy

この文書は、WebFrameBridge `v0.1.0-mvp.1` をDraft Prereleaseとして配布するためのライセンスゲートと手順をまとめたものです。これは法的助言ではありません。公開前の実務チェックとして、各プロジェクトの公式ライセンス文書と生成されたmanifest / verificationを必ず確認してください。

## Release assets

公開Releaseには次のassetを置きます。

1. `WebFrameBridge-v0.1.0-mvp.1-windows-x64.zip`
   - NDI runtimeを含めない標準版
   - Qt runtime、LGPL構成のFFmpeg / libmpv、Spout2 runtime、yt-dlp、license / notice / source offerを含める
2. `WebFrameBridge-v0.1.0-mvp.1-windows-x64-ndi.zip`
   - 標準版にNDI runtime DLLとNDIライセンス文書を追加した版
   - NDI SDK/runtimeの再配布条件を確認し、EULA要求をREADME、アプリ内表示、third-party notice、同梱ライセンス文書でカバーした場合だけ作成・公開する
3. `WebFrameBridge-v0.1.0-mvp.1-lgpl-runtime-source.zip`
   - FFmpeg / mpvの対応source archive、diff、configure / Meson logs、`runtime-manifest.json` を含める

NDIの再配布条件を確認できない場合、Releaseには標準ZIPとLGPL runtime source ZIPだけを含めます。

## 含めないもの

公開ZIPには次を含めません。

- `.git/`
- `.github/`
- 内部用設定ディレクトリ
- ローカル依存キャッシュディレクトリ
- `build/`
- `build-*`
- `build-real/`
- `build-pr*/`
- 開発用ログ、過去ビルド、未監査バイナリ
- GPL表示の `ffmpeg.exe`
- 証跡不明の `libmpv-2.dll`

公開ZIPは開発ディレクトリを丸ごと圧縮せず、`scripts/package-public-release-windows.ps1` が作るstaging内容だけを圧縮します。

## LGPL runtime gate

公開ZIPに入れるFFmpegとlibmpvは、`scripts/build-lgpl-runtimes-windows.ps1` で作成したLGPL自前ビルドruntimeだけを使います。

必須のFFmpeg条件:

- `--disable-gpl`
- `--disable-nonfree`
- `--enable-shared`
- `--disable-static`
- `--enable-libx264` / `--enable-libx265` / `--enable-libxvid` を使わない

必須のmpv条件:

- `-Dlibmpv=true`
- `-Dgpl=false`
- `-Ddefault_library=shared`
- `-Dlua=lua5.1`
- FFmpegを含むリンク先がLGPL互換である

package scriptは次を検査します。

- `ffmpeg.exe -L` がLGPL表示であること
- `ffmpeg.exe -version` にGPL / nonfree flagがないこと
- `runtime-manifest.json` に `license_mode: LGPL` と `-Dgpl=false` が記録されていること
- `runtime-manifest.json` のartifact SHA-256と実ファイルが一致すること
- コピー後のruntime dependency名に `x264`、`x265`、`libxvid`、`xvidcore` がないこと
- `app/ffmpeg/ffmpeg.exe` と `app/mpv/libmpv-2.dll` のDLL依存を再帰的にコピーできること

MSYS2 MinGW64 DLLを同梱した場合は、対応するlicense directoryを `licenses/MSYS2-MinGW64/` に含め、`package-verification.json` にファイル名、コピー元種別、SHA-256を記録します。

## Package commands

標準版:

```powershell
.\scripts\package-public-release-windows.ps1 `
  -BuildDir build-release `
  -PackageName WebFrameBridge-v0.1.0-mvp.1-windows-x64 `
  -SourcePackageName WebFrameBridge-v0.1.0-mvp.1-lgpl-runtime-source `
  -YtDlpPath C:\tools\yt-dlp\yt-dlp.exe
```

NDI同梱版:

```powershell
.\scripts\package-public-release-windows.ps1 `
  -BuildDir build-release `
  -PackageName WebFrameBridge-v0.1.0-mvp.1-windows-x64-ndi `
  -IncludeNdiRuntime `
  -NdiRuntimeDir "C:\Program Files\NDI\NDI 6 Runtime\v6" `
  -YtDlpPath C:\tools\yt-dlp\yt-dlp.exe `
  -SkipSourceArchive
```

`-SkipYtDlp` と `-SkipSpout2Runtime` は検証用です。公開標準ZIPでは原則使いません。

## NDI runtime

標準公開ZIPにはNDI runtime DLLを含めません。NDI出力を使うユーザーは、NDI/Vizrtが提供するruntimeまたはtoolsを別途インストールします。

NDI同梱ZIPを配布する場合は、NDI SDK/runtimeの再配布条件を確認したうえで、次を満たします。

アプリ/文書側の条件:

- Output選択UIの近くに `ndi.video` へのリンクを表示する
- About / Licenses画面で `NDI® is a registered trademark of Vizrt NDI AB` を確認できる
- README、docs、Release notesでNDI同梱版がNDI License Agreementの対象であることを書く
- NDI Toolsは同梱せず、必要な場合は `https://ndi.video/tools/` へのリンクを案内する
- NDI DLLはアプリフォルダに置き、Windows system pathへインストールしない

ZIPに含めるNDI material:

- `app/Processing.NDI.Lib.x64.dll`
- `licenses/NDI/Processing.NDI.Lib.Licenses.txt`
- `licenses/NDI/NDI License Agreement.pdf`
- `licenses/NDI-Runtime-Notice.txt`

`package-verification.json` にはNDI runtime同梱有無、NDI DLLとNDIライセンス文書のSHA-256を記録します。

再配布条件を確認できない場合、NDI同梱ZIPは作成・公開しません。

## Release前チェック

```powershell
cmake --build build-release
ctest --test-dir build-release --output-on-failure
.\third_party_build\lgpl-runtimes\windows-x64\install\bin\ffmpeg.exe -L
.\third_party_build\lgpl-runtimes\windows-x64\install\bin\ffmpeg.exe -version
```

ZIP作成後に次を確認します。

- `package-verification.json` が含まれる
- `runtime-manifest.json` が含まれる
- `LICENSE`、`THIRD_PARTY_NOTICES.md`、`SOURCE_OFFER.md`、`licenses/` が含まれる
- 標準ZIPにNDI runtime DLLが入っていない
- NDI同梱ZIPはNDI DLL、NDIライセンス文書、`NDI-Runtime-Notice.txt` を含んでいる
- NDI同梱ZIPの `package-verification.json` で `ndi_runtime.included` が `true` である
- LGPL runtime source ZIPをRelease assetとして同時に置く
- 公開テキストにローカル絶対パスやユーザー名が残っていない

## Release noteに書くこと

- このReleaseはPrereleaseであること
- 標準ZIPはNDI runtimeを含まないこと
- NDI同梱ZIPはNDI License Agreement、`Processing.NDI.Lib.Licenses.txt`、`NDI-Runtime-Notice.txt` を含み、NDI DLLをアプリフォルダに配置していること
- FFmpeg / libmpvはLGPL構成の自前ビルドであること
- 対応source archive、build logs、manifestをsource ZIPとして同時配布していること
- `package-verification.json` で同梱バイナリとSHA-256を確認できること
