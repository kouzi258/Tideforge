param(
  [ValidateSet('Debug','Release','RelWithDebInfo')][string]$Config = 'Release',
  [string]$SDL3Dir = $env:SDL3_DIR,
  [string]$BoostRoot = $env:BOOST_ROOT,
  [switch]$SkipLan,
  [string]$InstallDir = "$PSScriptRoot/play-0.11.8",
  [switch]$SkipInstall,
  [string]$CMakeExe
)
$ErrorActionPreference = 'Stop'

# On some Windows installations the standalone CMake 4.0.1 process exits
# during configuration in a non-ASCII directory. Use VS's native tool pair
# there, and keep the process working directory independent of project paths.
$unicodePath = $PSScriptRoot -match '[^\x00-\x7f]'
if (-not $CMakeExe) {
  $found = Get-Command -Name cmake.exe -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1
  if ($found) { $CMakeExe = $found.Source }
  if ($unicodePath -or -not $found) {
    $where = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
    if (Test-Path -LiteralPath $where -PathType Leaf) {
      $nativeTool = & $where -latest -products '*' -version '[17.0,18.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' | Select-Object -First 1
      if ($nativeTool -and (Test-Path -LiteralPath $nativeTool -PathType Leaf)) {
        $v = (Get-Item -LiteralPath $nativeTool).VersionInfo
        if ($v.FileMajorPart -gt 3 -or ($v.FileMajorPart -eq 3 -and $v.FileMinorPart -ge 24)) { $CMakeExe = $nativeTool }
      }
    }
  }
}
if (-not $CMakeExe) {throw 'CMake >=3.24 not found. Set -CMakeExe or install CMake with Visual Studio 2022.'}
$CMakeExe = (Resolve-Path -LiteralPath $CMakeExe).Path
$ctestExe = Join-Path (Split-Path -Parent $CMakeExe) 'ctest.exe'
$buildDir = Join-Path $PSScriptRoot 'build'
if (-not $SDL3Dir) { $SDL3Dir='D:/worksoft/SDL3-devel-3.2.16-VC/SDL3-3.2.16/cmake' }
if (-not [IO.Path]::IsPathRooted($SDL3Dir)) { $SDL3Dir = Join-Path $PSScriptRoot $SDL3Dir }
if (-not [IO.Path]::IsPathRooted($InstallDir)) { $InstallDir = Join-Path $PSScriptRoot $InstallDir }
Write-Host "CMake: $CMakeExe"
$lan = 'OFF'
if (-not $BoostRoot -and (Test-Path -LiteralPath 'D:/worksoft/boost_1_88_0/boost/beast.hpp')) {
  $BoostRoot = 'D:/worksoft/boost_1_88_0'
}
if (-not $SkipLan -and $BoostRoot) { $lan='ON' }
if (-not $SkipLan -and $lan -eq 'OFF') {
  Write-Warning 'Set -BoostRoot to include the LAN host. Direct connect and online play remain available.'
}
Push-Location -LiteralPath $env:SystemRoot
try {
  & $CMakeExe -S $PSScriptRoot -B $buildDir -G "Visual Studio 17 2022" -A x64 "-DSDL3_DIR=$SDL3Dir" "-DTIDEFORGE_WITH_LAN=$lan" "-DBOOST_ROOT=$BoostRoot"
  if ($LASTEXITCODE) { throw "Configuration failed ($LASTEXITCODE)" }
  & $CMakeExe --build $buildDir --config $Config --parallel 4
  if ($LASTEXITCODE) { throw 'Compilation failed' }
  & $ctestExe --test-dir $buildDir -C $Config --output-on-failure
  if ($LASTEXITCODE) { throw 'Tests failed' }
  if (-not $SkipInstall) {
    & $CMakeExe --install $buildDir --config $Config --prefix $InstallDir
    if ($LASTEXITCODE) {throw 'Deployment failed'}
  }
} finally {Pop-Location}
