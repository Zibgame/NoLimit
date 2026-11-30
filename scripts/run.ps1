param(
    [string]$Source='',
    [string]$Model='',
    [switch]$Windowed,
    [switch]$CPU,
    [switch]$Demo,
    [ValidateSet('msvc-release','msvc-debug','mingw-release')]
    [string]$Preset='mingw-release'
)
$projectRoot=Split-Path $PSScriptRoot -Parent
$binary=Join-Path $projectRoot "NoLimit.exe"
if(!(Test-Path $binary)) { throw 'Build NoLimit first with scripts/build.ps1.' }
$arguments=@()
if($Windowed) { $arguments+='--windowed' } else { $arguments+='--overlay' }
if($Demo) { $arguments+='--demo' }
if($Source) { $arguments+=@('--source',$Source) } elseif(!$Demo) { $arguments+='--screen' }
if($Model) { $arguments+=@('--model',$Model) }
if($CPU) { $arguments+='--cpu' }
& $binary @arguments
