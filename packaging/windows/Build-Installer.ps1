#requires -Version 5.1
[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string] $AppDir,
    [ValidateSet('MSI','Inno')] [string] $Format = 'MSI',
    [ValidatePattern('^\d+\.\d+\.\d+$')] [string] $Version = '1.0.0',
    [string] $OutputDir = (Join-Path $PWD 'dist'),
    [string] $WorkDir = (Join-Path $PWD 'build\installer'),
    [string] $WixBin = $(if ($env:WIX) { Join-Path $env:WIX 'bin' }),
    [string] $InnoCompiler = 'ISCC.exe'
)
$ErrorActionPreference = 'Stop'
$AppDir = (Get-Item -LiteralPath $AppDir).FullName.TrimEnd('\')
$OutputDir = (New-Item -ItemType Directory -Path $OutputDir -Force).FullName
$WorkDir = (New-Item -ItemType Directory -Path $WorkDir -Force).FullName
$AppIcon = (Get-Item -LiteralPath "$PSScriptRoot\..\..\resources\icon.ico").FullName
$stem = "Luma-Chat-$Version-x64"
$license = Get-Content -LiteralPath "$AppDir\LICENSE" -Raw -Encoding UTF8
$payload = @(Get-Content -LiteralPath "$PSScriptRoot\payload.txt" | Where-Object { $_ -and !($_.StartsWith('#')) })
$utf8 = [Text.UTF8Encoding]::new($false)
$files = @{}
$folders = @{}
$innoFiles = [Collections.Generic.List[string]]::new()
# Only the named release files are eligible. Never scan a profile or package the workspace.
foreach ($entry in $payload) {
    if ($entry -notmatch '^[ a-zA-Z0-9._\\-]+$' -or $entry -match '(^|\\)\.{1,2}(\\|$)' -or [IO.Path]::IsPathRooted($entry)) {
        throw "Invalid file in payload.txt: $entry"
    }
    $item = Get-Item -LiteralPath (Join-Path $AppDir $entry)
    if ($item.PSIsContainer -or $item.Length -eq 0 -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Not a release file: $entry"
    }
    $folder = [IO.Path]::GetDirectoryName($entry)
    if (!$files.ContainsKey($folder)) { $files[$folder] = @() }
    $files[$folder] += $entry
    $innoDest = if ($folder) { "{app}\$folder" } else { '{app}' }
    $innoFiles.Add(('Source: "{{#AppDir}}\{0}"; DestDir: "{1}"; Flags: ignoreversion' -f $entry, $innoDest))
    while ($folder) {
        $parent = [IO.Path]::GetDirectoryName($folder)
        if (!$folders.ContainsKey($parent)) { $folders[$parent] = @() }
        if ($folders[$parent] -notcontains $folder) { $folders[$parent] += $folder }
        $folder = $parent
    }
}
if ($Format -eq 'Inno') {
    $fileList = Join-Path $WorkDir 'Files.iss'
    [IO.File]::WriteAllLines($fileList, $innoFiles, $utf8)
    & $InnoCompiler "/DAppDir=$AppDir" "/DAppVersion=$Version" "/DFileList=$fileList" "/O$OutputDir" "/F$stem-Setup" "$PSScriptRoot\LumaChat.iss"
    if ($LASTEXITCODE) { throw "Inno Setup failed ($LASTEXITCODE)." }
    $package = Join-Path $OutputDir "$stem-Setup.exe"
} else {
    if (!$WixBin) { throw 'Set -WixBin to the folder containing WiX 3.14.1 candle.exe and light.exe.' }
    $WixBin = (Get-Item -LiteralPath $WixBin).FullName
    $manifest = [Collections.Generic.List[string]]::new()
    $refs = [Collections.Generic.List[string]]::new()
    $header = '<Include xmlns="http://schemas.microsoft.com/wix/2006/wi">'
    $manifest.Add($header)
    $refs.Add($header)

    # Each per-user component uses an HKCU key path. Keep IDs stable across releases.
    function Add-LumaDirectory([string] $Folder) {
        $id = 'D_' + ($Folder -replace '[^a-zA-Z0-9]', '_')
        if ($Folder) {
            $manifest.Add(('<Directory Id="{0}" Name="{1}">' -f $id, [IO.Path]::GetFileName($Folder)))
        }
        $hash = [Security.Cryptography.SHA256]::Create()
        try {
            $bytes = $hash.ComputeHash([Text.Encoding]::UTF8.GetBytes("LumaChat.Win64.Files.$id"))
            $guid = [Guid]::new([byte[]]$bytes[0..15]).ToString('B').ToUpperInvariant()
        } finally { $hash.Dispose() }
        $manifest.Add(('<Component Id="C{0}" Guid="{1}">' -f $id,$guid))
        $refs.Add(('<ComponentRef Id="C{0}" />' -f $id))
        $manifest.Add(('<RegistryValue Root="HKCU" Key="Software\LumaChat\Installer\Files" Name="{0}" Type="string" Value="[ProductVersion]" KeyPath="yes" />' -f $id))
        $manifest.Add(('<RemoveFolder Id="Clean{0}" On="uninstall" />' -f $id))
        if (!$Folder) { $manifest.Add('<RemoveFolder Id="CleanUserPrograms" Directory="UserPrograms" On="uninstall" />') }
        foreach ($entry in $files[$Folder]) {
            $fileId = if ($entry -eq 'Luma Chat.exe') { 'LumaExe' } else { 'F_' + ($entry -replace '[^a-zA-Z0-9]', '_') }
            $manifest.Add(('<File Id="{0}" Source="$(var.AppDir)\{1}" KeyPath="no" />' -f $fileId,$entry))
        }
        $manifest.Add('</Component>')
        foreach ($child in $folders[$Folder]) { Add-LumaDirectory $child }
        if ($Folder) { $manifest.Add('</Directory>') }
    }
    Add-LumaDirectory ''
    $manifest.Add('</Include>')
    $refs.Add('</Include>')
    [IO.File]::WriteAllLines("$WorkDir\Files.wxi", $manifest, $utf8)
    [IO.File]::WriteAllLines("$WorkDir\References.wxi", $refs, $utf8)
    $rtf = '{\rtf1\ansi\deff0{\fonttbl{\f0 Segoe UI;}}\f0\fs19 ' +
           ($license.Replace('\','\\').Replace('{','\{').Replace('}','\}') -replace '\r?\n','\par ') + '}'
    [IO.File]::WriteAllText("$WorkDir\License.rtf", $rtf, $utf8)
    $package = Join-Path $OutputDir "$stem.msi"
    $oldTemp, $oldTmp = $env:TEMP, $env:TMP
    try {
        $env:TEMP = $WorkDir
        $env:TMP = $WorkDir
        & "$WixBin\candle.exe" -nologo -arch x64 "-I$WorkDir" "-dAppDir=$AppDir" "-dAppIcon=$AppIcon" "-dAppVersion=$Version" "-dLicenseRtf=$WorkDir\License.rtf" -out "$WorkDir\LumaChat.wixobj" "$PSScriptRoot\LumaChat.wxs"
        if ($LASTEXITCODE) { throw "WiX compiler failed ($LASTEXITCODE)." }
        & "$WixBin\light.exe" -nologo -ext WixUIExtension -cultures:en-us -spdb -out $package "$WorkDir\LumaChat.wixobj"
        if ($LASTEXITCODE) { throw "WiX linker failed ($LASTEXITCODE)." }
    } finally {
        $env:TEMP, $env:TMP = $oldTemp, $oldTmp
    }
}
$hash = (Get-FileHash -LiteralPath $package -Algorithm SHA256).Hash.ToLowerInvariant()
[IO.File]::WriteAllText("$package.sha256", "$hash  $([IO.Path]::GetFileName($package))" + [Environment]::NewLine, $utf8)
Write-Host "Built $package ($($payload.Count) files). SHA256 $hash"
