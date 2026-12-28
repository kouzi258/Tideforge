#requires -Version 7
param(
  [string]$Lab = "$PSScriptRoot/../build/Release/balance_lab.exe",
  [string]$Output = "$PSScriptRoot/../docs/矿区争夺-交战记录.csv"
)
$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path -LiteralPath $Lab).Path
$sheet = [System.Collections.Generic.List[string]]::new()
foreach ($domain in 'land','combined') {
    foreach ($layout in 'line','flanks') {
        foreach ($mode in 'advance','skills') {
            $flags = @('8','--detail')
            if ($domain -eq 'combined') {$flags += '--combined'}
            if ($layout -eq 'flanks') {$flags += '--flanks'}
            if ($mode -eq 'skills') {$flags += '--skills'}
            if ($domain -eq 'land') {$flags += '--verify'}
            $results = & $exe @flags
            if ($LASTEXITCODE -or $results.Count -ne 289) {throw "bad run $flags"}
            if (!$sheet.Count) {$sheet.Add("domain,formation,commands,"+$results[0])}
            foreach ($item in $results[1..288]) {$sheet.Add("$domain,$layout,$mode,"+$item)}
        }
    }
}
if ($sheet.Count -ne 2305) {throw 'incomplete set of encounters'}
[IO.File]::WriteAllText($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output),($sheet -join "`n")+"`n",[Text.UTF8Encoding]::new($false))
$sheet | ConvertFrom-Csv | Group-Object phase | ForEach-Object {
    $battles=$_.Group
    [pscustomobject]@{
        Tech=$_.Name
        Seawall=$battles.Where({$_.advantage -eq 'seawall'}).Count
        Gale=$battles.Where({$_.advantage -eq 'gale'}).Count
        Close=$battles.Where({$_.advantage -eq 'draw'}).Count
        DeltaPercent=[Math]::Round(($battles | Measure-Object -Property delta_pct -Average).Average,2)
    }
}
