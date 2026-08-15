@echo off
chcp 65001 >nul 2>&1
setlocal
call "D:\VisualStudio\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
set "PATH=D:\VisualStudio\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%PATH%"
set "CMAKE_PREFIX_PATH=C:\Qt\6.12.0\msvc2022_64"
set "BUILD=D:\code\Trae\提示词生成工具\prompt-tool-qt\build-verify"

echo === BUILD ===
cmake --build "%BUILD%" --target PromptGenTool -j 2>&1
if errorlevel 1 (
  echo BUILD_FAILED
  exit /b 1
)
echo BUILD_OK
