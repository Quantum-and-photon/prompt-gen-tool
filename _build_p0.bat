@echo off
call "D:\VisualStudio\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
set "PATH=D:\VisualStudio\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;D:\VisualStudio\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
set "SRC=d:\code\Trae\��ʾ�����ɹ���\prompt-tool-qt"
set "BUILD=d:\code\Trae\��ʾ�����ɹ���\prompt-tool-qt\build-verify"
if exist "%BUILD%" rmdir /s /q "%BUILD%"
mkdir "%BUILD%" 2>nul
cd /d "%BUILD%"
echo === CONFIGURE ===
cmake "%SRC%" -G "Ninja" -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH="C:\Qt\6.12.0\msvc2022_64" -DCMAKE_MAKE_PROGRAM="D:\VisualStudio\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
if errorlevel 1 (echo CONFIGURE_FAILED & exit /b 1)
echo === BUILD ===
cmake --build . --target PromptGenTool -j
if errorlevel 1 (echo BUILD_FAILED & exit /b 1)
echo BUILD_OK