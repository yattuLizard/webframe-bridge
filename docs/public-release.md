# Public Release Policy

この文書は WebFrameBridge を公開 Release として配布する前に満たすライセンス上の条件と、配布の手順をまとめたものです。法的助言ではありません。公開前の実務チェックとして、各プロジェクトの公式ライセンス文書と生成された manifest / verification を必ず確認してください。

- 公開リポジトリ: <https://github.com/yattuLizard/webframe-bridge>
- 次回 Release: `v1.1.0`（yt-dlp の更新確認・自己更新機能を追加）

以下では Release ごとのバージョンを `<version>`（例: `1.1.0`）と書きます。

## Release の流れ

1. `CMakeLists.txt` の `project(... VERSION <version>)` を更新する
2. 同梱する `yt-dlp.exe` を最新版にする（[yt-dlp](#yt-dlp) 参照）
3. `build-release` をビルドし、テストを通す（[Release 前チェック](#release-前チェック) 参照）
4. 標準 ZIP、LGPL runtime source ZIP、必要なら NDI 同梱 ZIP を作る（[Package commands](#package-commands) 参照）
5. ZIP の中身を確認する
6. 公開リポジトリに `v<version>` タグを作り、GitHub Release に asset を置く

`SOURCE_OFFER.md` と `THIRD_PARTY_NOTICES.md` のソース入手先 URL が公開リポジトリを指していることも、Release ごとに確認します。

## Release assets

公開 Release には次の asset を置きます。

1. `WebFrameBridge-v<version>-windows-x64.zip`
   - NDI runtime を含めない標準版
   - Qt runtime、LGPL 構成の FFmpeg / libmpv、Spout2 runtime、yt-dlp、license / notice / source offer を含める
2. `WebFrameBridge-v<version>-windows-x64-ndi.zip`
   - 標準版に NDI runtime DLL と NDI ライセンス文書を追加した版
   - NDI SDK/runtime の再配布条件を確認し、EULA 要求を README、アプリ内表示、third-party notice、同梱ライセンス文書でカバーした場合だけ作成・公開する
3. `WebFrameBridge-v<version>-lgpl-runtime-source.zip`
   - FFmpeg / mpv の対応 source archive、diff、configure / Meson logs、`runtime-manifest.json` を含める

NDI の再配布条件を確認できない場合、Release には標準 ZIP と LGPL runtime source ZIP だけを含めます。

Spout2 runtime（`SpoutLibrary.dll`）は BSD 2-Clause なので、ライセンス文書を付けて標準 ZIP に同梱します。Spout2 のために別 ZIP を作る必要はありません。

## 含めないもの

公開 ZIP には次を含めません。

- `.git/`
- `.github/`
- 内部用設定ディレクトリ
- ローカル依存キャッシュディレクトリ
- `build/`
- `build-*`
- `build-real/`
- 検証用ビルドディレクトリ
- 開発用ログ、過去ビルド、未監査バイナリ
- GPL 表示の `ffmpeg.exe`
- 証跡不明の `libmpv-2.dll`

公開 ZIP は開発ディレクトリを丸ごと圧縮せず、`scripts/package-public-release-windows.ps1` が作る staging 内容だけを圧縮します。

## LGPL runtime gate

公開 ZIP に入れる FFmpeg と libmpv は、`scripts/build-lgpl-runtimes-windows.ps1` で LGPL 構成として自前ビルドした runtime だけを使います。

必須の FFmpeg 条件:

- `--disable-gpl`
- `--disable-nonfree`
- `--enable-shared`
- `--disable-static`
- `--enable-libx264` / `--enable-libx265` / `--enable-libxvid` を使わない

必須の mpv 条件:

- `-Dlibmpv=true`
- `-Dgpl=false`
- `-Ddefault_library=shared`
- `-Dlua=lua5.1`
- FFmpeg を含むリンク先が LGPL 互換である

Package script は次を検査します。

- `ffmpeg.exe -L` が LGPL 表示であること
- `ffmpeg.exe -version` に GPL / nonfree flag がないこと
- `runtime-manifest.json` に `license_mode: LGPL` と `-Dgpl=false` が記録されていること
- `runtime-manifest.json` の artifact SHA-256 と実ファイルが一致すること
- コピー後の runtime dependency 名に `x264`、`x265`、`libxvid`、`xvidcore` がないこと
- `app/ffmpeg/ffmpeg.exe` と `app/mpv/libmpv-2.dll` の DLL 依存を再帰的にコピーできること
- アプリ直下の FFmpeg DLL と `app/mpv` 側の FFmpeg DLL が一致すること
- mpv / FFmpeg 用の MSYS2 MinGW runtime が Qt 用 MinGW runtime と衝突しないよう、同梱 runtime の import name が `fb...` の private DLL 名へ別名化されていること

MSYS2 MinGW64 DLL を同梱した場合は、対応する license directory を `licenses/MSYS2-MinGW64/` に含め、`package-verification.json` にファイル名、コピー元種別、SHA-256、private runtime import 検査結果を記録します。

LGPL runtime を作り直していない場合、source ZIP の中身は前回 Release と同じでかまいません。ただし asset は今回の `<version>` の名前で作り直します。

## yt-dlp

YouTube 側の仕様変更により、古い yt-dlp では YouTube を再生できなくなることがあります。Release ごとに最新の yt-dlp を同梱します。

- Package script は `-YtDlpPath` を省略すると `.deps\yt-dlp\yt-dlp.exe` を使う。ただし環境変数 `FRAMEBRIDGE_YTDLP` が設定されている場合はそちらが優先されるので、Release 作業では未設定にしておく。`-YtDlpPath` を指定する場合は絶対パスで書く
- 事前に `.deps\yt-dlp\yt-dlp.exe --version` を実行し、yt-dlp の最新 Release と一致することを確認する。古い場合は `.deps\yt-dlp\yt-dlp.exe -U` で更新する
- `package-verification.json` には yt-dlp の SHA-256 だけが記録されるため、同梱した yt-dlp のバージョンは Release note に書く
- 利用者は、アプリの `Tools` → `Check yt-dlp Updates...` から同梱 yt-dlp を更新できる

## Package commands

先にバージョンを変数へ入れておきます。

```powershell
$Version = "1.1.0"
```

標準版と LGPL runtime source:

```powershell
.\scripts\package-public-release-windows.ps1 `
  -BuildDir build-release `
  -PackageName "WebFrameBridge-v$Version-windows-x64" `
  -SourcePackageName "WebFrameBridge-v$Version-lgpl-runtime-source"
```

NDI 同梱版:

```powershell
.\scripts\package-public-release-windows.ps1 `
  -BuildDir build-release `
  -PackageName "WebFrameBridge-v$Version-windows-x64-ndi" `
  -IncludeNdiRuntime `
  -NdiRuntimeDir "C:\Program Files\NDI\NDI 6 Runtime\v6" `
  -SkipSourceArchive
```

`-SkipYtDlp` と `-SkipSpout2Runtime` は検証用です。公開標準 ZIP では原則使用しません。

## NDI runtime

標準公開 ZIP には NDI runtime DLL を含めません。NDI 出力を使うユーザーは、NDI/Vizrt が提供する runtime または tools を別途インストールします。

NDI runtime は Vizrt NDI AB の独自ライセンス（NDI License Agreement）で提供されており、WebFrameBridge の Apache-2.0 では配布できません。そのため NDI 同梱版は標準版と別 ZIP にします。

NDI 同梱 ZIP を配布する場合は、Release ごとに NDI SDK/runtime の最新の再配布条件を確認したうえで、次を満たします。

アプリ/文書側の条件:

- `Output` の選択肢 NDI の近くに `ndi.video` へのリンクを表示する
- About / Licenses 画面で `NDI(R) is a registered trademark of Vizrt NDI AB` を確認できる
- README、docs、Release notes で NDI 同梱版が NDI License Agreement の対象であることを書く
- NDI Tools は同梱せず、必要な場合は `https://ndi.video/tools/` へ案内する
- NDI DLL はアプリフォルダに置き、Windows system path へインストールしない

ZIP に含める NDI material:

- `app/Processing.NDI.Lib.x64.dll`
- `licenses/NDI/Processing.NDI.Lib.Licenses.txt`
- `licenses/NDI/NDI License Agreement.pdf`
- `licenses/NDI-Runtime-Notice.txt`

`package-verification.json` には NDI runtime 同梱有無、NDI DLL と NDI ライセンス文書の SHA-256 を記録します。

再配布条件を確認できない場合、NDI 同梱 ZIP は作成・公開しません。

## Release 前チェック

```powershell
cmake --build build-release
ctest --test-dir build-release --output-on-failure
.\third_party_build\lgpl-runtimes\windows-x64\install\bin\ffmpeg.exe -L
.\third_party_build\lgpl-runtimes\windows-x64\install\bin\ffmpeg.exe -version
.\.deps\yt-dlp\yt-dlp.exe --version
```

ビルド前に次を確認します。

- `CMakeLists.txt` の `VERSION` が今回の `<version>` になっている
- `SOURCE_OFFER.md` と `THIRD_PARTY_NOTICES.md` のソース入手先が公開リポジトリを指している

ZIP 作成後に次を確認します。

- `package-verification.json` が含まれる
- `runtime-manifest.json` が含まれる
- `LICENSE`、`THIRD_PARTY_NOTICES.md`、`SOURCE_OFFER.md`、`licenses/` が含まれる
- `app/yt-dlp/yt-dlp.exe` が含まれ、`--version` が最新である
- 標準 ZIP に NDI runtime DLL が入っていない
- NDI 同梱 ZIP は NDI DLL、NDI ライセンス文書、`NDI-Runtime-Notice.txt` を含んでいる
- NDI 同梱 ZIP の `package-verification.json` で `ndi_runtime.included` が `true` である
- LGPL runtime source ZIP を Release asset として同時に置く
- 公開テキストにローカル絶対パスやユーザー名が残っていない
- 展開した ZIP から起動し、YouTube URL を読み込んで再生できる

## Release note に書くこと

- 前回 Release からの主な変更点
- 同梱 yt-dlp のバージョン
- 標準 ZIP は NDI runtime を含まないこと
- NDI 同梱 ZIP は NDI License Agreement、`Processing.NDI.Lib.Licenses.txt`、`NDI-Runtime-Notice.txt` を含み、NDI DLL をアプリフォルダに配置していること
- FFmpeg / libmpv は LGPL 構成の自前ビルドであること
- 対応 source archive、build logs、manifest を source ZIP として同時配布していること
- `package-verification.json` で同梱バイナリと SHA-256 を確認できること
- 試験的な Release の場合は、GitHub の Pre-release として公開し、その旨を書くこと
