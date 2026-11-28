param(
    [string]$Source='',
    [ValidateSet('msvc-release','msvc-debug','mingw-release')]
    [string]$Preset='mingw-release'
)
$projectRoot=Split-Path $PSScriptRoot -Parent
$binary=Join-Path $projectRoot "out/build/$Preset/NoLimit.exe"
if(!(Test-Path $binary)) { throw 'Build NoLimit first with scripts/build.ps1.' }
if($Source) { & $binary --source $Source } else { & $binary }
