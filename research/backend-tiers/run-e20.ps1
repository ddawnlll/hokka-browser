# ============================================================================
# research/backend-tiers/run-e20.ps1 — E20 startup-probe evidence (Windows)
# ============================================================================
#
# WHY
#   Experiment E20 asks what the hokka_backend.h startup probe costs and
#   whether every missing Tier 1 dependency falls through to the next tier
#   without a crash [M:HOKKA_BACKEND] [M:TIER1]. This script produces the raw
#   per-run records; it decides nothing by itself.
#
# WHAT
#   For each scenario it stages a private copy of build/Hokka.exe, starts it
#   cold (a new process per run) with `--probe-backend <file>`, and records
#   exit code, process wall time and the probe line (tier, probe_ms, reason,
#   per-step detail). Scenarios:
#     auto, force-gpu, force-cpu, force-gl   — wgpu_native.dll next to the exe
#     dll-removed      — no DLL next to the exe
#     dll-corrupt      — 64 KiB of random bytes named wgpu_native.dll
#     dll-truncated    — the first 64 KiB of the real DLL: a valid PE header
#                        on a broken image; must not raise a modal loader box
#     dll-planted-cwd  — no DLL next to the exe, a valid one in the working
#                        directory; it must NOT be loaded (reason error 126)
#     no-vulkan        — VK_LOADER_DRIVERS_DISABLE=* hides every Vulkan driver,
#                        so Tier 1 must fall through to D3D12 without a crash
#   Writes <Out>/runs.csv and <Out>/summary.txt (p50/p95, nearest rank).
#
# WHERE
#   developer shell ──runs──▶ this script ──starts──▶ build/Hokka.exe
#   evidence lives next to it under research/backend-tiers/<label>/
#
# INVARIANTS
#   - "Cold" means a fresh process; the OS file cache stays warm (not flushed).
#   - The build directory is never modified; every scenario has its own stage.
#   - Exit 0 = a tier opened, 2 = none did; anything else (or "timeout") is a
#     crash or a blocked run.
#
# MONOGRAPH   [M:HOKKA_BACKEND] [M:TIER1] [M:TIER3]
# ============================================================================

param(
    [string]$Label = 'e20',
    [int]$Runs = 20
)

$ErrorActionPreference = 'Stop'
$Root  = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$Build = Join-Path $Root 'build'
$Out   = Join-Path $PSScriptRoot $Label
$Stage = Join-Path $env:TEMP "hokka-e20-stage"
New-Item -ItemType Directory -Force -Path $Out | Out-Null
if (Test-Path $Stage) { Remove-Item -Recurse -Force $Stage }

# Returns the nearest-rank percentile `q` (0..1) of a numeric list.
function Get-Pct([double[]]$xs, [double]$q) {
    $s = $xs | Sort-Object
    $i = [math]::Ceiling($q * $s.Count) - 1
    return $s[[math]::Max(0, $i)]
}

# Stages Hokka.exe into a fresh dir; $dll = 'ok' | 'none' | 'corrupt'.
function New-Stage([string]$name, [string]$dll) {
    $d = Join-Path $Stage $name
    New-Item -ItemType Directory -Force -Path $d | Out-Null
    Copy-Item (Join-Path $Build 'Hokka.exe') $d
    if ($dll -eq 'ok') { Copy-Item (Join-Path $Build 'wgpu_native.dll') $d }
    if ($dll -eq 'truncated') {
        $all = [IO.File]::ReadAllBytes((Join-Path $Build 'wgpu_native.dll'))
        [IO.File]::WriteAllBytes((Join-Path $d 'wgpu_native.dll'), $all[0..65535])
    }
    if ($dll -eq 'corrupt') {
        $bytes = New-Object byte[] 65536
        (New-Object System.Random 20).NextBytes($bytes)
        [IO.File]::WriteAllBytes((Join-Path $d 'wgpu_native.dll'), $bytes)
    }
    return $d
}

$scenarios = @(
    @{ name = 'auto';            dll = 'ok';   args = @();                  cwdDll = $false },
    @{ name = 'force-gpu';       dll = 'ok';   args = @('--backend','gpu'); cwdDll = $false },
    @{ name = 'force-cpu';       dll = 'ok';   args = @('--backend','cpu'); cwdDll = $false },
    @{ name = 'force-gl';        dll = 'ok';   args = @('--backend','gl');  cwdDll = $false },
    @{ name = 'dll-removed';     dll = 'none'; args = @();                  cwdDll = $false },
    @{ name = 'dll-corrupt';     dll = 'corrupt'; args = @();               cwdDll = $false },
    @{ name = 'dll-truncated';   dll = 'truncated'; args = @();             cwdDll = $false },
    @{ name = 'dll-planted-cwd'; dll = 'none'; args = @();                  cwdDll = $true  },
    @{ name = 'no-vulkan';       dll = 'ok';   args = @();                  cwdDll = $false; vkOff = $true }
)

$rows = @()
foreach ($sc in $scenarios) {
    $dir = New-Stage $sc.name $sc.dll
    $cwd = $dir
    if ($sc.cwdDll) {
        $cwd = Join-Path $Stage "$($sc.name)-cwd"
        New-Item -ItemType Directory -Force -Path $cwd | Out-Null
        Copy-Item (Join-Path $Build 'wgpu_native.dll') $cwd
    }
    if ($sc.vkOff) { $env:VK_LOADER_DRIVERS_DISABLE = '*' }
    for ($i = 1; $i -le $Runs; $i++) {
        $probe = Join-Path $dir "probe-$i.txt"
        $argList = @($sc.args) + @('--probe-backend', "`"$probe`"")
        $sw = [Diagnostics.Stopwatch]::StartNew()
        $p = Start-Process -FilePath (Join-Path $dir 'Hokka.exe') -ArgumentList $argList `
             -WorkingDirectory $cwd -PassThru
        # A run that does not exit in 15 s is blocked (e.g. a modal loader
        # box); it is killed and recorded as exit "timeout", never as a pass.
        $done = $p.WaitForExit(15000)
        $sw.Stop()
        if (-not $done) { $p.Kill(); $p.WaitForExit() }
        $line = if (Test-Path $probe) { (Get-Content $probe -Raw).Trim() } else { '' }
        $tier = if ($line -match 'tier=(\S+)') { $matches[1] } else { 'missing' }
        $pms  = if ($line -match 'probe_ms=([\d.]+)') { [double]$matches[1] } else { -1 }
        $rows += [pscustomobject]@{
            scenario = $sc.name; run = $i; exit = $(if ($done) { $p.ExitCode } else { 'timeout' }); tier = $tier
            probe_ms = $pms; process_ms = [math]::Round($sw.Elapsed.TotalMilliseconds, 1)
            line = $line
        }
    }
    Remove-Item env:VK_LOADER_DRIVERS_DISABLE -ErrorAction SilentlyContinue
}

$rows | Export-Csv -Encoding utf8 (Join-Path $Out 'runs.csv')

$sha = (git -C $Root rev-parse --short HEAD) + $(if (git -C $Root status --porcelain -- host windows) { '+dirty' } else { '' })
$sum = @("E20 $Label  runs/scenario=$Runs  head=$sha  $(Get-Date -Format s)")
foreach ($g in ($rows | Group-Object scenario)) {
    $pm = [double[]]($g.Group | ForEach-Object { $_.probe_ms })
    $wm = [double[]]($g.Group | ForEach-Object { $_.process_ms })
    $tiers = ($g.Group | Group-Object tier | ForEach-Object { "$($_.Name)x$($_.Count)" }) -join ','
    $exits = ($g.Group | Group-Object exit | ForEach-Object { "$($_.Name)x$($_.Count)" }) -join ','
    $sum += ('{0,-16} tiers={1,-10} exits={2,-6} probe p50={3,8:N1} p95={4,8:N1} ms  process p50={5,8:N1} p95={6,8:N1} ms' -f `
        $g.Name, $tiers, $exits, (Get-Pct $pm 0.5), (Get-Pct $pm 0.95), (Get-Pct $wm 0.5), (Get-Pct $wm 0.95))
    $sum += "                 reason: " + (($g.Group | Select-Object -First 1).line -replace '^.*reason=', '')
}
$sum | Set-Content -Encoding utf8 (Join-Path $Out 'summary.txt')
$sum | Write-Output
