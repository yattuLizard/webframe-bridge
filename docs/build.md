# Build and Release Notes

この文書は WebFrameBridge をローカルでビルドし、Windows x64 向けと macOS 向けの公開ZIPを作成する手順をまとめたものです。macOS については [macOS](#macos) を参照してください。

## 必要なもの

- CMake 3.24 以降
- Qt 6 の MinGW 64-bit build
- MinGW toolchain
- Windowsで実出力を使う場合: NDI SDK / runtime、Spout2 SDK / runtime
- 公開ZIPを作る場合: MSYS2 MinGW64、LGPL構成で自前ビルドした FFmpeg / libmpv、`windeployqt.exe`、`.deps\` に取得した yt-dlp と Node.js

SDKなしでもスタブ出力としてビルドできます。

```powershell
cmake -S . -B build-mingw `
  -G "MinGW Makefiles" `
  -DCMAKE_PREFIX_PATH="C:\Qt\6.8.3\mingw_64" `
  -DCMAKE_CXX_COMPILER="C:\Qt\Tools\mingw1310_64\bin\g++.exe" `
  -DCMAKE_MAKE_PROGRAM="C:\Qt\Tools\mingw1310_64\bin\mingw32-make.exe" `
  -DFRAMEBRIDGE_WITH_NDI=OFF `
  -DFRAMEBRIDGE_WITH_SPOUT2=OFF

cmake --build build-mingw
ctest --test-dir build-mingw --output-on-failure
```

## NDI / Spout2 SDKありビルド

```powershell
cmake -S . -B build-release `
  -G "MinGW Makefiles" `
  -DCMAKE_PREFIX_PATH="C:\Qt\6.8.3\mingw_64" `
  -DCMAKE_CXX_COMPILER="C:\Qt\Tools\mingw1310_64\bin\g++.exe" `
  -DCMAKE_MAKE_PROGRAM="C:\Qt\Tools\mingw1310_64\bin\mingw32-make.exe" `
  -DFRAMEBRIDGE_WITH_NDI=ON `
  -DFRAMEBRIDGE_WITH_SPOUT2=ON `
  -DNDI_ROOT="C:\SDKs\NDI" `
  -DSPOUT2_ROOT="C:\SDKs\Spout2"

cmake --build build-release
ctest --test-dir build-release --output-on-failure
```

WebFrameBridge は実行時に NDI runtime の `Processing.NDI.Lib.x64.dll` を探します。標準公開ZIPにはNDI runtimeを含めません。NDI出力を使う利用者は、NDI/Vizrt が提供するruntimeまたはtoolsを別途導入してください。Spout2 runtime はWindows標準ZIPに `app/SpoutLibrary.dll` として同梱します。

## LGPL FFmpeg / libmpv runtime

公開ZIPに同梱する FFmpeg と libmpv は、GPL / nonfree 機能を外したLGPL構成で自前ビルドします。

```powershell
.\scripts\build-lgpl-runtimes-windows.ps1 -MSYS2_ROOT C:\msys64
```

このscriptは次を行います。

- FFmpeg `n7.1.5` を `--enable-shared --disable-static --disable-gpl --disable-nonfree --disable-ffplay --disable-ffprobe` でビルドする
- mpv `v0.41.0` を `-Dlibmpv=true -Dgpl=false -Ddefault_library=shared -Dlua=lua5.1` でビルドする
- `third_party_build/lgpl-runtimes/windows-x64/runtime-manifest.json` にtag、commit、configure/Meson options、SHA-256を保存する
- `--enable-gpl`、`--enable-nonfree`、GPL表示を検出した場合は失敗する

## Windows標準ZIP

標準ZIPはNDI runtimeを同梱しません。Qt runtime、LGPL FFmpeg / libmpv、Spout2 runtime、yt-dlp、Node.js、license / notice / source offerを含めます。展開後はZIP直下の `Start-WebFrameBridge.cmd` を起動してください。アプリ本体は `app\WebFrameBridge.exe` です。

先に、同梱する yt-dlp と Node.js を `.deps\` に取得します。`fetch-yt-dlp-windows.ps1` は最新の `yt-dlp.exe` と、同じバージョンのソースとライセンス一覧を取得します。Package script は、同梱する `yt-dlp.exe` と同じバージョンのソースがないと失敗します。詳しくは [公開配布ポリシー](public-release.md#yt-dlp) を参照してください。

```powershell
.\scripts\fetch-yt-dlp-windows.ps1
.\scripts\fetch-node-windows.ps1
```

```powershell
.\scripts\package-public-release-windows.ps1 `
  -BuildDir build-release `
  -PackageName WebFrameBridge-v1.2.0-windows-x64 `
  -SourcePackageName WebFrameBridge-v1.2.0-lgpl-runtime-source

.\scripts\collect-third-party-sources-windows.ps1 `
  -PackageName WebFrameBridge-v1.2.0-third-party-source
```

`-YtDlpPath` を省略すると、yt-dlpとして `.deps\yt-dlp\yt-dlp.exe` を同梱します。事前に `--version` で最新か確認してください。`-YtDlpPath` を指定する場合は絶対パスで書いてください。

主な成果物:

- `dist/WebFrameBridge-v1.2.0-windows-x64.zip`
- `dist/WebFrameBridge-v1.2.0-lgpl-runtime-source.zip`
- `dist/WebFrameBridge-v1.2.0-third-party-source.zip`

`package-verification.json` には FFmpeg の `-L` / `-version` 出力、runtime manifest、Qt runtime、コピーしたDLL依存、Spout2、yt-dlp、Node.js、NDI同梱有無、SHA-256が記録されます。

## NDI同梱ZIP

NDI SDK/runtimeの再配布条件を確認し、アプリ内表示、README/docs、Release notes、同梱ライセンス文書でEULAの要求をカバーできた場合だけ、NDI同梱ZIPを作成・公開してください。

```powershell
.\scripts\package-public-release-windows.ps1 `
  -BuildDir build-release `
  -PackageName WebFrameBridge-v1.2.0-windows-x64-ndi `
  -IncludeNdiRuntime `
  -NdiRuntimeDir "C:\Program Files\NDI\NDI 6 Runtime\v6" `
  -SkipSourceArchive
```

NDI同梱ZIPには次を追加します。

- `app/Processing.NDI.Lib.x64.dll`
- `licenses/NDI/Processing.NDI.Lib.Licenses.txt`
- `licenses/NDI/NDI License Agreement.pdf`
- `licenses/NDI-Runtime-Notice.txt`

NDI DLLは `app/` に置き、Windows system pathへインストールしません。NDI Toolsは同梱せず、必要な場合は `https://ndi.video/tools/` へ案内します。再配布条件を確認できない場合、このZIPは作成・公開しません。

## 検証ポイント

```powershell
.\third_party_build\lgpl-runtimes\windows-x64\install\bin\ffmpeg.exe -L
.\third_party_build\lgpl-runtimes\windows-x64\install\bin\ffmpeg.exe -version
```

公開ZIPを作る前に次を確認してください。

- `ffmpeg.exe -L` がLGPL表示である
- `ffmpeg.exe -version` に `--enable-gpl` / `--enable-nonfree` / `--enable-libx264` / `--enable-libx265` / `--enable-libxvid` がない
- `runtime-manifest.json` に `license_mode: LGPL` と `-Dgpl=false` がある
- コピーされたruntime dependency名に `x264`、`x265`、`libxvid`、`xvidcore` がない
- ZIPに `app/Qt6Core.dll` と `app/platforms/qwindows.dll` が含まれる
- ZIPに `START_HERE.txt`、`Start-WebFrameBridge.cmd`、`Run-WebFrameBridge-Debug.cmd` が含まれる
- ZIPに `LICENSE`、`THIRD_PARTY_NOTICES.md`、`SOURCE_OFFER.md`、`licenses/`、`runtime-manifest.json`、`package-verification.json` が含まれる

ローカル開発用の既存build出力や証跡不明のruntimeは公開ZIPに含めません。

## macOS

macOS では Spout2 の代わりに Syphon で出力します。NDI は Windows と同じく、実行時に NDI runtime（`libndi.dylib`）を読み込みます。

### 必要なもの

- Xcode または Command Line Tools
- Homebrew の `cmake`、`ninja`、`pkgconf`、`qt`、`mpv`
- NDI出力を使う場合: NDI SDK for Apple（<https://ndi.video/for-developers/ndi-sdk/>）
- Syphon出力を使う場合: `scripts/fetch-syphon-macos.sh` でビルドした `Syphon.framework`
- 公開ZIPを作る場合: 上記に加えて `meson`、`nasm`、`libass`、`libplacebo`、`little-cms2`、`luajit`

```bash
brew install cmake ninja pkgconf qt mpv meson nasm libass libplacebo little-cms2 luajit
```

Xcode のバージョンが macOS SDK より古いと、C++ 標準ライブラリのヘッダーでコンパイルが止まります。その場合は Command Line Tools のコンパイラを使ってください。

```bash
export DEVELOPER_DIR=/Library/Developer/CommandLineTools
```

### SDKなしビルド

```bash
cmake -S . -B build-mac -G Ninja \
  -DCMAKE_PREFIX_PATH="$(brew --prefix qt)" \
  -DFRAMEBRIDGE_WITH_NDI=OFF \
  -DFRAMEBRIDGE_WITH_SYPHON=OFF

cmake --build build-mac
ctest --test-dir build-mac --output-on-failure
open build-mac/WebFrameBridge.app
```

ローカル開発では Homebrew の `mpv`（libmpv）にリンクします。Homebrew の FFmpeg は GPL 構成なので、このビルドをそのまま配布しないでください。公開ZIPは [macOS公開ZIP](#macos公開zip) の手順で作ります。

### NDI / Syphon ありビルド

Syphon.framework は公式ソースの固定コミットからビルドします。成果物は `.deps/syphon/` に置かれ、ソースアーカイブと `License.txt` も保存されます。`xcodebuild` を使うので Xcode が必要です。このscriptを実行するときは `DEVELOPER_DIR` を Command Line Tools に向けないでください。

```bash
scripts/fetch-syphon-macos.sh
```

NDI SDK for Apple はインストーラーで `/Library/NDI SDK for Apple` に入れるか、任意の場所に展開して `NDI_ROOT` で指定します。CMake は `include/` と `lib/macOS/` を探します。

```bash
cmake -S . -B build-mac -G Ninja \
  -DCMAKE_PREFIX_PATH="$(brew --prefix qt)" \
  -DFRAMEBRIDGE_WITH_NDI=ON \
  -DFRAMEBRIDGE_WITH_SYPHON=ON \
  -DNDI_ROOT="/Library/NDI SDK for Apple"

cmake --build build-mac
ctest --test-dir build-mac --output-on-failure
```

ビルド時に必要なのは NDI SDK のヘッダーだけです。実行時は次の順で `libndi.dylib` を探します。

1. 環境変数 `FRAMEBRIDGE_NDI_RUNTIME` で指定したファイル
2. `WebFrameBridge.app/Contents/Frameworks/`（NDI同梱ZIP）
3. 環境変数 `NDI_RUNTIME_DIR_V6` のフォルダと、`NDI_ROOT` などで指定した NDI SDK の `lib/macOS/`
4. `/usr/local/lib/`（NDI Tools や NDI runtime のインストール先）
5. `/Library/NDI SDK for Apple/lib/macOS/`

NDI の送信には macOS のローカルネットワーク許可が必要です。`Info.plist` に `NSLocalNetworkUsageDescription` と `NSBonjourServices`（`_ndi._tcp`）を入れているので、初回の NDI 出力時に許可ダイアログが出ます。

### macOS用 LGPL FFmpeg / libmpv runtime

```bash
scripts/build-lgpl-runtimes-macos.sh
```

このscriptは Windows 版と同じ FFmpeg `n7.1.5` と mpv `v0.41.0` をビルドし、`third_party_build/lgpl-runtimes/macos-<arch>/` に置きます。

- FFmpeg は `--disable-gpl --disable-nonfree --disable-autodetect` で、macOS 標準のフレームワーク（VideoToolbox、AudioToolbox、AVFoundation など）だけを有効にする
- libmpv は `-Dgpl=false` でビルドし、libass、libplacebo、LuaJIT などは Homebrew のものを使う。X11、SDL2、PulseAudio など macOS アプリに不要な機能は無効にする。VideoToolbox のハードウェアデコードに必要なため Cocoa と Swift は有効にする（Swift runtime は macOS に含まれる）
- FFmpeg に埋め込まれる configure の文字列からローカルのパスを取り除く
- `ffmpeg -L` が LGPL 表示であること、GPL / nonfree の configure flag がないこと、libmpv が Homebrew の FFmpeg ではなく自前の FFmpeg を参照することを確認する
- `runtime-manifest.json` に tag、commit、configure / Meson options、SHA-256 を保存する

### macOS公開ZIP

同梱する yt-dlp と Node.js を `.deps/` に取得します。どちらも公式の SHA-256 で照合し、Node.js は Node.js プロジェクトの署名も確認します。

```bash
scripts/fetch-yt-dlp-macos.sh
scripts/fetch-node-macos.sh
```

```bash
scripts/package-public-release-macos.py \
  --build-dir build-mac \
  --package-name WebFrameBridge-v1.2.0-macos-arm64 \
  --source-package-name WebFrameBridge-v1.2.0-macos-lgpl-runtime-source

scripts/collect-third-party-sources-macos.py \
  --package-dir dist/WebFrameBridge-v1.2.0-macos-arm64 \
  --package-name WebFrameBridge-v1.2.0-macos-third-party-source
```

package script は次を行います。

- `build-mac` が NDI と Syphon を有効にしてビルドされていることを確認する（`--allow-missing-outputs` で省略可）
- `macdeployqt` で Qt を同梱し、Qt Multimedia の FFmpeg backend を削除する（Qt Multimedia は macOS 標準の Darwin backend を使う）
- LGPL 版の libmpv / FFmpeg、`ffmpeg`、yt-dlp、Node.js、Syphon.framework を `WebFrameBridge.app` に入れる
- Homebrew 由来のライブラリを `Contents/Frameworks/` にコピーし、formula、バージョン、ライセンス、ソースURLを記録する。GPL のみのライセンスや、x264 / x265 / xvid、Homebrew の FFmpeg が混ざっていれば失敗する
- ビルド環境のパス（ホームディレクトリ、リポジトリの場所、`.release-forbidden-strings.txt` に書いた文字列）が残っていれば失敗する
- macdeployqt が入れる Qt プラグインのうち、使わないもの（GPL-3.0 のみの Qt Virtual Keyboard、Qt WebEngine 由来の PDF プラグイン、GLib のネットワーク情報プラグイン）を削除する
- ad hoc 署名をする。Apple の公証（notarization）は行わない

アプリが動く最小の macOS は、同梱したライブラリのうち最も新しい要求バージョンになり、`Info.plist` の `LSMinimumSystemVersion` に書き込まれます。Homebrew のライブラリはインストールした macOS 向けにビルドされているので、古い macOS で動かしたい場合は、その macOS の Mac でパッケージを作ってください。

collect script は、同梱した Homebrew パッケージのうちコピーレフトのもの（Qt を含む）のソース、yt-dlp に含まれる mutagen / certifi のソース、Node.js のソースを集めます。Homebrew のソースは `brew fetch --build-from-source` で取得するため、パッケージ作成後に `brew upgrade` すると版が合わなくなり失敗します。その場合はパッケージを作り直してください。

主な成果物:

- `dist/WebFrameBridge-v1.2.0-macos-arm64.zip`
- `dist/WebFrameBridge-v1.2.0-macos-lgpl-runtime-source.zip`
- `dist/WebFrameBridge-v1.2.0-macos-third-party-source.zip`

ZIPの中身は `WebFrameBridge.app`、`START_HERE.txt`、`LICENSE`、`THIRD_PARTY_NOTICES.md`、`SOURCE_OFFER.md`、`licenses/`、`runtime-manifest.json`、`package-verification.json` です。公証していないため、初回は Finder で Control キーを押しながらクリックして「開く」を選ぶ必要があります。手順は `START_HERE.txt` に書いています。

### macOS NDI同梱ZIP

Windows と同じく、NDI SDK の再配布条件を確認できた場合だけ作成・公開します。

```bash
scripts/package-public-release-macos.py \
  --build-dir build-mac \
  --package-name WebFrameBridge-v1.2.0-macos-arm64-ndi \
  --include-ndi-runtime \
  --ndi-runtime "/Library/NDI SDK for Apple/lib/macOS/libndi.dylib" \
  --ndi-license-dir "/Library/NDI SDK for Apple" \
  --skip-source-archive
```

NDI同梱ZIPには次を追加します。

- `WebFrameBridge.app/Contents/Frameworks/libndi.dylib`
- `licenses/NDI/NDI SDK License Agreement.pdf`
- `licenses/NDI/libndi_licenses.txt`

`libndi.dylib` は NDI の署名を残したまま同梱し、`/usr/local/lib` などのシステムの場所にはインストールしません。
