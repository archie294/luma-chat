#requires -Version 5.1
[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string] $Package,
    [Parameter(Mandatory)] [string] $AppDir,
    [string] $Version = '1.1.0',
    [string] $WorkDir = (Join-Path $PWD 'build\installer-check'),
    [string] $WixBin = $(if ($env:WIX) { Join-Path $env:WIX 'bin' })
)
$ErrorActionPreference = 'Stop'
if (!$WixBin) { throw 'Specify the folder containing WiX 3.14.1 dark.exe with -WixBin.' }
$Package = (Get-Item -LiteralPath $Package).FullName
$base = (New-Item -ItemType Directory -Path $WorkDir -Force).FullName
$check = (New-Item -ItemType Directory -Path (Join-Path $base ([guid]::NewGuid().ToString('N')))).FullName
$oldTemp, $oldTmp = $env:TEMP, $env:TMP
try {
    $env:TEMP = $check
    $env:TMP = $check
    & "$WixBin\dark.exe" -nologo -sui -sras -x "$check\Extract" -out "$check\package.wxs" $Package
    if ($LASTEXITCODE) { throw "Could not read MSI ($LASTEXITCODE)." }
} finally {
    $env:TEMP, $env:TMP = $oldTemp, $oldTmp
}
[xml]$doc = Get-Content -LiteralPath "$check\package.wxs" -Raw -Encoding UTF8
$product = $doc.Wix.Product
if ($product.Name -ne 'Luma Chat' -or $product.Version -ne $Version -or $product.Package.Platform -ne 'x64') {
    throw 'Unexpected MSI identity or platform.'
}
$payload = @(& "$PSScriptRoot\Get-LumaPayload.ps1" -AppDir $AppDir -Version $Version)
$files = @($doc.SelectNodes("//*[local-name()='File']"))
if ($files.Count -ne $payload.Count) { throw "Found $($files.Count) files instead of $($payload.Count)." }
foreach ($entry in $payload) {
    $id = if ($entry -eq 'Luma Chat.exe') { 'LumaExe' } else { 'F_' + ($entry -replace '[^a-zA-Z0-9]', '_') }
    $file = $files | Where-Object { $_.Id -eq $id }
    if ($null -eq $file) { throw "Missing $entry." }
    $actual = $file.Name
    $owner = $file.ParentNode.ParentNode
    while ($owner -and $owner.Id -ne 'INSTALLFOLDER') {
        $actual = $owner.Name + '\' + $actual
        $owner = $owner.ParentNode
    }
    if ($actual -cne $entry -or !$owner) { throw "Incorrect location: $actual instead of $entry." }
    $sourceHash = (Get-FileHash -LiteralPath (Join-Path $AppDir $entry)).Hash
    $extractedHash = (Get-FileHash -LiteralPath "$check\Extract\File\$id").Hash
    if ($sourceHash -ne $extractedHash) { throw "Payload mismatch: $entry." }
}
if ($doc.SelectNodes("//*[local-name()='Shortcut']").Count -ne 2) { throw 'Missing shortcuts.' }
if ($doc.SelectNodes("//*[local-name()='Feature' and @Id='DesktopShortcut' and @Level='2']").Count -ne 1) {
    throw 'Desktop shortcut should be optional.'
}
if ($doc.SelectNodes("//*[local-name()='Property' and @Id='ALLUSERS']").Count -gt 0) { throw 'Expected a per-user installation.' }
if ($doc.SelectNodes("//*[local-name()='RegistryValue' and @Root='HKCU' and @Key='Software\LumaChat\Installer' and @Name='MsiDirectory' and @Type='string' and @Value='[INSTALLFOLDER]']").Count -ne 1) {
    throw 'Missing MSI installation directory for the Luma updater.'
}
if ($product.Package.InstallPrivileges -ne 'limited' -or $product.UpgradeCode -ne '{212ACB43-E4CE-450D-BDC8-94B18DA4AFC6}') {
    throw 'Unrecognized installer scope or upgrade family.'
}
if ($doc.SelectNodes("//*[local-name()='CustomAction']").Count -gt 0) { throw 'Unexpected MSI custom actions.' }
$hash = (Get-FileHash -LiteralPath $Package).Hash
if (!(Get-Content -LiteralPath "$Package.sha256" -Raw).StartsWith($hash, [StringComparison]::OrdinalIgnoreCase)) {
    throw 'MSI checksum does not match.'
}
Write-Host "Verified $($files.Count) file hashes and destinations in Luma Chat $Version x64. No installation was performed."
