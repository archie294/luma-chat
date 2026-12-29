# Luma Chat for Windows

Use the MSI for normal installs. It installs Luma Chat for the current Windows account under `%LOCALAPPDATA%\Programs\Luma Chat`. The Start menu shortcut is included. Select **Desktop shortcut** in the feature list if you also want a desktop icon. Close Luma Chat before upgrading. Removing the app leaves the separate chat profile intact.

## Requirements

- Windows 10 x64 version 1809 or later, or Windows 11. See [Qt's supported platforms](https://doc.qt.io/qt-6.10/supported-platforms.html).
- [Microsoft Visual C++ v14 x64 Redistributable](https://aka.ms/vc14/vc_redist.x64.exe) version 14.44 or later. The installer checks for this runtime. Run Microsoft's installer separately if prompted.
- Building the installers requires PowerShell 5.1 or later and a staged Windows release. The installer does not compile C++.

## Build and verify an MSI

From the repository root, use a clean app folder containing the executable, Qt and other runtime DLLs, support tools and all notices. Copy `About Luma.txt` from this directory into the app folder. The paths in [payload.txt](payload.txt) are relative to that folder. Only those files are packaged. Check this list whenever dependencies change.

Download the portable `wix314-binaries.zip` from the [WiX 3.14.1 release](https://github.com/wixtoolset/wix3/releases/tag/wix3141rtm). Extract the tools to a separate build directory. Set the two paths in this example to the release and tools folders.

```powershell
$app = '.\app'
$wix = '.\tools\wix'
.\packaging\windows\Build-Installer.ps1 -AppDir $app -WixBin $wix
.\packaging\windows\Test-Installer.ps1 -AppDir $app -WixBin $wix -Package '.\dist\Luma-Chat-1.0.0-x64.msi'
```

The verification script extracts the MSI to a fresh directory and compares every installed file and destination with the staged release. It checks architecture, scope, upgrade identity, shortcuts and the SHA-256 sidecar. It does not install the application. Before publishing a new release, also test install, upgrade and uninstall on a clean Windows machine.

## Alternative EXE with Inno Setup

Use [Inno Setup](https://jrsoftware.org/isdl.php) 6.3 or newer. From the repository or optional Inno kit root, run the following in PowerShell. Adjust the compiler path if necessary.

```powershell
.\packaging\windows\Build-Installer.ps1 -AppDir '.\app' -Format Inno -InnoCompiler 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe'
```

The script generates the file list and runs ISCC to build `dist\Luma-Chat-1.0.0-x64-Setup.exe`. The MSI and Inno installers have separate uninstall records. Choose one format per PC and uninstall it before changing formats.

For either format, use `-Version` with three numeric fields when preparing a newer release. Keep the upgrade identifiers unchanged. Both recipes produce unsigned files and a separate SHA-256 checksum. If you sign a release, regenerate its checksum after signing.
