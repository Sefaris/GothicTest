[CmdletBinding()]
param([string]$Destination = (Join-Path $PSScriptRoot '../vendor/template'))

$ErrorActionPreference = 'Stop'
$revision = '42a8a0cb61a5390696cdbcfe1a918c9e1b25b6f8'
$remote = 'https://github.com/Patrix9999/union-plugin-template.git'

if (Test-Path -LiteralPath $Destination) {
    $head = git -C $Destination rev-parse HEAD
    if ($LASTEXITCODE -or $head -ne $revision) {
        throw 'An existing SDK checkout has a different revision. Pass another -Destination or use -DUNION_SDK.'
    }
} else {
    git init --quiet $Destination
    if ($LASTEXITCODE) { throw 'Cannot initialize SDK checkout' }
    git -C $Destination remote add origin $remote
    if ($LASTEXITCODE) { throw 'Cannot configure the SDK remote' }
    git -C $Destination fetch --depth 1 origin $revision
    if ($LASTEXITCODE) { throw 'Cannot fetch the pinned SDK' }
    git -C $Destination checkout --quiet --detach $revision
    if ($LASTEXITCODE) { throw 'Cannot check out the pinned SDK' }
}
git -C $Destination submodule update --init --recursive --depth 1 --jobs 4 -- dependencies/union
if ($LASTEXITCODE) { throw 'Cannot populate the Union SDK dependencies' }
Write-Host "Union SDK $revision ready in $Destination"
