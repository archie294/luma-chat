#requires -Version 5.1
# Shared allowlist for the MSI, Inno installer and portable update package.
[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string] $AppDir,
    [Parameter(Mandatory)] [string] $Version
)
$ErrorActionPreference = 'Stop'
$root = Get-Item -LiteralPath $AppDir
if (!$root.PSIsContainer -or ($root.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
    throw 'Use a regular staging directory.'
}
$payload = @(Get-Content -LiteralPath "$PSScriptRoot\payload.txt" | Where-Object { $_ -and !($_.StartsWith('#')) })
$seen = @{}
foreach ($entry in $payload) {
    if ($seen.ContainsKey($entry)) { throw "Duplicate release file: $entry" }
    $seen[$entry] = $true
    $item = $root
    foreach ($part in $entry.Split('\')) {
        if ($part -notmatch '^[A-Za-z0-9._ -]+$' -or $part -match '[. ]$') {
            throw "Invalid file in payload.txt: $entry"
        }
        $item = Get-Item -LiteralPath (Join-Path $item.FullName $part)
        if ($item.Attributes -band [IO.FileAttributes]::ReparsePoint) {
            throw "Refusing to follow a link inside the staged release: $entry"
        }
    }
    if ($item.PSIsContainer -or $item.Length -eq 0) { throw "Not a release file: $entry" }
    if ($entry -eq 'Luma Chat.exe' -and $item.VersionInfo.ProductVersion -ne $Version) {
        throw "The staged app reports $($item.VersionInfo.ProductVersion), expected $Version."
    }
}
if ($payload -cnotcontains 'Luma Chat.exe' -or $payload -cnotcontains 'LICENSE') {
    throw 'The payload requires Luma Chat.exe and LICENSE.'
}
$payload
