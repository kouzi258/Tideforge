#requires -Version 7.4
param([string]$FFmpeg, [ValidateSet('all','both','drill','match','joint','arsenal','infantry','heroes','commands','impossible','coast','doctrine','protocols','industry','latest')][string]$Mode='latest',[switch]$CheckOnly)
$ErrorActionPreference = 'Stop'
Push-Location -LiteralPath (Split-Path -Path $PSScriptRoot -Parent)
try {
    if (!$CheckOnly -and !$FFmpeg) {
        $encoder = Get-Command -Name ffmpeg -ErrorAction SilentlyContinue
        if ($encoder) {$FFmpeg=$encoder.Source}
        else {$FFmpeg=python -X utf8 -c 'import imageio_ffmpeg;print(imageio_ffmpeg.get_ffmpeg_exe())'}
    }
    if (!$CheckOnly -and !(Test-Path -LiteralPath $FFmpeg)) {throw 'Pass -FFmpeg with the path of the encoder'}
    cmake --build build --config Release --target gameplay_capture --parallel 4
    if ($LASTEXITCODE) {throw 'Unable to build gameplay_capture'}
    $null=New-Item -Path qa,docs -ItemType Directory -Force
    # Keep legacy recordings from earlier game versions untouched.
    $clips=[ordered]@{
        drill      = @('碾压演练-0.9',21,'drill-preview')
        match      = @('断潮湾-遭遇战实录-0.9',63,'match-preview')
        joint      = @('海空前线-实机演示-0.9',77,'preview')
        arsenal    = @('远域决战-实机演示-0.9',104,'scout')
        infantry   = @('步兵前线-实机演示-0.9',64,'platoon-preview')
        heroes     = @('双雄前线-实机演示-0.9',68,'heroes-preview')
        commands   = @('战术指挥-实机演示-0.9',60,'commands-preview')
        impossible = @('不可能-实机演示-0.9',80,'impossible-preview')
        coast      = @('海岸攻防-实机演示-0.9',90,'coast-preview')
        doctrine   = @('守势与突袭-实机演示',108,'doctrine-preview')
        protocols  = @('战地协议-实机演示',48,'protocols-preview')
        industry   = @('矿区争夺-实机演示',48,'industry-preview')
    }
    foreach ($film in $clips.Keys) {
        if ($Mode -eq 'both' -and $film -notin 'drill','match') {continue}
        if ($Mode -eq 'latest' -and $film -ne 'industry') {continue}
        if ($Mode -notin 'both','all','latest' -and $film -ne $Mode) {continue}
        $pcm="qa/$film.pcm"
        $silent="qa/$film-mute.mp4"
        $name,$duration,$preview=$clips[$film]
        $path="docs/$name.mp4"
        if ($CheckOnly) {
            $bin=(Resolve-Path -LiteralPath './build/Release/gameplay_capture.exe').Path
            $work=(New-Item -ItemType Directory -Force -Path "qa/recording-checks/$film").FullName
            $job=Start-Process -FilePath $bin -ArgumentList "$preview audio.pcm" -WorkingDirectory $work -PassThru -Wait -WindowStyle Hidden -RedirectStandardOutput "$work/check.out" -RedirectStandardError "$work/check.log"
            if ($job.ExitCode -or (Get-Item -LiteralPath "$work/audio.pcm").Length -ne $duration*48000*4) {
                Get-Content -LiteralPath "$work/check.log" -Tail 4
                throw "Preview failed for $film"
            }
            Write-Output "$film passed ($duration s)"
            continue
        }
        & .\build\Release\gameplay_capture.exe $film $pcm | & $FFmpeg -hide_banner -loglevel error -y -f rawvideo -pixel_format bgra -video_size 1600x900 -framerate 30 -i pipe:0 -an -vf 'scale=out_color_matrix=bt709,format=yuv420p' -colorspace bt709 -color_trc bt709 -color_primaries bt709 -c:v libx264 -threads 6 -preset veryfast -crf 16 -g 60 $silent
        if ($LASTEXITCODE -or (Get-Item -LiteralPath $pcm).Length -ne $duration*48000*4) {throw "Frame capture error for $film"}
        $chapters=@()
        if (Test-Path -LiteralPath "tools/$film.ffmeta") {
            $chapters=@('-f','ffmetadata','-i',"tools/$film.ffmeta",'-map_metadata','2','-map_chapters','2')
        }
        & $FFmpeg -hide_banner -loglevel error -y -i $silent -f s16le -ar 48000 -ac 2 -i $pcm @chapters -c:v copy -c:a aac -b:a 192k -movflags +faststart $path
        if ($LASTEXITCODE) {throw "Could not mux $film"}
        & $FFmpeg -hide_banner -v error -xerror -i $path -f null -
        if ($LASTEXITCODE) {throw "Could not decode $film"}
        Get-Item -LiteralPath $path | Select-Object Name,Length
    }
} finally {Pop-Location}
