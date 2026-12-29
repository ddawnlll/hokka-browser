# ============================================================================
# tools/install-v8.ps1 — Pinned prebuilt rusty_v8 installer & verifier (Windows)
# ============================================================================
#
# WHY
#   Hokka pins an exact prebuilt V8 archive release (toolchain/v8-version.txt,
#   matching `v8 = "=136.0.0"` in src/services/javascript/v8_host/Cargo.toml) and verifies every
#   downloaded archive against toolchain/SHA256SUMS. This is the Windows
#   counterpart of tools/install-v8.sh [M:Y4] [M:M3] [M:0.5.2§3.3].
#
# WHAT
#   1. Rejects V8_FROM_SOURCE=1/true/yes so builds never compile V8 from source.
#   2. Honours $env:HOKKA_V8_PREBUILT_LIB when set (verifies file exists;
#      skips rusty_v8 download so callers can skip Cargo).
#   3. Honours $env:HOKKA_V8_ARCHIVE_OVERRIDE when set (skips download, prints
#      its resolved absolute path on stdout).
#   4. Downloads and SHA-256 verifies rusty_v8_release_x86_64-pc-windows-msvc.lib.gz
#      (consumed directly by v8 build.rs via $env:RUSTY_V8_ARCHIVE).
#   5. Prints ONLY the absolute path for RUSTY_V8_ARCHIVE on stdout; every
#      diagnostic goes to stderr so callers can capture stdout cleanly.
#
# MONOGRAPH   [M:Y4] [M:M3] [M:0.5.2§3.3]
# ============================================================================

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$RootDir = Split-Path -Parent $PSScriptRoot
$PinFile = Join-Path $RootDir 'toolchain/v8-version.txt'
$SumFile = Join-Path $RootDir 'toolchain/SHA256SUMS'
$Target  = 'x86_64-pc-windows-msvc'

# Diagnostics go to stderr so stdout stays the resolved path only.
function Write-Diag([string]$Message) {
    [Console]::Error.WriteLine($Message)
}

function Fail([string]$Message) {
    Write-Diag "error: $Message"
    exit 1
}

# Verify SHA-256 digest of a file against expected hex digest.
function Test-FileSha256([string]$Path, [string]$Expected) {
    $actual = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actual -ne $Expected.ToLowerInvariant()) {
        Write-Diag "error: SHA-256 mismatch for $(Split-Path -Leaf $Path)"
        Write-Diag "  expected: $Expected"
        Write-Diag "  actual:   $actual"
        return $false
    }
    return $true
}

# Never allow V8_FROM_SOURCE builds when resolving the pinned prebuilt archive.
if (-not [string]::IsNullOrWhiteSpace($env:V8_FROM_SOURCE)) {
    $v = $env:V8_FROM_SOURCE.Trim().ToLowerInvariant()
    if ($v -eq '1' -or $v -eq 'true' -or $v -eq 'yes') {
        Fail 'V8_FROM_SOURCE must not be set (Hokka uses pinned prebuilt V8)'
    }
}

if (-not [string]::IsNullOrWhiteSpace($env:HOKKA_V8_PREBUILT_LIB)) {
    $prebuilt = $env:HOKKA_V8_PREBUILT_LIB
    if (-not (Test-Path -LiteralPath $prebuilt -PathType Leaf)) {
        Fail "HOKKA_V8_PREBUILT_LIB does not point to a file: $prebuilt"
    }
    $prebuiltAbs = (Resolve-Path -LiteralPath $prebuilt).Path
    Write-Diag "Using prebuilt hokka_v8 library: $prebuiltAbs (skipping rusty_v8 download)"
    exit 0
}

if (-not [string]::IsNullOrWhiteSpace($env:HOKKA_V8_ARCHIVE_OVERRIDE)) {
    $override = $env:HOKKA_V8_ARCHIVE_OVERRIDE
    if (-not (Test-Path -LiteralPath $override -PathType Leaf)) {
        Fail "HOKKA_V8_ARCHIVE_OVERRIDE does not point to a file: $override"
    }
    $overrideAbs = (Resolve-Path -LiteralPath $override).Path
    Write-Diag "Using HOKKA_V8_ARCHIVE_OVERRIDE: $overrideAbs"
    Write-Output $overrideAbs
    exit 0
}

if (-not (Test-Path -LiteralPath $PinFile -PathType Leaf)) {
    Fail "missing V8 pin file: $PinFile"
}

$Version = ((Get-Content -LiteralPath $PinFile -Raw) -replace '\s', '')
if ([string]::IsNullOrEmpty($Version)) {
    Fail "empty V8 pin file: $PinFile"
}

$Archive      = "rusty_v8_release_${Target}.lib.gz"
$InstallRoot  = Join-Path $RootDir ".toolchain/v8-$Version"
$ArchivePath  = Join-Path $InstallRoot $Archive
$DownloadDir  = Join-Path $RootDir '.toolchain/downloads'
$DownloadPath = Join-Path $DownloadDir $Archive

$sumMatch = Select-String -LiteralPath $SumFile -Pattern "\s$([regex]::Escape($Archive))\s*$" |
    Select-Object -First 1
if ($null -eq $sumMatch) {
    Fail "no SHA-256 entry for $Archive in $SumFile"
}
$ExpectedHash = ($sumMatch.Line -split '\s+' | Select-Object -First 1)
if ([string]::IsNullOrEmpty($ExpectedHash)) {
    Fail "invalid SHA-256 entry for $Archive in $SumFile"
}

if (Test-Path -LiteralPath $ArchivePath -PathType Leaf) {
    if (-not (Test-FileSha256 $ArchivePath $ExpectedHash)) {
        Remove-Item -LiteralPath $ArchivePath -Force
    }
}

if (-not (Test-Path -LiteralPath $ArchivePath -PathType Leaf)) {
    New-Item -ItemType Directory -Force -Path $DownloadDir, $InstallRoot | Out-Null

    if (Test-Path -LiteralPath $DownloadPath -PathType Leaf) {
        if (-not (Test-FileSha256 $DownloadPath $ExpectedHash)) {
            Remove-Item -LiteralPath $DownloadPath -Force
        }
    }

    if (-not (Test-Path -LiteralPath $DownloadPath -PathType Leaf)) {
        $Url = "https://github.com/denoland/rusty_v8/releases/download/$Version/$Archive"
        Write-Diag "Downloading $Url ..."
        try {
            Invoke-WebRequest -Uri $Url -OutFile $DownloadPath -UseBasicParsing
        } catch {
            Remove-Item -LiteralPath $DownloadPath -Force -ErrorAction SilentlyContinue
            Fail "download failed: $Url ($($_.Exception.Message))"
        }
        if (-not (Test-FileSha256 $DownloadPath $ExpectedHash)) {
            Remove-Item -LiteralPath $DownloadPath -Force
            exit 1
        }
    }

    Copy-Item -LiteralPath $DownloadPath -Destination $ArchivePath -Force
}

$Resolved = (Resolve-Path -LiteralPath $ArchivePath).Path
Write-Diag "Verified prebuilt V8 archive: $Resolved"
Write-Output $Resolved
