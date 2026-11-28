param(
    [ValidateSet('msvc-release','msvc-debug','mingw-release')]
    [string]$Preset='mingw-release',
    [string]$VcpkgRoot=$env:VCPKG_ROOT,
    [string]$MingwRoot=$env:MINGW_ROOT,
    [string]$CMakeExe='cmake',
    [string]$NinjaExe=$env:NINJA_EXE
)
$ErrorActionPreference='Stop'
$projectRoot=Split-Path $PSScriptRoot -Parent
# Local portable tools, if installed by the initial setup. Environment/parameters take priority.
if(!$VcpkgRoot -and (Test-Path 'D:\NoLimit-tools\vcpkg')) { $VcpkgRoot='D:\NoLimit-tools\vcpkg' }
if(!$MingwRoot -and (Test-Path 'D:\Other\MSYS2\mingw64\bin\g++.exe')) { $MingwRoot='D:\Other\MSYS2\mingw64' }
if(!$NinjaExe) {
    if(Get-Command ninja -ErrorAction SilentlyContinue) { $NinjaExe=(Get-Command ninja).Source }
    elseif(Test-Path 'D:\NoLimit-tools\ninja\ninja.exe') { $NinjaExe='D:\NoLimit-tools\ninja\ninja.exe' }
}
if($CMakeExe -eq 'cmake' -and !(Get-Command cmake -ErrorAction SilentlyContinue) -and (Test-Path 'D:\NoLimit-tools\cmake-3.31.8-windows-x86_64\bin\cmake.exe')) {
    $CMakeExe='D:\NoLimit-tools\cmake-3.31.8-windows-x86_64\bin\cmake.exe'
}
if(!$VcpkgRoot -or !(Test-Path "$VcpkgRoot/scripts/buildsystems/vcpkg.cmake")) { throw 'Set VCPKG_ROOT to a bootstrapped vcpkg checkout.' }
if(!$NinjaExe -or !(Test-Path $NinjaExe)) { throw 'Set NINJA_EXE to ninja.exe.' }
$env:VCPKG_ROOT=$VcpkgRoot; $env:NINJA_EXE=$NinjaExe
if($Preset -like 'mingw-*') {
    if(!$MingwRoot -or !(Test-Path "$MingwRoot/bin/g++.exe")) { throw 'Set MINGW_ROOT to MinGW64.' }
    $env:MINGW_ROOT=$MingwRoot
    $env:PATH="$MingwRoot/bin;$env:PATH"
} elseif(!(Get-Command cl -ErrorAction SilentlyContinue)) {
    throw 'Run this script from an x64 Native Tools Command Prompt / Developer PowerShell for VS.'
}
Push-Location $projectRoot
try {
    & $CMakeExe --preset $Preset
    if($LASTEXITCODE) { throw 'CMake configuration failed.' }
    & $CMakeExe --build --preset $Preset --parallel 6
    if($LASTEXITCODE) { throw 'Build failed.' }
    $ctestExe=Join-Path (Split-Path (Get-Command $CMakeExe).Source -Parent) 'ctest.exe'
    & $ctestExe --preset $Preset
    if($LASTEXITCODE) { throw 'Tests failed.' }
} finally { Pop-Location }
