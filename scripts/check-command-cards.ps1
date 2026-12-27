# Visual regression for the stock Gothic II HUD at 1920x1080.
param(
    [Parameter(Mandatory)][string]$Before,
    [Parameter(Mandatory)][string]$Active,
    [Parameter(Mandatory)][string]$Expired,
    [Parameter(Mandatory)][string]$Stack,
    [Parameter(Mandatory)][string]$Cleared,
    [Parameter(Mandatory)][string]$Resumed
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

function Test-GameplayFrame([string]$Path, [int]$Cards) {
    $image = [System.Drawing.Bitmap]::new((Get-Item -LiteralPath $Path).FullName)
    try {
        if ($image.Width -ne 1920 -or $image.Height -ne 1080) { throw "Expected 1920x1080 in $Path" }
        # The red fill spans most of the bar when the hero and NPC are healthy.
        foreach ($bar in @(@('hero', 24, 1052), @('focus', 848, 24))) {
            $red = 0
            for ($x = $bar[1]; $x -lt ($bar[1] + 220); $x += 2) {
                $p = $image.GetPixel($x, $bar[2])
                if ($p.R -gt 76 -and $p.R -gt 3 * $p.G -and $p.R -gt 3 * $p.B) { $red++ }
            }
            if ($red -lt 65) { throw "Missing $($bar[0]) health bar in $Path ($red/110)" }
        }
        # Check the gold sequence numbers against a dark background. A disabled
        # overlay must fail the active frames even if both bars are visible.
        for ($row = 0; $row -lt 4; $row++) {
            $gold = 0
            $top = 198 + 61 * $row
            for ($y = $top; $y -lt ($top + 27); $y++) {
                for ($x = 61; $x -lt 91; $x++) {
                    $p = $image.GetPixel($x, $y)
                    if ($p.R -gt 140 -and $p.G -gt 92 -and $p.B -lt 125 -and $p.R -gt 1.6 * $p.B) { $gold++ }
                }
            }
            if (($gold -ge 35) -ne ($row -lt $Cards)) { throw "Expected $Cards cards in $Path (row $row)" }
        }
    } finally {
        $image.Dispose()
    }
}

Test-GameplayFrame $Before 0
Test-GameplayFrame $Active 1
Test-GameplayFrame $Expired 0
Test-GameplayFrame $Stack 4
Test-GameplayFrame $Cleared 0
Test-GameplayFrame $Resumed 0
