#requires -Version 5.1
[CmdletBinding()]
param(
    [Parameter(Mandatory)] [string] $AppDir,
    [ValidatePattern('^\d+\.\d+\.\d+$')] [string] $Version = '1.1.1',
    [string] $OutputDir = (Join-Path $PWD 'dist')
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$AppDir = (Get-Item -LiteralPath $AppDir).FullName
$payload = @(& "$PSScriptRoot\Get-LumaPayload.ps1" -AppDir $AppDir -Version $Version)
$OutputDir = (New-Item -ItemType Directory -Path $OutputDir -Force).FullName
$name = "Luma-Chat-$Version-x64.zip"
$package = Join-Path $OutputDir $name
$temporary = Join-Path $OutputDir ([IO.Path]::GetRandomFileName())
try {
    # Place managed files directly at archive root, using standard ZIP separators.
    $zip = [IO.Compression.ZipFile]::Open($temporary, [IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($entry in $payload) {
            $source = Join-Path $AppDir $entry
            $null = [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $source, $entry.Replace('\','/'))
        }
    } finally { $zip.Dispose() }

    # Read the completed ZIP back before it can replace an earlier verified build.
    $zip = [IO.Compression.ZipFile]::OpenRead($temporary)
    try {
        if ($zip.Entries.Count -ne $payload.Count) { throw 'Unexpected ZIP file count.' }
        foreach ($entry in $payload) {
            $file = $zip.GetEntry($entry.Replace('\','/'))
            if (!$file) { throw "Missing file in ZIP: $entry" }
            $stream = $file.Open()
            try { $actual = (Get-FileHash -Algorithm SHA256 -InputStream $stream).Hash }
            finally { $stream.Dispose() }
            $expected = (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $AppDir $entry)).Hash
            if ($actual -ne $expected) { throw "ZIP content mismatch: $entry" }
        }
    } finally { $zip.Dispose() }
    $hash = (Get-FileHash -LiteralPath $temporary -Algorithm SHA256).Hash.ToLowerInvariant()
    Move-Item -LiteralPath $temporary -Destination $package -Force
    [IO.File]::WriteAllText("$package.sha256", "$hash  $name" + [Environment]::NewLine, [Text.Encoding]::ASCII)
    Write-Host "Verified $($payload.Count) files in $package. SHA256 $hash"
} finally {
    if (Test-Path -LiteralPath $temporary) { Remove-Item -LiteralPath $temporary }
}
