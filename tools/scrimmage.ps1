#requires -Version 7
param(
  [string]$Lab = "$PSScriptRoot/../build/Release/rival_lab.exe",
  [string]$Output = "$PSScriptRoot/../docs/守势与突袭-整局记录.csv"
)
$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path -LiteralPath $Lab).Path
$sets=foreach($level in 1,2){
    foreach($team in 0,1){
        foreach($strategy in 1,2,3){
            [pscustomobject]@{Level=$level;Team=$team;Strategy=$strategy}
        }
    }
}
$rows=$sets | ForEach-Object -Parallel {
    $params=$_
    $out=& $using:exe $params.Level $params.Strategy 900 -1 $params.Team
    if ($LASTEXITCODE -or $out.Count -ne 3) {throw "bad run $params"}
    $out | ConvertFrom-Csv
} -ThrottleLimit 3
if ($rows.Count -ne 24) {throw 'incomplete set of matches'}
$rows=$rows | Sort-Object -Property level,map,faction,scenario
$report=$rows | Select-Object level,map,faction,scenario,seconds,winner,tech,earned,orders,kills,lost,ramOrders,crushed,wallRuns,breaches,fieldForts | ConvertTo-Csv -UseQuotes AsNeeded
[IO.File]::WriteAllText($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Output),($report -join "`n")+"`n",[Text.UTF8Encoding]::new($false))
$rows | Group-Object level,map | ForEach-Object {
    $g=$_.Group
    [pscustomobject]@{
        Level=$g[0].level;Map=$g[0].map
        Script=$g.Where({$_.winner -eq '0'}).Count
        AI=$g.Where({$_.winner -eq '1'}).Count
        Unfinished=$g.Where({$_.winner -eq '-1'}).Count
        Orders=($g | Measure-Object ramOrders -Sum).Sum
        Crushed=($g | Measure-Object crushed -Sum).Sum
        Walls=($g | Measure-Object wallRuns -Sum).Sum
    }
}