@echo off
chcp 65001 >nul
if exist "G:\Vs code\Min-GW\mingw64\bin\g++.exe" (
    set "PATH=G:\Vs code\Min-GW\mingw64\bin;%PATH%"
)

echo [1/2] 正在编译主程序 轻录屏.exe ...
windres.exe --codepage=65001 resource.rc -O coff -o resource.o
if errorlevel 1 exit /b 1

g++.exe -std=c++17 -O3 -Os -s -municode -mwindows -static -static-libgcc -static-libstdc++ ^
    main.cpp resource.o -o "轻录屏.exe" ^
    -lgdi32 -lgdiplus -luser32 -lshell32 -lole32 -luuid -ldwmapi -lmfplat -lmfreadwrite -lmfuuid
if errorlevel 1 exit /b 1

echo [2/2] 正在打包图形化安装程序 LiteSnapRec-v2.0.0-Setup.exe ...
if not exist dist mkdir dist
copy /y "轻录屏.exe" "dist\LiteSnapRec.exe" >nul
pushd installer
windres.exe --codepage=65001 installer.rc -O coff -o installer.o
if errorlevel 1 (popd & exit /b 1)

g++.exe -std=c++17 -O3 -Os -s -municode -mwindows -static -static-libgcc -static-libstdc++ ^
    installer.cpp installer.o -o "..\dist\LiteSnapRec-v2.0.0-Setup.exe" ^
    -lgdi32 -lgdiplus -luser32 -lshell32 -lole32 -luuid -ldwmapi -ladvapi32
if errorlevel 1 (popd & exit /b 1)
popd

echo 构建完成！输出文件：轻录屏.exe 及 dist\LiteSnapRec-v2.0.0-Setup.exe
