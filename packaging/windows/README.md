# Luma Chat for Windows

Use the MSI for normal installs. It installs Luma Chat for the current Windows account under `%LOCALAPPDATA%\Programs\Luma Chat`. The Start menu shortcut is included. Select **Desktop shortcut** in the feature list if you also want a desktop icon. Close Luma Chat before upgrading. Removing the app leaves the separate chat profile intact.

Open **Settings → About → Check for updates** to check [Luma Chat releases](https://github.com/archie294/luma-chat/releases). The MSI and Inno installers record their installation directories under `HKCU\Software\LumaChat\Installer`, in `MsiDirectory` and `InnoDirectory` respectively. Each installer removes its own value on uninstall. Keep the same installer format when upgrading.

## Requirements

- Windows 10 x64 version 1809 or later, or Windows 11. See [Qt's supported platforms](https://doc.qt.io/qt-6.10/supported-platforms.html).
- [Microsoft Visual C++ v14 x64 Redistributable](https://aka.ms/vc14/vc_redist.x64.exe) version 14.44 or later. The installer checks for this runtime. Run Microsoft's installer separately if prompted.
- Building the installers requires PowerShell 5.1 or later and a staged Windows release. The installer does not compile C++.

## Build and verify an MSI

Start from the repository root with a [staged app](BUILDING.md) containing the executable, Qt and other runtime DLLs, support tools and all notices. The scripts share [a payload validator](Get-LumaPayload.ps1). It checks that the app version matches the package version and rejects duplicate entries and links. Only the relative paths in [payload.txt](payload.txt) are packaged. Check this list whenever dependencies change.

Download the portable `wix314-binaries.zip` from the [WiX 3.14.1 release](https://github.com/wixtoolset/wix3/releases/tag/wix3141rtm). Extract the tools to a separate build directory. Set the two paths in this example to the release and tools folders.

```powershell
$app = '.\app'
$wix = '.\tools\wix'
.\packaging\windows\Build-Installer.ps1 -AppDir $app -WixBin $wix
.\packaging\windows\Test-Installer.ps1 -AppDir $app -WixBin $wix -Package '.\dist\Luma-Chat-1.1.0-x64.msi'
```

The verification script extracts the MSI to a fresh directory and compares every installed file and destination with the staged release. It checks architecture, scope, upgrade identity, shortcuts and the SHA-256 sidecar. It does not install the application. Before publishing a new release, also test install, upgrade and uninstall on a clean Windows machine.

## Alternative EXE with Inno Setup

Use [Inno Setup](https://jrsoftware.org/isdl.php) 6.3 or newer. From the repository or optional Inno kit root, run the following in PowerShell. Adjust the compiler path if necessary.

```powershell
.\packaging\windows\Build-Installer.ps1 -AppDir '.\app' -Format Inno -InnoCompiler 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe'
```

The script generates the file list and runs ISCC to build `dist\Luma-Chat-1.1.0-Setup.exe`. The MSI and Inno installers have separate uninstall records. Choose one format per PC and uninstall it before changing formats.

## Portable update ZIP

For a local app folder, build the ZIP from the same staging directory.

```powershell
.\packaging\windows\Build-Portable.ps1 -AppDir '.\app'
```

The script creates `dist\Luma-Chat-1.1.0-x64.zip` with `Luma Chat.exe` at the archive root. It checks the archive entry count and compares the SHA-256 of each entry to the original staged file. The ZIP includes no installer or profile data.

## Preparing a release

Pass the same three-part `-Version` to all build and verification scripts. Keep the MSI UpgradeCode and Inno AppId unchanged across versions. Each package has its own `.sha256` sidecar. The recipes produce unsigned files. When signing a release, regenerate the checksums after signing.

For a GitHub release tagged `v1.1.0`, include the versioned MSI, Inno Setup EXE, portable ZIP and matching checksums as release assets. GitHub's automatic source archives contain source code and cannot update an installed app.
