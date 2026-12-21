[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Path
)

$ErrorActionPreference = 'Stop'
if ($env:GITHUB_SHA -cnotmatch '^[0-9a-f]{40}$' -or $env:GITHUB_RUN_NUMBER -notmatch '^[1-9][0-9]*$' -or !$env:GITHUB_REPOSITORY) {
    throw 'Missing release coordinates from GitHub Actions'
}

$file = Get-Item -LiteralPath $Path
$version = $file.VersionInfo.ProductVersion
& "$PSScriptRoot/check-dll.ps1" -Path $file.FullName
$stableTag = "v$version"
$matchingTag = git tag --points-at $env:GITHUB_SHA --list $stableTag
if ($LASTEXITCODE) { throw 'Failed to check release tags' }
$publish = $env:GITHUB_REF -ceq 'refs/heads/master' -and $matchingTag -ceq $stableTag
$tag = if ($publish) { $stableTag } else { "$stableTag-build.$env:GITHUB_RUN_NUMBER" }
$hash = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
$notes = @"
Copy GothicTest.dll into System/Autorun in a Gothic I Classic or Gothic II Night of the Raven installation with Union.

[Changelog](https://github.com/$env:GITHUB_REPOSITORY/blob/$env:GITHUB_SHA/CHANGELOG.md)

Commit $env:GITHUB_SHA

SHA-256 $hash
"@

# A retry has the same run number. Never replace a public download.
$draft = gh release view $tag --repo $env:GITHUB_REPOSITORY --json isDraft --jq '.isDraft' 2>$null
if ($LASTEXITCODE -eq 0) {
    if ($draft -ne 'true') { Write-Host "$tag is already public"; return }
    gh release upload $tag $file.FullName --repo $env:GITHUB_REPOSITORY --clobber
    if ($LASTEXITCODE) { throw 'Failed to replace the draft DLL' }
    gh release edit $tag --repo $env:GITHUB_REPOSITORY --notes $notes
} else {
    gh release create $tag $file.FullName --repo $env:GITHUB_REPOSITORY --target $env:GITHUB_SHA --draft --title "GothicTest $tag" --notes $notes
}
if ($LASTEXITCODE) { throw "Failed to write draft $tag" }

if ($publish) {
    gh release edit $tag --repo $env:GITHUB_REPOSITORY --draft=false --latest
    if ($LASTEXITCODE) { throw "Failed to publish $tag" }
}
