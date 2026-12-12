# ============================================================================
# research/backend-tiers/run-prewarm.ps1 — E20 startup overlap evidence (Windows)
# ============================================================================
#
# WHY
#   Tier 1's runtime, instance, adapter and device do not need the window, so
#   hokka_backend_prewarm() builds them on a worker while Goose, V8 and the
#   first page start [M:HOKKA_BACKEND] [M:TIER1]. This measures what that
#   buys against the serial order (--no-prewarm), on the same build.
#
# WHAT
#   Runs `Hokka.exe [--no-prewarm] --url fixtures/welcome.html --tier-bench`
#   $Runs times per mode, cold (new process each), alternating modes, and
#   writes <Label>/runs.csv and <Label>/summary.txt: p50/p95 of the residual
#   probe_ms and of process start → backend open (backend_ready_since_start).
#
# WHERE
#   developer shell ──runs──▶ this script ──starts──▶ build/Hokka.exe
#
# INVARIANTS
#   - Same build, same fixture, same window size for both modes.
#   - A run whose record is missing is kept as a failure row, never dropped.
#
# MONOGRAPH   [M:HOKKA_BACKEND] [M:TIER1]
# ============================================================================

param(
    [string]$Label = 'prewarm',
    [int]$Runs = 20
)

$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$Exe  = Join-Path $Root 'build\Hokka.exe'
$Fix  = Join-Path $Root 'fixtures\welcome.html'
$Out  = Join-Path $PSScriptRoot $Label
$Tmp  = Join-Path $env:TEMP 'hokka-prewarm'
New-Item -ItemType Directory -Force -Path $Out, $Tmp | Out-Null

# Returns the nearest-rank percentile `q` (0..1) of a numeric list.
function Get-Pct([double[]]$xs, [double]$q) {
    $s = $xs | Sort-Object
    $i = [math]::Ceiling($q * $s.Count) - 1
    return $s[[math]::Max(0, $i)]
}

$rows = @()
for ($i = 1; $i -le $Runs; $i++) {
    foreach ($mode in 'serial', 'prewarm') {
        $prefix = Join-Path $Tmp "$mode-$i"
        $argList = @('--url', "`"$Fix`"", '--tier-bench', "`"$prefix`"")
        if ($mode -eq 'serial') { $argList = @('--no-prewarm') + $argList }
        $p = Start-Process -FilePath $Exe -ArgumentList $argList -PassThru
        $done = $p.WaitForExit(60000)
        if (-not $done) { $p.Kill() }
        $txt = "$prefix.txt"
        $rec = if (Test-Path $txt) { Get-Content $txt -Raw } else { '' }
        $rows += [pscustomobject]@{
            mode = $mode; run = $i; exit = $(if ($done) { $p.ExitCode } else { 'timeout' })
            tier = $(if ($rec -match 'tier=(\S+)') { $matches[1] } else { 'missing' })
            probe_ms = $(if ($rec -match 'probe_ms=([\d.]+)') { [double]$matches[1] } else { -1 })
            ready_ms = $(if ($rec -match 'backend_ready_since_start_ms=([\d.]+)') { [double]$matches[1] } else { -1 })
            detail = $(if ($rec -match 'detail=(.*)') { $matches[1].Trim() } else { '' })
        }
        Remove-Item "$prefix.*" -ErrorAction SilentlyContinue
    }
}
$rows | Export-Csv -Encoding utf8 (Join-Path $Out 'runs.csv')

$sha = (git -C $Root rev-parse --short HEAD) + $(if (git -C $Root status --porcelain -- host windows) { '+dirty' } else { '' })
$sum = @("E20 prewarm $Label  runs/mode=$Runs  head=$sha  $(Get-Date -Format s)")
foreach ($g in ($rows | Group-Object mode)) {
    $pm = [double[]]($g.Group | ForEach-Object { $_.probe_ms })
    $rm = [double[]]($g.Group | ForEach-Object { $_.ready_ms })
    $tiers = ($g.Group | Group-Object tier | ForEach-Object { "$($_.Name)x$($_.Count)" }) -join ','
    $sum += ('{0,-8} tiers={1,-8} probe p50={2,7:N1} p95={3,7:N1} ms   start->backend p50={4,7:N1} p95={5,7:N1} ms' -f `
        $g.Name, $tiers, (Get-Pct $pm 0.5), (Get-Pct $pm 0.95), (Get-Pct $rm 0.5), (Get-Pct $rm 0.95))
}
$sum | Set-Content -Encoding utf8 (Join-Path $Out 'summary.txt')
$sum | Write-Output
