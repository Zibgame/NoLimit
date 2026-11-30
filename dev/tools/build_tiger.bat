@echo off
cd /d C:\Users\faniz\Documents\Projects\NoLimit\out\build\mingw-release
echo === Building Tiger Bot ===
D:\Other\MSYS2\mingw64\bin\g++.exe -O3 -DNDEBUG -mwindows -municode ^
  CMakeFiles/NoLimit.dir/src/native/App/Main.cpp.obj ^
  -o NoLimit.exe ^
  -Wl,--out-implib,libNoLimit.dll.a ^
  -Wl,--major-image-version,0,--minor-image-version,0 ^
  libnolimit_app.a libnolimit_renderer.a libnolimit_ui.a ^
  vcpkg_installed/x64-mingw-dynamic/lib/libspdlog.dll.a ^
  libnolimit_capture.a ^
  libnolimit_inference.a vcpkg_installed/x64-mingw-dynamic/lib/libonnxruntime.dll.a ^
  libnolimit_renderer.a ^
  libnolimit_profiling.a ^
  libnolimit_aiming.a ^
  vcpkg_installed/x64-mingw-dynamic/lib/libimgui.a ^
  vcpkg_installed/x64-mingw-dynamic/lib/libfmt.dll.a ^
  -luser32 -lgdi32 -lshell32 -ladvapi32 -lole32 -loleaut32 ^
  -lwindowscodecs -lmfplat -lmfreadwrite -lmfuuid -lpropsys ^
  -ld3d11 -ldcomp -lpsapi -ldxgi -lcrypt32 -ld3dcompiler -ldwmapi -lws2_32 -lbcrypt ^
  -lwinspool -luuid -lcomdlg32 -lkernel32 2>&1
if exist NoLimit.exe (
  for %%I in (NoLimit.exe) do echo LINK OK: %%~zI bytes
  for %%I in (NoLimit.exe) do if %%~zI GTR 100000 (
    echo === Tiger Bot Build Successful! ===
    echo.
    echo Copying web files and deploying...
    xcopy /y/s/q C:\Users\faniz\Documents\Projects\NoLimit\src\web C:\Users\faniz\Documents\Projects\NoLimit\out\build\mingw-release\web\
    echo Done! Copy NoLimit.exe to project root and run.
    exit /b 0
  )
)
echo LINK FAILED - file too small or missing
exit /b 1