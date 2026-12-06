# ============================================================================
# scripts/install-goose.ps1 — Pinned Goose compiler installer & version verifier (Windows)
# ============================================================================
#
# WHY
#   Hokka pins an exact Goose compiler release (toolchain/goose-version.txt)
#   and verifies every downloaded archive against toolchain/SHA256SUMS.
#   This is the Windows counterpart of scripts/install-goose.sh so local
#   builds on Windows consume the same pin and the same sums.
#
# WHAT
#   1. Reads the pinned version from toolchain/goose-version.txt.
#   2. Honours $env:GOOSE_BIN_OVERRIDE when set (skips download entirely).
#   3. Downloads and verifies the windows-x64 release zip if goose.exe is
#      not already extracted; a SHA-256 mismatch aborts and deletes the zip.
#   4. Extracts into .toolchain/goose-<VERSION>/ and validates that
#      `goose.exe --version` starts with "goose <VERSION>".
#   5. Prints ONLY the absolute path to the verified goose.exe on stdout;
#      every diagnostic goes to stderr so callers can capture stdout cleanly.
#
# MONOGRAPH   [M:LANG_GATE] [M:0.5.2§11.2]
# ============================================================================

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$RootDir  = Split-Path -Parent $PSScriptRoot
$PinFile  = Join-Path $RootDir 'toolchain/goose-version.txt'
$SumFile  = Join-Path $RootDir 'toolchain/SHA256SUMS'
$Target   = 'windows-x64'

# Diagnostics go to stderr so stdout stays the resolved path only.
function Write-Diag([string]$Message) {
    [Console]::Error.WriteLine($Message)
}

function Fail([string]$Message) {
    Write-Diag "error: $Message"
    exit 1
}

if (-not (Test-Path -LiteralPath $PinFile)) {
    Fail "missing compiler pin file: $PinFile"
}

$Version = ((Get-Content -LiteralPath $PinFile -Raw) -replace '\s', '')
if ([string]::IsNullOrEmpty($Version)) {
    Fail "empty compiler pin file: $PinFile"
}

# Verify a goose binary reports the exact pinned version.
function Assert-GooseVersion([string]$Bin) {
    $prev = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'   # native stderr must not abort the check
    $actual = ((& $Bin --version 2>&1 | Out-String) -split "`r?`n")[0].Trim()
    $ErrorActionPreference = $prev
    if (-not $actual.StartsWith("goose $Version")) {
        Fail "Goose compiler version mismatch: expected 'goose $Version ...', got '$actual' ($Bin)"
    }
}

if (-not [string]::IsNullOrEmpty($env:GOOSE_BIN_OVERRIDE)) {
    $override = $env:GOOSE_BIN_OVERRIDE
    if (-not (Test-Path -LiteralPath $override -PathType Leaf)) {
        Fail "GOOSE_BIN_OVERRIDE does not point to a file: $override"
    }
    $override = (Resolve-Path -LiteralPath $override).Path
    Assert-GooseVersion $override
    Write-Output $override
    exit 0
}

$Archive     = "goose-$Version-$Target.zip"
$InstallRoot = Join-Path $RootDir ".toolchain/goose-$Version"
$DownloadDir = Join-Path $RootDir '.toolchain/downloads'
$ArchivePath = Join-Path $DownloadDir $Archive

# Reuse an already extracted binary; otherwise download, verify, extract.
$GooseExe = $null
if (Test-Path -LiteralPath $InstallRoot) {
    $GooseExe = Get-ChildItem -LiteralPath $InstallRoot -Filter 'goose.exe' -Recurse -File |
        Select-Object -First 1
}

if ($null -eq $GooseExe) {
    New-Item -ItemType Directory -Force -Path $DownloadDir, $InstallRoot | Out-Null

    if (-not (Test-Path -LiteralPath $ArchivePath)) {
        $Url = "https://github.com/aardappel/goose/releases/download/$Version/$Archive"
        Write-Diag "Downloading $Url ..."
        try {
            Invoke-WebRequest -Uri $Url -OutFile $ArchivePath -UseBasicParsing
        } catch {
            Remove-Item -LiteralPath $ArchivePath -Force -ErrorAction SilentlyContinue
            Fail "download failed: $Url ($($_.Exception.Message))"
        }
    }

    $ExpectedHash = (Select-String -LiteralPath $SumFile -Pattern "\s$([regex]::Escape($Archive))\s*$" |
        Select-Object -First 1).Line -split '\s+' | Select-Object -First 1
    if ([string]::IsNullOrEmpty($ExpectedHash)) {
        Fail "no SHA-256 entry for $Archive in $SumFile"
    }

    $ActualHash = (Get-FileHash -LiteralPath $ArchivePath -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($ActualHash -ne $ExpectedHash.ToLowerInvariant()) {
        Write-Diag "error: SHA-256 mismatch for $Archive"
        Write-Diag "  expected: $ExpectedHash"
        Write-Diag "  actual:   $ActualHash"
        Remove-Item -LiteralPath $ArchivePath -Force
        exit 1
    }

    Expand-Archive -LiteralPath $ArchivePath -DestinationPath $InstallRoot -Force

    $GooseExe = Get-ChildItem -LiteralPath $InstallRoot -Filter 'goose.exe' -Recurse -File |
        Select-Object -First 1
    if ($null -eq $GooseExe) {
        Fail "expected goose.exe not found after extraction in $InstallRoot"
    }
}

Assert-GooseVersion $GooseExe.FullName
Write-Output $GooseExe.FullName
