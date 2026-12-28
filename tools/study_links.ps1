$ErrorActionPreference='Stop'
if ($env:TF_QUIET -ne '1') { throw 'Run inside quiet8.py.' }
$offline=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\..\铸潮-领航-同局验证\实战')).Path
$install=Join-Path $offline '客户端'
$game=Join-Path $install 'Tideforge.exe'
$replays=Join-Path $offline '最近录像'
$summary=Get-Content -Encoding utf8 -LiteralPath (Join-Path $install 'study-client.json') -Raw | ConvertFrom-Json -AsHashtable
if (-not (Test-Path -LiteralPath $game -PathType Leaf)) { throw 'Missing study client.' }
if ((Get-FileHash -Algorithm SHA256 -LiteralPath $game).Hash -ne $summary.files['Tideforge.exe']) { throw 'Unexpected desktop version.' }
if (-not (Test-Path -LiteralPath $replays -PathType Container)) { New-Item -ItemType Directory -Path $replays | Out-Null }
if ((Get-Item -LiteralPath $replays).LinkType) {throw 'Unexpected replay name'}
$shell=New-Object -ComObject WScript.Shell
$expected=@('full','off','ppo','aux','linear','trial')
$titles=@('续训前原版','关闭全部模型','仅主策略','仅辅助模型','仅规则与线性','本轮入选版')
if ($summary['keys'].Count -notin @(5,6)) { throw 'Invalid client mode count' }
for ($i=0; $i -lt $summary['keys'].Count; $i++){
    $mode=$expected[$i]
    if ($mode -cne $summary['keys'][$i] -or $titles[$i] -cne $summary['names'][$i]) { throw 'Unknown profile' }
    if (-not (Test-Path -LiteralPath (Join-Path $install "arena\study\$mode\bots\Helm.py") -PathType Leaf)) {throw 'Missing study variant'}
    $fileName='{0:D2}-{1}.lnk' -f ($i+1),$titles[$i]
    foreach ($dest in @($offline,$replays)) {
        $argsText="--helm-study $mode"
        if ($dest -eq $offline) {$argsText+=' --cash 4000'} else {$argsText+=' --latest-player'}
        $path=Join-Path $dest $fileName
        $shortcut=$shell.CreateShortcut($path)
        if (Test-Path -LiteralPath $path) {
            if ($shortcut.TargetPath -ne $game -or $shortcut.Arguments -cne $argsText) { throw "Shortcut changed elsewhere $path" }
        } else {
            $shortcut.TargetPath=$game
            $shortcut.WorkingDirectory=$install
            $shortcut.Arguments=$argsText
            $shortcut.Description="铸潮 · 领航试打 · "+$titles[$i]
            $shortcut.Save()
        }
        $review=$shell.CreateShortcut($path)
        if ($review.TargetPath -ne $game -or $review.WorkingDirectory -ne $install -or $review.Arguments -cne $argsText){ throw 'Link invalid' }
        Write-Output "$fileName $argsText"
    }
}
