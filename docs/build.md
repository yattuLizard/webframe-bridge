# ビルドと依存関係

このページは、WebFrameBridgeをローカルで構成・ビルドするためのメモです。アプリ操作は [usage.md](usage.md) を参照してください。

## 必須依存

- CMake 3.24以上
- C++17対応コンパイラ
- Qt 6.5以上
  - Core
  - Gui
  - Widgets
  - Multimedia
  - OpenGL
  - OpenGLWidgets
  - Test
- libmpv runtime

## 任意依存

- NDI SDK / NDI runtime
- Spout2 SDK / Spout2 runtime
- `yt-dlp` または `youtube-dl`
- ffmpeg

現在の主再生経路は `MpvRenderWidget` によるlibmpv render API + OpenGLです。古い `MpvPlayer` とffmpegキャプチャ実装は比較・将来撤去用に残っています。

## CMakeオプション

| オプション | 既定値 | 内容 |
| --- | --- | --- |
| `FRAMEBRIDGE_WITH_NDI` | `OFF` | NDI SDKを使った実NDI出力を有効化 |
| `FRAMEBRIDGE_WITH_SPOUT2` | `OFF` | WindowsでSpout2 SDKを使った実Spout2出力を有効化 |
| `FRAMEBRIDGE_BUILD_TESTS` | `ON` | Qt Testベースのテストをビルド |

SDKオプションがOFFでも、`StubNdiOutput` / `StubSpoutOutput` によりビルドできます。

## SDKなしビルド

```powershell
cmake -S . -B build -DFRAMEBRIDGE_WITH_NDI=OFF -DFRAMEBRIDGE_WITH_SPOUT2=OFF
cmake --build build
ctest --test-dir build --output-on-failure
```

Qtが自動検出されない場合は `CMAKE_PREFIX_PATH` を指定します。

```powershell
cmake -S . -B build -DFRAMEBRIDGE_WITH_NDI=OFF -DFRAMEBRIDGE_WITH_SPOUT2=OFF -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\mingw_64
```

WindowsでQtのMinGWパッケージを使う場合は、Visual Studio generatorではなくMinGW generatorを指定します。

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DFRAMEBRIDGE_WITH_NDI=OFF -DFRAMEBRIDGE_WITH_SPOUT2=OFF -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\mingw_64
```

## NDI SDK有効ビルド

```powershell
cmake -S . -B build-ndi -DFRAMEBRIDGE_WITH_NDI=ON -DNDI_ROOT="C:\Program Files\NDI\NDI 6 SDK"
cmake --build build-ndi
```

`FindNDI.cmake` は次のヒントから `Processing.NDI.Lib.h` とNDIライブラリを探します。

- `NDI_ROOT`
- `NDI_SDK_DIR`
- `NDI_SDK`

実行時のNDI runtime探索ヒント:

- `FRAMEBRIDGE_NDI_RUNTIME`
- `FRAMEBRIDGE_NDI_ROOT`
- `NDI_ROOT`
- `NDI_SDK_DIR`
- `NDI_SDK`
- アプリ実行ファイルと同じディレクトリ
- システムの動的ライブラリ探索パス

## Spout2 SDK有効ビルド

Spout2はWindows専用です。

```powershell
cmake -S . -B build-spout -DFRAMEBRIDGE_WITH_SPOUT2=ON -DSPOUT2_ROOT=C:\SDK\Spout2
cmake --build build-spout
```

`FindSpout2.cmake` は次のヒントからSpout2 include/libを探します。

- `SPOUT2_ROOT`
- `SPOUT2_SDK_DIR`
- `SPOUT2_SDK`

実行時のSpout2 runtime探索ヒント:

- `FRAMEBRIDGE_SPOUT2_LIBRARY`
- `FRAMEBRIDGE_SPOUT2_ROOT`
- `SPOUT2_ROOT`
- `SPOUT2_SDK_DIR`
- `SPOUT2_SDK`
- アプリ実行ファイルと同じディレクトリ
- システムの動的ライブラリ探索パス

## NDI + Spout2 SDK有効ビルド

```powershell
cmake -S . -B build-sdk -DFRAMEBRIDGE_WITH_NDI=ON -DFRAMEBRIDGE_WITH_SPOUT2=ON -DNDI_ROOT="C:\Program Files\NDI\NDI 6 SDK" -DSPOUT2_ROOT=C:\SDK\Spout2
cmake --build build-sdk
ctest --test-dir build-sdk --output-on-failure
```

Linux/macOSで `FRAMEBRIDGE_WITH_SPOUT2=ON` を指定した場合、CMakeは警告を出してSpout2を無効化し、`UnsupportedSpoutOutput` でビルドします。

## libmpv

通常再生はlibmpv runtimeを動的ロードします。探索ヒント:

- `FRAMEBRIDGE_MPV_LIBRARY`
- `FRAMEBRIDGE_MPV_ROOT`
- アプリ実行ファイルと同じディレクトリ
- システムの動的ライブラリ探索パス

## ffmpeg

ffmpegはホバーサムネイル生成と旧キャプチャ実装に残っています。通常のPreview/NDI/Spout2映像送出の主経路では使いません。探索ヒント:

- `FRAMEBRIDGE_FFMPEG`
- `FRAMEBRIDGE_FFMPEG_ROOT`
- アプリ実行ファイルと同じディレクトリ
- `PATH`

## yt-dlp / youtube-dl

YouTube URLは `yt-dlp` または `youtube-dl` で実URLへ解決します。探索ヒント:

- `FRAMEBRIDGE_YTDLP`
- `FRAMEBRIDGE_YTDLP_ROOT`
- アプリ実行ファイルと同じディレクトリ
- `PATH`

Cookieは既定で使いません。Cookieなしで渡せるextractor設定が必要な場合は、`FRAMEBRIDGE_YTDLP_EXTRACTOR_ARGS` を使います。

## Windowsデプロイ

Qt DLLが見つからない実行環境では、次を実行します。

```powershell
windeployqt --compiler-runtime --force build\WebFrameBridge.exe
```

この環境では `dxcompiler.dll` / `dxil.dll` が見つからない警告が出ることがありますが、WebFrameBridge本体のQt runtime配置は完了します。

## 公開配布用パッケージ

`windeployqt` や手動コピーで作った実行フォルダには、Qt DLL/plugin、Qt MultimediaのFFmpeg backend、libmpv、ffmpeg、NDI runtime、Spout2、MinGW runtimeなどが含まれる場合があります。ローカルのビルドディレクトリは開発・実機確認用であり、そのままpublic release assetにはしません。

公開用パッケージは [public release package policy](public-release.md) に従って作成し、[Third-party notices](../THIRD_PARTY_NOTICES.md)、[Source offer](../SOURCE_OFFER.md)、`licenses/` を同梱します。標準公開パッケージでは、FFmpeg command-line executableとNDI runtime DLLは含めません。

## このリポジトリでよく使う確認コマンド

```powershell
cmake --build build
ctest --test-dir build --output-on-failure
cmake --build build-sdk
ctest --test-dir build-sdk --output-on-failure
windeployqt --compiler-runtime --force build\WebFrameBridge.exe
```
