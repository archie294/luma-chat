# Build Luma Chat on Windows

The 1.1.1 build uses an x64 Visual Studio 2022 developer shell with MSVC 14.44, the Windows 11 SDK 10.0.26100, CMake 3.24 or newer, Ninja and Git. The application is written in C++23 with Qt 6.10.2 for MSVC x64. Run these commands in PowerShell at the root of the clone.

## Prepare dependencies

Include the matching Qt Core private headers and Qt6CorePrivate CMake package with your Qt installation. The ZIP updater uses Qt's private QZipReader API. Check compatibility before changing Qt versions.

Run `git submodule update --init --recursive` to fetch the pinned sources. For a full Windows package, copy `7z.exe` and `7z.dll` from [the upstream support folder](https://github.com/EEVA-inc/Moltorino/tree/5af39aa5d1b5ab92ba168a56fadd822ce9550537/tools/support/7zip) to `tools/support/7zip` under their original names. Keep the supplied license files.

The example uses a local dependency cache outside the clone. Adjust the paths to match your installations. The cache is not distributed with the source.

- Use Qt with Widgets, Network, SQL, SVG, image plugins and the deployment tools under `qt`. Supply Boost under `boost`, OpenSSL under `openssl/Library`, the libavif CMake package under `avif-local` and the WebP package under `libs`.
- Supply the keychain source in `keychain` and WebView2 SDK in `webview2`, or remove their two FetchContent overrides to allow CMake to fetch them.
- Point the VPX, WebM and YUV options at the corresponding x64 libraries and headers. Supply `media/ffmpeg.exe`, `media/ffprobe.exe` and their `media/licenses` directory for the video converter.
- Review [Stage-Release.cmake](Stage-Release.cmake) for the expected runtime and license locations, including libaom, libavif, libwinpthread, WebP, WebM, YUV and VPX. When using a different dependency layout, update the staging paths too.

## Compile

```powershell
$d = 'C:/luma-deps'
$env:QT_DIR = "$d/qt"
$env:Path = "$d/qt/bin;$d/openssl/Library/bin;$env:Path"
$env:GIT_COMMIT = (git rev-parse HEAD).Trim()
$env:GIT_HASH = $env:GIT_COMMIT.Substring(0, 10)
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_TRY_COMPILE_CONFIGURATION=Release -DSKIP_JSON_GENERATION=ON `
  -DCMAKE_DISABLE_FIND_PACKAGE_Python3=ON -DCHATTERINO_UPDATER=OFF `
  -DMOLTORINO_WINDOWS_APP_ID=LumaChat.Desktop -DMOLTORINO_VELOPACK=OFF `
  "-DCMAKE_PREFIX_PATH=$d/qt;$d/libs" "-DBoost_DIR=$d/boost" `
  "-Dlibavif_DIR=$d/avif-local/lib/cmake/libavif" "-DOPENSSL_ROOT_DIR=$d/openssl/Library" `
  "-DFETCHCONTENT_SOURCE_DIR_KEYCHAIN=$d/keychain" `
  "-DFETCHCONTENT_SOURCE_DIR_MOLTORINO_WEBVIEW2=$d/webview2" `
  "-DMOLTORINO_MEDIA_TOOLS_DIR=$d/media" `
  "-DVPX_INCLUDE_DIR=$d/vpx/include" "-DVPX_LIBRARY=$d/vpx/lib/vpx.lib" `
  "-DWEBM_INCLUDE_DIR=$d/webm/webm_parser/include" "-DWEBM_LIBRARY=$d/wm/webm.lib" `
  "-DYUV_INCLUDE_DIR=$d/yuv/include" "-DYUV_LIBRARY=$d/yu/yuv.lib" `
  "-DCMAKE_CXX_FLAGS=/DWIN32 /D_WINDOWS /GR /EHsc /bigobj /utf-8 /DBOOST_ALL_NO_LIB"
cmake --build build --target chatterino --parallel 5
```

The inherited target name is `chatterino`. The Windows executable is `build/bin/Luma Chat.exe`.

## Stage a release

Use an empty destination separate from your installed copy and profile. The staging script runs `windeployqt` and collects the runtime, support files and notices.

```powershell
$root = $PWD.Path.Replace('\', '/')
cmake "-DLUMA_DEPS=$d" "-DLUMA_BIN=$root/build/bin" "-DLUMA_RELEASE_DIR=$root/build/app" -P packaging/windows/Stage-Release.cmake
```

Use `build/app` as the app folder in the [installer and verification instructions](README.md). Keep generated packages and signing material outside the source tree.
