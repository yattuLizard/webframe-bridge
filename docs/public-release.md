# Public Release Policy

この文書は WebFrameBridge を公開 Release として配布する前に満たすライセンス上の条件と、配布の手順をまとめたものです。法的助言ではありません。公開前の実務チェックとして、各プロジェクトの公式ライセンス文書と生成された manifest / verification を必ず確認してください。

- 公開リポジトリ: <https://github.com/yattuLizard/webframe-bridge>
- 次回 Release: `v1.2.1`（YouTube の再生で HTTP 403 が出たときに yt-dlp の別のクライアントで読み込み直す）

以下では Release ごとのバージョンを `<version>`（例: `1.2.1`）と書きます。

## Release の流れ

1. `CMakeLists.txt` の `project(... VERSION <version>)` を更新する
2. 同梱する `yt-dlp.exe` を最新版にし、同じバージョンのソースとライセンス一覧を取得する。あわせて `scripts/fetch-node-windows.ps1` で最新の Node.js LTS を取得する（[yt-dlp](#yt-dlp) 参照）
3. `build-release` をビルドし、テストを通す（[Release 前チェック](#release-前チェック) 参照）
4. 標準 ZIP、LGPL runtime source ZIP、third-party source ZIP、必要なら NDI 同梱 ZIP を作る（[Package commands](#package-commands) 参照）
   - macOS 版の ZIP は Mac で作る（[macOS](#macos) 参照）。Windows 版と macOS 版は同じコミットから作る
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
   - 同梱 `yt-dlp.exe` と同じバージョンの yt-dlp ソース tarball と `THIRD_PARTY_LICENSES.txt` を含める
   - LGPL / GPL の条項を含む MSYS2 依存パッケージのソースパッケージ（`msys2-sources/`）を含める
4. `WebFrameBridge-v<version>-third-party-source.zip`
   - `scripts/collect-third-party-sources-windows.ps1` で作る
   - 同梱している Qt モジュール（qtbase、qtmultimedia、qtsvg、qttranslations）のソースを含める。Qt の LGPL は、改変していなくても対応する完全なソースの提供を求めている
   - Qt の MinGW ツールチェーン由来の GCC runtime（GCC 13.1.0、MinGW-builds のスクリプトとパッチ、mingw-w64）と、MSYS2 由来の GCC runtime のソースを含める
   - `yt-dlp.exe` に入っているコピーレフトの Python パッケージ（mutagen、certifi）のソースを含める
   - 同梱している Node.js のソース（`node-v<version>.tar.xz`）を含める
   - すべてのダウンロードは署名か公開されているチェックサムで検証し、ZIP 内の `SOURCES.md` に対応関係と SHA-256 を書く

NDI の再配布条件を確認できない場合、Release には標準 ZIP と 2 つの source ZIP だけを含めます。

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

`windeployqt` は `--no-system-d3d-compiler --no-opengl-sw` で実行し、`D3Dcompiler_47.dll`（Windows 10 以降に標準で入っている）と Mesa のソフトウェア OpenGL（`opengl32sw.dll`）は同梱しません。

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

Package script は MSYS2 の pacman データベースから、同梱した各 DLL のパッケージ名・バージョン・ライセンスを調べ、次を行います。

- `licenses/MSYS2-MinGW64/BUNDLED-PACKAGES.txt` にパッケージ名、バージョン、ライセンス、ソースパッケージの URL を書く
- `package-verification.json` の `msys2_packages` と、各依存 DLL の `msys2_package` / `msys2_version` に記録する
- ライセンスに LGPL / GPL を含むパッケージ（GCC runtime を除く）のソースパッケージを `third_party_build\msys2-sources` にキャッシュし、source ZIP の `msys2-sources/` に入れる。キャッシュにない場合は `https://repo.msys2.org/mingw/sources/` から取得する

GCC runtime（`libstdc++-6.dll`、`libgcc_s_seh-1.dll`）の MSYS2 ソースパッケージは約 100MB と大きいため、runtime source ZIP ではなく third-party source ZIP の `gcc-msys2/` に入れます。

LGPL runtime を作り直していない場合、source ZIP の中身は前回 Release と同じでかまいません。ただし asset は今回の `<version>` の名前で作り直します。

## yt-dlp

YouTube 側の仕様変更により、古い yt-dlp では YouTube を再生できなくなることがあります。Release ごとに最新の yt-dlp を同梱します。

公式の Windows 版 `yt-dlp.exe` は PyInstaller でまとめられており、GPLv3 以降のコードを含むため、実行ファイル全体は **GPL-3.0-or-later** で配布されます（yt-dlp のソースコード自体は Unlicense）。そのため、同じバージョンのソース tarball と `THIRD_PARTY_LICENSES.txt` を一緒に配布します。WebFrameBridge は yt-dlp を別プロセスとして起動するだけなので、本体の Apache-2.0 には影響しません。

```powershell
.\scripts\fetch-yt-dlp-windows.ps1
```

`fetch-yt-dlp-windows.ps1` は最新の `yt-dlp.exe` を `.deps\yt-dlp\` に、同じバージョンの `yt-dlp.tar.gz` と `THIRD_PARTY_LICENSES.txt` を `.deps\yt-dlp\source\<yt-dlp version>\` に保存し、公式の `SHA2-256SUMS` と照合します。`.deps\yt-dlp\yt-dlp.exe -U` で更新した場合は、`fetch-yt-dlp-windows.ps1` に `-Version <yt-dlp version> -SourceOnly` を付けて実行し、ソースとライセンス一覧だけを取得します。同梱する `yt-dlp.exe` と同じバージョンのソースが見つからない場合、Package script は失敗します。

- Package script は `-YtDlpPath` を省略すると `.deps\yt-dlp\yt-dlp.exe` を使う。ただし環境変数 `FRAMEBRIDGE_YTDLP` が設定されている場合はそちらが優先されるので、Release 作業では未設定にしておく。`-YtDlpPath` を指定する場合は絶対パスで書く
- 事前に `.deps\yt-dlp\yt-dlp.exe --version` を実行し、yt-dlp の最新 Release と一致することを確認する
- `package-verification.json` の `yt_dlp` に、同梱した yt-dlp のバージョン、ライセンス、ソース tarball とライセンス一覧の SHA-256 が記録される。同梱した yt-dlp のバージョンは Release note にも書く
- 利用者は、アプリの `Tools` → `Check yt-dlp Updates...` から同梱 yt-dlp を更新できる

### Node.js（yt-dlp 用の JavaScript 実行環境）

現在の yt-dlp は、YouTube の JavaScript チャレンジを解くために JavaScript 実行環境を必要とします。実行環境がない PC では多くの形式が取得できず、再生が `HTTP 403` で失敗します。そのため公式の Node.js（LTS）を `app/node/node.exe` に同梱し、アプリは yt-dlp を起動するときに、Node.js のパスを `--js-runtimes node:<パス>` で渡します。

Deno ではなく Node.js を使うのは、Node.js の公式配布物に、Node.js が組み込んでいるすべての第三者部品（V8、ICU、OpenSSL、libuv など）のライセンスをまとめた `LICENSE` が付いており、公式のソースアーカイブにもそれらの部品がすべて含まれているためです。

- `scripts/fetch-node-windows.ps1` は最新の Node.js LTS を `.deps\node\` に取得し、公式の `SHASUMS256.txt` と照合し、OpenJS Foundation の署名を確認する。`LICENSE` と `SHASUMS256.txt` は `.deps\node\source\<version>\` に保存する
- Package script は `node.exe` を検証済みの公式配布物と照合し、署名を確認してから同梱する。`licenses/node/LICENSE` を入れ、`package-verification.json` の `node` に記録する
- third-party source ZIP の `node/` に、同じバージョンの Node.js ソース（`node-v<version>.tar.xz`）を入れる。公式の `SHASUMS256.txt` と照合する
- 動作確認は、開発用の Node.js や Deno が PATH にない状態（例: PATH を Windows 標準のフォルダだけにする）で行う

## Package commands

先にバージョンを変数へ入れておきます。

```powershell
$Version = "1.2.1"
```

標準版と LGPL runtime source:

```powershell
.\scripts\package-public-release-windows.ps1 `
  -BuildDir build-release `
  -PackageName "WebFrameBridge-v$Version-windows-x64" `
  -SourcePackageName "WebFrameBridge-v$Version-lgpl-runtime-source"
```

third-party source:

```powershell
.\scripts\collect-third-party-sources-windows.ps1 `
  -PackageName "WebFrameBridge-v$Version-third-party-source"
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

NDI SDK のライセンスは、配布時点で入手できる**最新の NDI SDK** を使うことを求めています。Release の前に NDI の [Release Notes](https://docs.ndi.video/all/getting-started/release-notes) で最新版を確認し、手元の NDI SDK と NDI runtime が最新でなければ更新してから `build-release` をビルドし直します。同梱する `Processing.NDI.Lib.x64.dll` のバージョンは、エクスプローラーのプロパティなどで確認します。

NDI SDK のライセンスは、NDI を使う製品を配布するときに、NDI 部分について改変・リバースエンジニアリングの禁止、保証と責任の否認、輸出規制の遵守、NDI の著作権表示などを含む条件で配布することも求めています。これらは `licenses/NDI-Runtime-Notice.txt` の「Terms that apply to the NDI components」に記載し、標準版と NDI 同梱版の両方に同梱しています。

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
- `.deps\yt-dlp\source\<yt-dlp version>\` に同梱する yt-dlp と同じバージョンのソースとライセンス一覧がある
- NDI 同梱版を出す場合、NDI SDK / runtime が最新である
- `SOURCE_OFFER.md` と `THIRD_PARTY_NOTICES.md` のソース入手先が公開リポジトリを指している

ZIP 作成後に次を確認します。

- `package-verification.json` が含まれる
- `runtime-manifest.json` が含まれる
- `LICENSE`、`THIRD_PARTY_NOTICES.md`、`SOURCE_OFFER.md`、`licenses/` が含まれる
- `app/yt-dlp/yt-dlp.exe` が含まれ、`--version` が最新である
- `licenses/yt-dlp/THIRD_PARTY_LICENSES.txt` と `licenses/MSYS2-MinGW64/BUNDLED-PACKAGES.txt` が含まれる
- source ZIP に `yt-dlp/yt-dlp-<yt-dlp version>.tar.gz` と `msys2-sources/` が含まれる
- 標準 ZIP に NDI runtime DLL が入っていない
- NDI 同梱 ZIP は NDI DLL、NDI ライセンス文書、`NDI-Runtime-Notice.txt` を含んでいる
- NDI 同梱 ZIP の `package-verification.json` で `ndi_runtime.included` が `true` である
- LGPL runtime source ZIP と third-party source ZIP を Release asset として同時に置く
- 公開テキストにローカル絶対パスやユーザー名が残っていない
- `package-verification.json` の `files` に、最終的に ZIP に入るすべてのファイルの SHA-256 が記録されている
- 展開した ZIP から、開発用ツールが PATH にない状態で起動し、YouTube URL を読み込んで再生できる

ローカル絶対パスとユーザー名は Package script も検査します。検査するのは、ユーザープロファイルのパスと、Git で管理しない `.release-forbidden-strings.txt`（1 行に 1 つ）または環境変数 `FRAMEBRIDGE_RELEASE_FORBIDDEN_STRINGS`（`;` 区切り）に書いた文字列が、staging と source ZIP のどのファイルにも含まれていないことです。テキストファイルではリポジトリの場所も検査します。禁止文字列そのものは、リポジトリにコミットしません。

## macOS

macOS 版は Windows 版と同じ方針（NDI runtime を含めない標準版と NDI 同梱版を分ける、LGPL 構成の FFmpeg / libmpv だけを同梱する、対応するソースを同時に配布する）で配布します。手順は [build.md の macOS](build.md#macos) を参照してください。

### macOS の Release assets

1. `WebFrameBridge-v<version>-macos-<arch>.zip`
   - NDI runtime を含めない標準版
   - `WebFrameBridge.app` に Qt、LGPL 構成の FFmpeg / libmpv と `ffmpeg`、yt-dlp（`yt-dlp_macos`）、Node.js、Syphon.framework、libmpv が使う Homebrew のライブラリを入れる
2. `WebFrameBridge-v<version>-macos-<arch>-ndi.zip`
   - 標準版に `Contents/Frameworks/libndi.dylib` と NDI ライセンス文書を追加した版。作成条件は Windows の NDI 同梱版と同じ
3. `WebFrameBridge-v<version>-macos-lgpl-runtime-source.zip`
   - FFmpeg / mpv の対応 source archive、diff、`runtime-manifest.json`
   - 同梱 yt-dlp と同じバージョンのソース tarball と `THIRD_PARTY_LICENSES.txt`
   - Syphon-Framework の固定コミットのソースアーカイブ
4. `WebFrameBridge-v<version>-macos-third-party-source.zip`
   - `scripts/collect-third-party-sources-macos.py` で作る
   - 同梱した Homebrew パッケージのうち、ライセンスに GPL / LGPL / MPL などを含むもの（Qt の各モジュール、GLib、fribidi、libplacebo、gettext など）のソース。`brew fetch --build-from-source` で取得し、Homebrew のチェックサムで照合する
   - `yt-dlp_macos` に入っている mutagen と certifi のソース（PyPI の SHA-256 で照合）
   - 同梱している Node.js のソース（公式の `SHASUMS256.txt` で照合）

`<arch>` はビルドした Mac の CPU（Apple Silicon なら `arm64`）です。Universal Binary は作りません。

### macOS の LGPL runtime gate

Homebrew の `ffmpeg` は `--enable-gpl` でビルドされ、x264 / x265 にリンクしているため同梱できません。Homebrew の `mpv` もその FFmpeg にリンクしています。そのため `scripts/build-lgpl-runtimes-macos.sh` で FFmpeg と libmpv を自前ビルドします。

- FFmpeg は `--disable-gpl --disable-nonfree --disable-autodetect` でビルドし、macOS 標準のフレームワークだけを有効にする。外部ライブラリには依存しない
- libmpv は `-Dgpl=false` でビルドする。libass、libplacebo、LuaJIT、Little CMS などは Homebrew のものを使う
- `ffmpeg -L` が LGPL 表示であること、GPL / nonfree の configure flag がないこと、libmpv が自前の FFmpeg を参照していることを確認する

Package script は次を検査します。

- `runtime-manifest.json` に `license_mode: LGPL` と `-Dgpl=false` があり、artifact の SHA-256 が一致する
- `macdeployqt` が入れた Qt Multimedia の FFmpeg backend を削除し、Darwin backend が残っている
- アプリに入るすべての Mach-O ファイルが、システムのライブラリかアプリ内のライブラリだけを参照している
- Homebrew 由来の各ライブラリと Qt プラグインの formula、バージョン、ライセンスを `licenses/Homebrew/BUNDLED-PACKAGES.txt` と `package-verification.json` に記録し、各 formula のライセンスファイルを `licenses/Homebrew/<formula>/` にコピーする。Homebrew のライセンス表記（SPDX 式）を解析し、GPL の条項なしでは満たせない formula や、ライセンスが不明な formula があれば失敗する
- Homebrew の表記が formula 全体のライセンスをまとめたもので、同梱するライブラリ自体は GPL ではないもの（fribidi、gettext の libintl、xz の liblzma、Qt Multimedia）は、package script の `REVIEWED_HOMEBREW_LICENSES` に確認した根拠を書いて許可する。Homebrew の表記が変わると再び失敗するので、そのときは改めて確認する
- `x264`、`x265`、`xvid`、Homebrew の `ffmpeg` がアプリに入っていない
- アプリ内の FFmpeg ライブラリが、すべて LGPL runtime ビルドで作ったものである
- ホームディレクトリ、リポジトリの場所、`.release-forbidden-strings.txt` と `FRAMEBRIDGE_RELEASE_FORBIDDEN_STRINGS` に書いた文字列が、アプリと source ZIP に残っていない

Qt は Homebrew のバイナリを LGPLv3 で使います。Qt のライブラリは `Contents/Frameworks/` に別ファイルとして置くので、利用者は互換の Qt に差し替えられます。

### macOS の署名と Gatekeeper

公開 ZIP は ad hoc 署名で、Apple Developer ID による署名と公証（notarization）は行いません。初回起動時は、`START_HERE.txt` に書いた手順（Control キーを押しながらクリックして「開く」）が必要です。yt-dlp、Node.js、NDI runtime は配布元の署名を残したまま同梱します。

### macOS の NDI runtime

Windows と同じく、標準版には `libndi.dylib` を含めません。NDI 出力を使う利用者は NDI Tools または NDI runtime（<http://ndi.link/NDIRedistV6Apple>）をインストールします。

NDI 同梱版を作る場合は、最新の NDI SDK for Apple の `lib/macOS/libndi.dylib` を同梱し、次を含めます。

- `WebFrameBridge.app/Contents/Frameworks/libndi.dylib`
- `licenses/NDI/NDI SDK License Agreement.pdf`
- `licenses/NDI/libndi_licenses.txt`
- `licenses/NDI-Runtime-Notice.txt`

`libndi.dylib` のバージョンはファイル内の `NDI SDK APPLE ... <version>` の文字列から読み取り、`package-verification.json` の `ndi_runtime` に記録します。

NDI の送信にはローカルネットワークの許可が必要です。`Info.plist` に `NSLocalNetworkUsageDescription` と `NSBonjourServices`（`_ndi._tcp`）を入れています。

### Syphon

Syphon.framework は BSD 3-Clause です。タグ付きの最新版（2019 年の `5`）は Core Profile の OpenGL に対応していないため、`scripts/fetch-syphon-macos.sh` で固定したコミットからビルドします。ライセンス文書を `licenses/Syphon/License.txt` に入れ、そのコミットのソースを LGPL runtime source ZIP に入れます。

### macOS の Release 前チェック

```bash
cmake --build build-mac
ctest --test-dir build-mac --output-on-failure
third_party_build/lgpl-runtimes/macos-arm64/install/bin/ffmpeg -L
.deps/yt-dlp-macos/yt-dlp --version
.deps/node-macos/node --version
```

ZIP 作成後に、Windows 版と同じ項目に加えて次を確認します。

- `codesign --verify --deep --strict WebFrameBridge.app` が成功する
- 標準 ZIP に `libndi.dylib` が入っていない
- `licenses/Homebrew/BUNDLED-PACKAGES.txt`、`licenses/Syphon/License.txt`、`licenses/node/LICENSE`、`licenses/yt-dlp/THIRD_PARTY_LICENSES.txt` が含まれる
- 展開した ZIP のアプリを、Homebrew を `PATH` から外した状態で起動し、MP4 と YouTube URL を再生できる。NDI と Syphon を受信側で確認できる

## Release note に書くこと

- 前回 Release からの主な変更点
- 同梱 yt-dlp のバージョンと、同梱 `yt-dlp.exe` が GPL-3.0-or-later であること
- 標準 ZIP は NDI runtime を含まないこと
- NDI 同梱 ZIP は NDI License Agreement、`Processing.NDI.Lib.Licenses.txt`、`NDI-Runtime-Notice.txt` を含み、NDI DLL をアプリフォルダに配置していること
- FFmpeg / libmpv は LGPL 構成の自前ビルドであること
- 対応 source archive、build logs、manifest を source ZIP として同時配布していること
- `package-verification.json` で同梱バイナリと SHA-256 を確認できること
- 試験的な Release の場合は、GitHub の Pre-release として公開し、その旨を書くこと
