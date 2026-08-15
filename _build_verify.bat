@echo off
setlocal
call "D:\VisualStudio\VC\Auxiliary\Build\vcvars64.bat" >nul
set "CMAKE_PREFIX_PATH=C:\Qt\6.12.0\msvc2022_64"
set "PATH=D:\VisualStudio\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%PATH%"
set "SRC=D:\code\Trae\提示词生成工具\prompt-tool-qt"
set "BUILD=D:\code\Trae\提示词生成工具\prompt-tool-qt\build-verify"

if not exist "%BUILD%" mkdir "%BUILD%"
cd /d "%BUILD%"

echo === CONFIGURE ===
cmake "%SRC%" -G "Ninja" -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH="C:\Qt\6.12.0\msvc2022_64" -DCMAKE_MAKE_PROGRAM="D:\VisualStudio\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
if errorlevel 1 (
  echo CONFIGURE_FAILED
  exit /b 1
)

echo === BUILD ===
cmake --build . --target PromptGenTool -j
if errorlevel 1 (
  echo BUILD_FAILED
  exit /b 1
)

echo BUILD_OK
