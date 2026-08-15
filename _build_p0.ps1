# PromptGenTool 构建脚本 — 使用 VsDevShell 设置 MSVC 环境
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8

# 设置 CMake + Ninja 路径
$env:PATH = 'D:\VisualStudio\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;D:\VisualStudio\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;' + $env:PATH

# 使用 VsDevShell 设置 MSVC 编译器环境
& 'D:\VisualStudio\Common7\Tools\Launch-VsDevShell.ps1' -Arch amd64 -HostArch amd64 -SkipAutomaticLocation 2>&1 | Out-Null

# 验证 cl.exe
if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    Write-Host "ERROR: cl.exe not found after VsDevShell" -ForegroundColor Red
    exit 1
}

$src = 'd:\code\Trae\提示词生成工具\prompt-tool-qt'
$build = "$src\build-verify"

# 清理重建
if (Test-Path $build) { Remove-Item -Recurse -Force $build }
New-Item -ItemType Directory -Path $build -Force | Out-Null
Set-Location $build

Write-Host "=== CONFIGURE ===" -ForegroundColor Cyan
& cmake.exe $src -G Ninja -DCMAKE_BUILD_TYPE=Debug '-DCMAKE_PREFIX_PATH=C:\Qt\6.12.0\msvc2022_64' '-DCMAKE_MAKE_PROGRAM=D:\VisualStudio\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe' 2>&1
$configResult = $LASTEXITCODE
if ($configResult -ne 0) { Write-Host "CONFIGURE_FAILED" -ForegroundColor Red; exit 1 }

Write-Host "=== BUILD ===" -ForegroundColor Cyan
& cmake.exe --build . --target PromptGenTool -j 2>&1
$buildResult = $LASTEXITCODE
if ($buildResult -ne 0) { Write-Host "BUILD_FAILED" -ForegroundColor Red; exit 1 }

Write-Host "BUILD_OK" -ForegroundColor Green
