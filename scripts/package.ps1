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
$cmake='D:/NoLimit-tools/cmake-3.31.8-windows-x86_64/bin/cmake.exe'
if(Get-Command cmake -ErrorAction SilentlyContinue) { $cmake='cmake' }
& $cmake "-DBINARY_DIR=$buildDirectory" "-DROOT_DIR=$destination" "-DSOURCE_DIR=$projectRoot" -P "$projectRoot/dev/cmake/PublishRoot.cmake"
if($LASTEXITCODE) { throw 'Runtime deployment failed.' }
Copy-Item "$projectRoot/README.md","$projectRoot/LICENSE" -Destination $destination
Copy-Item "$projectRoot/src/third_party/aimbuddy/README.md" -Destination (Join-Path $destination "AimBuddy-NOTICE.md")
if(Test-Path "$projectRoot/models/fortnite.onnx") {
    New-Item -ItemType Directory -Force "$destination/models" | Out-Null
    Copy-Item "$projectRoot/models/*.onnx","$projectRoot/models/catalog.json","$projectRoot/models/README.md" -Destination "$destination/models"
}
$licenses=Join-Path $destination 'licenses'
New-Item -ItemType Directory -Force $licenses | Out-Null
Get-ChildItem "$buildDirectory/vcpkg_installed" -Filter copyright -Recurse -File | ForEach-Object {
    Copy-Item -LiteralPath $_.FullName -Destination (Join-Path $licenses ($_.Directory.Name+'.txt'))
}
Get-ChildItem "$buildDirectory/vcpkg_installed" -Filter ThirdPartyNotices.txt -Recurse -File | Copy-Item -Destination $licenses
Get-ChildItem "$buildDirectory/vcpkg_installed" -Filter DirectML-LICENSE.txt -Recurse -File | Copy-Item -Destination $licenses
if($Preset -like 'mingw-*') {
    $compilerRoot=$env:MINGW_ROOT
    if(!$compilerRoot) { $compilerRoot='D:\Other\MSYS2\mingw64' }
    Copy-Item "$compilerRoot/share/licenses/gcc-libs/*","$compilerRoot/share/licenses/winpthreads/*" -Destination $licenses -ErrorAction Stop
}
$archiveItems=@("$destination/LICENSE","$destination/AimBuddy-NOTICE.md","$destination/NoLimit.exe","$destination/README.md","$destination/licenses","$destination/runtime")
if(Test-Path "$destination/models/fortnite.onnx") { $archiveItems+="$destination/models" }
Compress-Archive -Path $archiveItems -DestinationPath "$destination.zip" -Force
Write-Host "Portable executable: $destination/NoLimit.exe"
