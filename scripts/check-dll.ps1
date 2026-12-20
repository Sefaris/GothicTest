[CmdletBinding()]
param(
    [string]$Path = (Join-Path $PSScriptRoot '../artifacts/GothicTest.dll'),
    [string]$Tag
)

$ErrorActionPreference = 'Stop'
$file = Get-Item -LiteralPath $Path
if ($file.Name -cne 'GothicTest.dll') { throw 'Expected GothicTest.dll' }

# Inspect the PE headers and version resource without loading code into PowerShell.
$reader = [IO.BinaryReader]::new($file.OpenRead())
try {
    if ($reader.ReadUInt16() -ne 0x5A4D) { throw 'Missing MZ header' }
    $reader.BaseStream.Position = 0x3C
    $offset = $reader.ReadUInt32()
    $reader.BaseStream.Position = $offset
    if ($reader.ReadUInt32() -ne 0x4550) { throw 'Missing PE header' }
    if ($reader.ReadUInt16() -ne 0x014C) { throw 'Expected x86 machine type' }
    $reader.BaseStream.Position = $offset + 22
    if (($reader.ReadUInt16() -band 0x2000) -eq 0) { throw 'Expected a DLL' }
    if ($reader.ReadUInt16() -ne 0x010B) { throw 'Expected PE32' }
} finally {
    $reader.Dispose()
}
$version = $file.VersionInfo.ProductVersion
if ($file.VersionInfo.OriginalFilename -cne $file.Name -or $version -notmatch '^\d+\.\d+\.\d+$') {
    throw 'Missing bridge version information'
}
if ($Tag -and $Tag -cne "v$version") { throw "Tag $Tag does not match DLL v$version" }
$hash = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
Write-Host "GothicTest.dll v$version (Windows x86) SHA-256 $hash"
