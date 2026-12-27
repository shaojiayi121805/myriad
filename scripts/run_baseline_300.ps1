<#
.SYNOPSIS
    重跑“我方 vs GMP”23 项目标基线：每轮每项一个 native 样本，目标每项 ≥300 样本。

.DESCRIPTION
    评测器 benchmarks/eval_ours_300.cpp 只计我方库 native 列；GMP(mpz_t) 仅做正确性校验。
    本脚本负责：编译（如需）→ 绑核后台启动 → 记录 PID/开始时间/日志路径。
    样本是否达标以解析后“每项实际接受样本数”为准；<300 不得写成达标。

.PARAMETER Action
    start | status | stop | logs。

.PARAMETER RepoRoot
    仓库根目录，默认脚本上级目录。

.PARAMETER Rounds
    计划轮数（每轮每项 1 个样本），默认 300。

.PARAMETER Core
    绑定逻辑核，默认 12。

.PARAMETER Tag
    日志标签，默认 ours300。

.PARAMETER OutDir
    结果目录，默认 benchmarks/results/gmp_baseline_300。

.PARAMETER Gxx
    C++ 编译器（默认 WinLibs g++；不要换成 zig——zig -O2 会把哨兵计时循环优化掉，
    smin≈0，哨兵过滤失效，探针实测 0.90ns 才与冻结基线一致）。

.EXAMPLE
    pwsh scripts/run_baseline_300.ps1 -Action start -Rounds 300
#>
param(
    [ValidateSet('start', 'status', 'stop', 'logs')]
    [string]$Action = 'status',
    [string]$RepoRoot,
    [long]$Rounds = 300,
    [int]$Core = 12,
    [string]$Tag = 'ours300',
    [string]$OutDir,
    [string]$Gxx
)

$ErrorActionPreference = 'Stop'

if (-not $RepoRoot) {
    $RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
}
if (-not $OutDir) {
    $OutDir = Join-Path $RepoRoot 'benchmarks\results\gmp_baseline_300'
}
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$logFile  = Join-Path $OutDir 'eval_ours_300.log'
$errFile  = Join-Path $OutDir 'eval_ours_300.err.log'
$pidFile  = Join-Path $OutDir 'eval_ours_300.pid'
$metaFile = Join-Path $OutDir 'eval_ours_300.meta'

function Get-Meta {
    if (Test-Path -LiteralPath $metaFile) {
        return Get-Content -LiteralPath $metaFile -Raw -Encoding UTF8 | ConvertFrom-Json
    }
    return $null
}
function Get-RunProcess($meta) {
    if (-not $meta -or -not $meta.pid) { return $null }
    try { return Get-Process -Id ([int]$meta.pid) -ErrorAction Stop } catch { return $null }
}

switch ($Action) {

    'status' {
        $meta = Get-Meta
        $proc = Get-RunProcess $meta
        if (-not $meta) { Write-Host 'BASELINE_STATUS=NOT_STARTED'; return }
        Write-Host "BASELINE_META pid=$($meta.pid) start=$($meta.start_time) rounds=$($meta.rounds) core=$($meta.core)"
        if ($proc) { Write-Host "BASELINE_STATUS=RUNNING pid=$($proc.Id) cpu=$($proc.CPU)s" }
        else { Write-Host 'BASELINE_STATUS=EXITED' }
        if (Test-Path -LiteralPath $logFile) {
            $nS = (Select-String -LiteralPath $logFile -Pattern '^SAMPLE\|' -Encoding UTF8).Count
            $nR = (Select-String -LiteralPath $logFile -Pattern '^ROUND\|' -Encoding UTF8).Count
            $end = Select-String -LiteralPath $logFile -Pattern '^END\|' -Encoding UTF8
            Write-Host "samples=$nS rounds_done=$nR"
            if ($end) { Write-Host "END: $($end[-1].Line)" }
            Get-Content -LiteralPath $logFile -Tail 8 -Encoding UTF8
        }
    }

    'logs' {
        if (Test-Path -LiteralPath $logFile) { Get-Content -LiteralPath $logFile -Tail 40 -Encoding UTF8 }
        else { Write-Host "日志不存在: $logFile" }
    }

    'stop' {
        $meta = Get-Meta
        $proc = Get-RunProcess $meta
        if (-not $proc) { Write-Host 'BASELINE_STOP=NOT_RUNNING'; return }
        Stop-Process -Id $proc.Id -Force
        $meta | Add-Member -NotePropertyName stopped_at -NotePropertyValue (Get-Date -Format 'yyyy-MM-dd HH:mm:ss') -Force
        $meta | ConvertTo-Json | Set-Content -LiteralPath $metaFile -Encoding UTF8
        Write-Host "BASELINE_STOP=SIGNALLED pid=$($proc.Id)"
    }

    'start' {
        $existing = Get-Meta
        if ($existing -and (Get-RunProcess $existing)) {
            Write-Host "BASELINE_START=SKIP already running pid=$($existing.pid)"
            return
        }

        $buildDir = 'C:\dsh-work\soak-baseline'
        New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
        Copy-Item -LiteralPath (Join-Path $RepoRoot 'myriad.h') -Destination (Join-Path $buildDir 'myriad.h') -Force
        Copy-Item -LiteralPath (Join-Path $RepoRoot 'benchmarks\sentinel.h') -Destination (Join-Path $buildDir 'sentinel.h') -Force
        $srcAscii = Join-Path $buildDir 'eval_ours_300.cpp'
        Copy-Item -LiteralPath (Join-Path $RepoRoot 'benchmarks\eval_ours_300.cpp') -Destination $srcAscii -Force
        $exe = Join-Path $buildDir 'eval_ours_300.exe'

        $needBuild = $true
        if (Test-Path -LiteralPath $exe) {
            if ((Get-Item -LiteralPath $exe).LastWriteTime -ge (Get-Item -LiteralPath $srcAscii).LastWriteTime) { $needBuild = $false }
        }
        if (-not $Gxx) {
            $cand = 'C:\Users\shaotuan\AppData\Local\Microsoft\WinGet\Packages\BrechtSanders.WinLibs.POSIX.UCRT_Microsoft.Winget.Source_8wekyb3d8bbwe\mingw64\bin\g++.exe'
            if (Test-Path -LiteralPath $cand) { $Gxx = $cand }
            else {
                $g = Get-Command g++ -ErrorAction SilentlyContinue
                if ($g) { $Gxx = $g.Source } else { throw '找不到 g++ 编译器（哨兵计时需 g++，不要用 zig）。' }
            }
        }
        if ($needBuild) {
            $gmpInc = 'D:\libs\gmp_tuned\include'
            $gmpLib = 'D:\libs\gmp_tuned\lib\libgmp.a'
            $gxxArgs = @('-O2', '-std=c++11', '-static', '-mprefer-vector-width=128', '-DMYRIAD_DISABLE_PAR=1',
                         '-I', $buildDir, '-I', $gmpInc, $srcAscii, $gmpLib, '-o', $exe)
            & $Gxx @gxxArgs
            if ($LASTEXITCODE -ne 0) { throw "基线评测器编译失败 rc=$LASTEXITCODE" }
        }
        $gxxVer = (& $Gxx --version | Select-Object -First 1)

        $env:GJ_CORE = "$Core"
        $env:GJ_ROUNDS = "$Rounds"
        $env:GJ_TAG = $Tag
        $proc = Start-Process -FilePath $exe -RedirectStandardOutput $logFile -RedirectStandardError $errFile `
            -PassThru -WindowStyle Hidden
        $proc.ProcessorAffinity = [IntPtr]([int64](1 -shl $Core))

        $meta = [pscustomobject]@{
            pid        = $proc.Id
            start_time = (Get-Date -Format 'yyyy-MM-dd HH:mm:ss')
            rounds     = $Rounds
            core       = $Core
            tag        = $Tag
            compiler   = $Gxx
            compiler_version = $gxxVer
            exe_path   = $exe
            log_path   = $logFile
            err_path   = $errFile
        }
        Set-Content -LiteralPath $pidFile -Value $proc.Id -Encoding UTF8
        $meta | ConvertTo-Json | Set-Content -LiteralPath $metaFile -Encoding UTF8
        Write-Host "BASELINE_START=LAUNCHED pid=$($proc.Id) core=$Core rounds=$Rounds log=$logFile"
    }
}
