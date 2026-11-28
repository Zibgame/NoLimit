param(
    [ValidateSet('msvc-release','msvc-debug','mingw-release')]
    [string]$Preset='mingw-release'
)
$ErrorActionPreference='Stop'
$projectRoot=Split-Path $PSScriptRoot -Parent
$buildDirectory=Join-Path $projectRoot "out/build/$Preset"
$destination=Join-Path $projectRoot "out/NoLimit-$Preset"
if(!(Test-Path "$buildDirectory/NoLimit.exe")) { throw 'Build and test first.' }
New-Item -ItemType Directory -Force $destination | Out-Null
Copy-Item "$buildDirectory/NoLimit.exe","$projectRoot/assets/demo.json","$projectRoot/assets/demo.bmp","$projectRoot/assets/demo.mp4" -Destination $destination
Get-ChildItem $buildDirectory -Filter '*.dll' -File | Where-Object Name -NotMatch 'gtest|gmock' | Copy-Item -Destination $destination
Copy-Item "$projectRoot/README.md" -Destination $destination
$licenses=Join-Path $destination 'licenses'
New-Item -ItemType Directory -Force $licenses | Out-Null
Get-ChildItem "$buildDirectory/vcpkg_installed" -Filter copyright -Recurse -File | ForEach-Object {
    Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $licenses ($_.Directory.Name+'.txt'))
}
Get-ChildItem "$buildDirectory/vcpkg_installed" -Filter ThirdPartyNotices.txt -Recurse -File | Copy-Item -Destination $licenses
if($Preset -like 'mingw-*') {
    $compilerRoot=$env:MINGW_ROOT
    if(!$compilerRoot) { $compilerRoot='D:\Other\MSYS2\mingw64' }
    Copy-Item "$compilerRoot/share/licenses/gcc-libs/*","$compilerRoot/share/licenses/winpthreads/*" -Destination $licenses -ErrorAction Stop
}
Compress-Archive -Path "$destination/*" -DestinationPath "$destination.zip" -Force
Write-Host "Portable executable: $destination/NoLimit.exe"
