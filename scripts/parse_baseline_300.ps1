<#
.SYNOPSIS
    解析 eval_ours_300.log，按 20261227 冻结版同一套剔除规则出我方样本摘要，并对照 GMP 基线。

.DESCRIPTION
    剔除规则（沿用 eval_ours.ps1）：
      - 轮 cpu_frac < 0.97 → 整轮样本剔除（reject_round）；
      - 样本 smin > 1.20×Sref，或 smean/max(smin,1e-9) > 1.10 → 剔除（reject_sentinel）；
      - Sref = GMP 基线 23 项 median_sentinel_ns 的中位数。
    达标判据：accepted >= 300；不足则标“样本不足”，不得写成达标。
    输出：benchmarks/results/gmp_baseline_300/ours_300_summary.csv

.PARAMETER RepoRoot
    仓库根目录，默认脚本上级目录。

.PARAMETER Log
    评测器日志；默认结果目录 eval_ours_300.log。

.PARAMETER BaselineCsv
    GMP 基线目标 CSV；默认 repo 内 benchmarks/results/gmp_baseline/gmp_baseline_target.csv。
#>
param(
    [string]$RepoRoot,
    [string]$Log,
    [string]$BaselineCsv
)

$ErrorActionPreference = 'Stop'
if (-not $RepoRoot) { $RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path }
if (-not $Log) { $Log = Join-Path $RepoRoot 'benchmarks\results\gmp_baseline_300\eval_ours_300.log' }
if (-not $BaselineCsv) { $BaselineCsv = Join-Path $RepoRoot 'benchmarks\results\gmp_baseline\gmp_baseline_target.csv' }
$outCsv = Join-Path (Split-Path -Parent $Log) 'ours_300_summary.csv'

function Median([double[]]$v) {
    if ($v.Count -eq 0) { return [double]::NaN }
    $a = $v | Sort-Object
    $m = [int][math]::Floor($a.Count / 2)
    if ($a.Count % 2 -eq 1) { return [double]$a[$m] }
    return ([double]$a[$m - 1] + [double]$a[$m]) / 2.0
}

$base = Import-Csv -LiteralPath $BaselineCsv
$Sref = Median ([double[]]($base | ForEach-Object { [double]$_.median_sentinel_ns }))
$gmpMed = @{}
foreach ($b in $base) { $gmpMed[$b.item] = [double]$b.median_us }

$roundCf = @{}
$rows = New-Object System.Collections.Generic.List[object]
$allLines = Get-Content -LiteralPath $Log -Encoding UTF8
# 第一轮：先收齐每轮 cpu_frac（日志里 ROUND 行在该轮样本之后，必须先建表再解析样本）
foreach ($ln in $allLines) {
    if ($ln -match '^ROUND\|(\d+)\|wall_us=([\d.]+)\|cpu_frac=([-\d.]+)') {
        $roundCf[[int]$Matches[1]] = [double]$Matches[3]
    }
}
# 第二轮：解析样本
foreach ($ln in $allLines) {
    if ($ln -match '^SAMPLE\|(\d+)\|([^|]+)\|([\d.]+)\|([\d.]+)\|([\d.]+)\|([\d.]+)') {
        $r = [int]$Matches[1]
        $cf = if ($roundCf.ContainsKey($r)) { $roundCf[$r] } else { 1.0 }
        $smin = [double]$Matches[4]; $smean = [double]$Matches[5]
        $badRound = ($cf -lt 0.97)
        $badS = (($smin -gt (1.20 * $Sref)) -or (($smean / [math]::Max($smin, 1e-9)) -gt 1.10))
        $rows.Add([pscustomobject]@{
            round = $r; item = $Matches[2]; us = [double]$Matches[3]
            sns = $smin; smean = $smean; cf = $cf
            badRound = $badRound; badS = $badS
        })
    }
}

$items = $rows | Select-Object -ExpandProperty item -Unique | Sort-Object
$out = New-Object System.Collections.Generic.List[object]
foreach ($it in $items) {
    $all = @($rows | Where-Object { $_.item -eq $it })
    $roundPass = @($all | Where-Object { -not $_.badRound })
    $acc = @($all | Where-Object { -not $_.badRound -and -not $_.badS })
    $rejR = @($all | Where-Object { $_.badRound }).Count
    $rejS = @($all | Where-Object { -not $_.badRound -and $_.badS }).Count
    $rawMed = Median ([double[]]($all | ForEach-Object { $_.us }))
    $rpMed = if ($roundPass.Count) { Median ([double[]]($roundPass | ForEach-Object { $_.us })) } else { [double]::NaN }
    $frozenMed = if ($acc.Count) { Median ([double[]]($acc | ForEach-Object { $_.us })) } else { [double]::NaN }
    $bMed = if ($gmpMed.ContainsKey($it)) { $gmpMed[$it] } else { [double]::NaN }
    $ratioRaw = if ($rawMed -gt 0 -and $bMed -gt 0) { $rawMed / $bMed } else { [double]::NaN }
    $status = if ($acc.Count -ge 300) { '达标(>=300)' } else { '样本不足(冻结规则)' }
    $out.Add([pscustomobject]@{
        item = $it
        n_total = $all.Count
        n_round_pass = $roundPass.Count
        n_accepted_frozen = $acc.Count
        reject_round = $rejR
        reject_sentinel = $rejS
        raw_median_us = [math]::Round($rawMed, 6)
        roundpass_median_us = if ([double]::IsNaN($rpMed)) { '' } else { [math]::Round($rpMed, 6) }
        frozen_median_us = if ([double]::IsNaN($frozenMed)) { '' } else { [math]::Round($frozenMed, 6) }
        gmp_median_us = [math]::Round($bMed, 6)
        ratio_raw_vs_gmp = if ([double]::IsNaN($ratioRaw)) { '' } else { [math]::Round($ratioRaw, 4) }
        status = $status
    })
}

$out | Export-Csv -LiteralPath $outCsv -NoTypeInformation -Encoding UTF8
Write-Host "Sref(median sentinel ns)=$Sref"
Write-Host "samples_total=$($rows.Count) items=$($out.Count) summary=$outCsv"
$out | Format-Table -AutoSize
