<#
.SYNOPSIS
    编译并运行 Myriad 阈值标定程序，输出人读表、CSV 与阈值附近定点观测日志。

.DESCRIPTION
    固定编译选项（与报告一致）：
      g++ -O2 -std=c++11 -mprefer-vector-width=128 -DMYRIAD_DISABLE_PAR=1 -I<repo>
    本脚本不修改 myriad.h；标定结果只写入 benchmarks/results/。
    工具链 / GMP 路径通过参数或环境变量提供，脚本内不固化本机绝对路径。

.PARAMETER RepoRoot
    仓库根目录（含 myriad.h、tools/、config/）。默认取脚本上级目录。

.PARAMETER Gxx
    g++ 可执行文件路径；缺省使用 PATH 上的 g++。

.PARAMETER GmpInclude
    GMP 头文件目录；缺省不加入 GMP include 路径。

.PARAMETER GmpLib
    GMP 静态库路径；缺省不链接 GMP。

.PARAMETER Tag
    结果文件日期/标签后缀，默认当天 YYYYMMDD。

.EXAMPLE
    pwsh scripts/run_calibrate.ps1 -Gxx <g++ 路径> `
        -GmpInclude <gmp 头目录> -GmpLib <gmp 静态库路径>
#>
param(
    [string]$RepoRoot,
    [string]$Gxx,
    [string]$GmpInclude,
    [string]$GmpLib,
    [string]$Tag = (Get-Date -Format "yyyyMMdd")
)

$ErrorActionPreference = "Stop"

if (-not $RepoRoot) {
    $RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
}
$toolsDir = Join-Path $RepoRoot "tools"
$src = Join-Path $toolsDir "calibrate_thresholds.cpp"
$resultsDir = Join-Path $RepoRoot "benchmarks\results"
New-Item -ItemType Directory -Force -Path $resultsDir | Out-Null

# 编译产物放在纯 ASCII 临时目录，避免中文路径引发链接器问题。
$buildDir = Join-Path $env:TEMP "myriad_thresholds_build"
New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
$exe = Join-Path $buildDir "calibrate_thresholds.exe"

if (-not $Gxx) { $Gxx = "g++" }

$cxxFlags = @(
    "-O2", "-std=c++11", "-mprefer-vector-width=128",
    "-DMYRIAD_DISABLE_PAR=1",
    "-I", $RepoRoot
)
if ($GmpInclude) { $cxxFlags += @("-I", $GmpInclude) }

Write-Host "[1/3] Compiling $src"
& $Gxx @cxxFlags $src $(if ($GmpLib) { $GmpLib }) -o $exe
if ($LASTEXITCODE -ne 0) { throw "compile failed (exit $LASTEXITCODE)" }

$logCsv  = Join-Path $resultsDir "thresholds_calibration_$Tag.csv"
$logHuman = Join-Path $resultsDir "thresholds_calibration_$Tag.log"
$logProbe = Join-Path $resultsDir "thresholds_probe_$Tag.log"

Write-Host "[2/3] Running full sweep (csv + human)"
$csv = & $exe --csv 2>&1 | Out-String
[IO.File]::WriteAllText($logCsv, $csv, (New-Object Text.UTF8Encoding($false)))

$human = & $exe 2>&1 | Out-String
[IO.File]::WriteAllText($logHuman, $human, (New-Object Text.UTF8Encoding($false)))

Write-Host "[3/3] Running threshold probe"
$probe = & $exe --probe 2>&1 | Out-String
[IO.File]::WriteAllText($logProbe, $probe, (New-Object Text.UTF8Encoding($false)))

Write-Host "Done. Results in $resultsDir"
