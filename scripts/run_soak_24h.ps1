<#
.SYNOPSIS
    24h soak 长压的启动 / 状态 / 停止 / 看日志（单线程绑核，确定性种子）。

.DESCRIPTION
    编译 tests/soak_24h.cpp（C++11，不依赖 GMP）到纯 ASCII 目录后后台启动；
    PID、开始时间、可执行文件哈希、被测头文件 SHA256 记到日志同目录的
    .pid / .start / .meta 文件。
    注意：本脚本只负责启动与看护；是否通过以日志中出现 SOAK_END 且 fail=0 为准。
    未看到 SOAK_END 之前，任务状态只能记为“进行中”，不得写成已完成。

.PARAMETER Action
    start | status | stop | logs，默认 status。

.PARAMETER RepoRoot
    仓库根目录（含 myriad.h、tests/soak_24h.cpp）。默认取脚本上级目录。

.PARAMETER Hours
    预期运行小时数，默认 24。

.PARAMETER Log
    日志路径；默认写到本脚本约定的审计目录 soak_24h_20261227.log。

.PARAMETER Core
    绑定逻辑核编号，默认 14（E-core，避开 2/6 性能子线）。

.PARAMETER Seed
    确定性种子（十六进制），默认 0x9e3779b97f4a7c15。

.PARAMETER ProgressSec
    进度行间隔秒数，默认 30。

.PARAMETER Zig
    zig 可执行文件路径；缺省用 PATH 上的 zig，再缺省用本机预装路径。

.PARAMETER Exe
    直接指定可执行文件；缺省在 ASCII 构建目录内编译生成。

.EXAMPLE
    pwsh scripts/run_soak_24h.ps1 -Action start
    pwsh scripts/run_soak_24h.ps1 -Action status
    pwsh scripts/run_soak_24h.ps1 -Action stop
#>
param(
    [ValidateSet('start', 'status', 'stop', 'logs')]
    [string]$Action = 'status',
    [string]$RepoRoot,
    [double]$Hours = 24,
    [string]$Log,
    [int]$Core = 14,
    [string]$Seed = '0x9e3779b97f4a7c15',
    [double]$ProgressSec = 30,
    [string]$Zig,
    [string]$Exe
)

$ErrorActionPreference = 'Stop'

if (-not $RepoRoot) {
    $RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
}
$src = Join-Path $RepoRoot 'tests\soak_24h.cpp'
$header = Join-Path $RepoRoot 'myriad.h'

if (-not $Log) {
    $Log = 'D:\dsh-data\项目\大数库内核与通用化\回复\审计与性能修复_20261227\soak_24h_20261227.log'
}
$logDir = Split-Path -Parent $Log
New-Item -ItemType Directory -Force -Path $logDir | Out-Null
$pidFile  = "$Log.pid"
$startFile = "$Log.start"
$metaFile = "$Log.meta"

function Get-Meta {
    if (Test-Path -LiteralPath $metaFile) {
        return Get-Content -LiteralPath $metaFile -Raw -Encoding UTF8 | ConvertFrom-Json
    }
    return $null
}

function Get-SoakProcess($meta) {
    if (-not $meta -or -not $meta.pid) { return $null }
    try { return Get-Process -Id ([int]$meta.pid) -ErrorAction Stop }
    catch { return $null }
}

switch ($Action) {

    'status' {
        $meta = Get-Meta
        $proc = Get-SoakProcess $meta
        if (-not $meta) {
            Write-Host 'SOAK_STATUS=NOT_STARTED (无 .meta 记录)'
            return
        }
        Write-Host "SOAK_STATUS_META pid=$($meta.pid) start=$($meta.start_time) core=$($meta.core) hours=$($meta.hours)"
        Write-Host "header=$($meta.header_path) sha256=$($meta.header_sha256)"
        Write-Host "exe=$($meta.exe_path) sha256=$($meta.exe_sha256)"
        if ($proc) {
            Write-Host "SOAK_STATUS=RUNNING pid=$($proc.Id) cpu=$($proc.CPU)s"
        } else {
            Write-Host 'SOAK_STATUS=EXITED'
        }
        if (Test-Path -LiteralPath $Log) {
            Write-Host '---- 日志尾部 ----'
            Get-Content -LiteralPath $Log -Tail 15 -Encoding UTF8
            $end = Select-String -LiteralPath $Log -Pattern '^.*SOAK_END\b' -Encoding UTF8
            $ab  = Select-String -LiteralPath $Log -Pattern '^.*SOAK_ABORT\b' -Encoding UTF8
            if ($end) { Write-Host "SOAK_END seen: $($end[-1].Line)" }
            if ($ab)  { Write-Host "SOAK_ABORT seen: $($ab[-1].Line)" }
            if (-not $end -and -not $ab -and -not $proc) {
                Write-Host 'WARN: 进程已退出但日志中既无 SOAK_END 也无 SOAK_ABORT，属异常终止。'
            }
        }
    }

    'logs' {
        if (Test-Path -LiteralPath $Log) {
            Get-Content -LiteralPath $Log -Tail 40 -Encoding UTF8
        } else {
            Write-Host "日志不存在: $Log"
        }
    }

    'stop' {
        $meta = Get-Meta
        $proc = Get-SoakProcess $meta
        if (-not $proc) {
            Write-Host 'SOAK_STOP=NOT_RUNNING'
            return
        }
        Stop-Process -Id $proc.Id -Force
        $meta | Add-Member -NotePropertyName stopped_at -NotePropertyValue (Get-Date -Format 'yyyy-MM-dd HH:mm:ss') -Force
        $meta | ConvertTo-Json | Set-Content -LiteralPath $metaFile -Encoding UTF8
        Write-Host "SOAK_STOP=SIGNALLED pid=$($proc.Id)"
    }

    'start' {
        $existing = Get-Meta
        if ($existing -and (Get-SoakProcess $existing)) {
            Write-Host "SOAK_START=SKIP already running pid=$($existing.pid)"
            return
        }

        # 编译产物放纯 ASCII 目录，避免中文路径引发工具链问题。
        $buildDir = 'C:\dsh-work\soak-baseline'
        New-Item -ItemType Directory -Force -Path $buildDir | Out-Null
        Copy-Item -LiteralPath $header -Destination (Join-Path $buildDir 'myriad.h') -Force
        $srcAscii = Join-Path $buildDir 'soak_24h.cpp'
        Copy-Item -LiteralPath $src -Destination $srcAscii -Force
        if (-not $Exe) { $Exe = Join-Path $buildDir 'soak_24h.exe' }

        $needBuild = $true
        if (Test-Path -LiteralPath $Exe) {
            $srcTime = (Get-Item -LiteralPath $src).LastWriteTime
            $exeTime = (Get-Item -LiteralPath $Exe).LastWriteTime
            if ($exeTime -ge $srcTime) { $needBuild = $false }
        }
        if ($needBuild) {
            if (-not $Zig) {
                $cand = 'C:\Users\shaotuan\AppData\Local\Doubao\User Data\sandbox_runtime\bases\443d029cf52a32ab98529bf54f395ce1\python\Lib\site-packages\ziglang\zig.exe'
                if (Test-Path -LiteralPath $cand) { $Zig = $cand }
                else {
                    $g = Get-Command zig -ErrorAction SilentlyContinue
                    if ($g) { $Zig = $g.Source }
                }
            }
            if (-not $Zig -or -not (Test-Path -LiteralPath $Zig)) {
                throw '找不到 zig 编译器，请用 -Zig 指定。'
            }
            $flags = @('c++', '-O2', '-std=c++11', '-mprefer-vector-width=128', '-DMYRIAD_DISABLE_PAR=1',
                       "-I", $buildDir, $srcAscii, '-o', $Exe)
            & $Zig @flags
            if ($LASTEXITCODE -ne 0) { throw "soak 编译失败 rc=$LASTEXITCODE" }
        }

        $headerSha = (Get-FileHash -LiteralPath $header -Algorithm SHA256).Hash
        $exeSha = (Get-FileHash -LiteralPath $Exe -Algorithm SHA256).Hash

        $env:SOAK_HEADER_SHA256 = $headerSha
        $argList = @('--hours', $Hours, '--seed', $Seed, '--progress-sec', $ProgressSec, '--out', $Log)
        $proc = Start-Process -FilePath $Exe -ArgumentList $argList -PassThru -WindowStyle Hidden
        # 绑核：逻辑核 $Core（E-core）。
        $mask = [IntPtr]([int64](1 -shl $Core))
        $proc.ProcessorAffinity = $mask

        $meta = [pscustomobject]@{
            pid            = $proc.Id
            start_time     = (Get-Date -Format 'yyyy-MM-dd HH:mm:ss')
            hours          = $Hours
            core           = $Core
            seed           = $Seed
            exe_path       = $Exe
            exe_sha256     = $exeSha
            header_path    = $header
            header_sha256  = $headerSha
            log_path       = $Log
        }
        Set-Content -LiteralPath $pidFile  -Value $proc.Id -Encoding UTF8
        Set-Content -LiteralPath $startFile -Value $meta.start_time -Encoding UTF8
        $meta | ConvertTo-Json | Set-Content -LiteralPath $metaFile -Encoding UTF8

        Write-Host "SOAK_START=LAUNCHED pid=$($proc.Id) core=$Core log=$Log"
        Write-Host "header_sha256=$headerSha"
        Write-Host '提示：24h 任务本会话不会等待结束；以日志 SOAK_END 且 fail=0 为通过。'
    }
}
