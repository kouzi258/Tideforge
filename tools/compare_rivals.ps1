#requires -Version 7.4
# Run paired deterministic skirmishes using the same map, player faction,
# war fog, orders, timing and resource rules for each computer difficulty.
param(
    [string]$Output = "$PSScriptRoot/../qa/paired-skirmishes.csv",
    [ValidateRange(1,7200)][int]$Seconds = 900,
    [switch]$SkipBuild
)
$ErrorActionPreference='Stop'
$path=[IO.Path]::GetFullPath($Output, (Get-Location).Path)
Push-Location -LiteralPath (Split-Path -Path $PSScriptRoot -Parent)
try {
    if (!$SkipBuild) {
        cmake --build build --config Release --target rival_lab --parallel 4 | Out-Host
        if ($LASTEXITCODE) {throw 'Unable to build rival_lab'}
    }
    $rows=foreach ($level in 2,3) {
        foreach ($faction in 0,1) {
            foreach ($scenarios in -1,-2,-3) {
                $run=& .\build\Release\rival_lab.exe $level $scenarios $Seconds -1 $faction
                if ($LASTEXITCODE) {throw "Simulation failed on level $level"}
                $run | ConvertFrom-Csv
            }
        }
    }
    $keys=$rows | Group-Object level,map,faction,scenario
    if ($rows.Count -ne 128 -or $keys.Count -ne 128) {throw 'Expected 128 distinct results'}
    if ($rows | Where-Object { [int]$_.level -eq 2 -and ([int]$_.chat -or [int]$_.phase) }) {
        throw 'Strong difficulty should not taunt'
    }
    if ($rows | Where-Object { [int]$_.scenario -ge 12 -and [int]$_.playerLaunches -ne 2 }) {
        throw 'A scripted dual launch did not occur'
    }
    $null=[IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($path))
    $rows | Sort-Object { [int]$_.level },{ [int]$_.scenario },{ [int]$_.faction },{ [int]$_.map } |
        Export-Csv -UseQuotes AsNeeded -Encoding utf8 -LiteralPath $path
    foreach ($level in 2,3) {
        $group=@($rows | Where-Object level -EQ $level)
        [pscustomobject]@{
            Difficulty=$level
            Games=$group.Count
            AI=@($group | Where-Object winner -EQ 1).Count
            Player=@($group | Where-Object winner -EQ 0).Count
            Timeout=@($group | Where-Object winner -EQ -1).Count
            Exhibition=@($group | Where-Object phase -NE 0).Count
            Parade=@($group | Where-Object parades -GT 0).Count
            OwnStrike=@($group | Where-Object self -GT 0).Count
        }
    }
    Write-Host $path
} finally {Pop-Location}
