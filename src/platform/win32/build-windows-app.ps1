# ============================================================================
# src/platform/win32/build-windows-app.ps1 — Build, smoke-test & package Hokka.exe (x64)
# ============================================================================
#
# WHY
#   Builds the native Windows application on MSVC x64 using pinned Goose
#   v2026.5 + in-repo wgpu-native 418b61e8 (DX12) + Direct2D/DirectWrite + integrated
#   V8 staticlib, verifies it via --smoke-check, and produces a release ZIP +
#   SHA-256 checksum [M:I9] [M:0.5.2§10b] [M:HOKKA_BACKEND] [M:M1c].
#
# WHAT
#   1. Resolves pinned goose.exe via tools/install-goose.ps1.
#   2. SHA-256 verifies the pinned wgpu-native 418b61e8 in dependencies/wgpu_native/
#      against its SHA256SUMS (no download; provenance in PROVENANCE.txt).
#   3. Initializes the MSVC x64 toolchain via vswhere.exe -> vcvars64.bat
#      (or reuses an already initialized cl.exe/lib.exe/link.exe environment).
#   4. Emits build/hokka_core.h & build/hokka_core.c from src/app.goose and
#      compiles the C/C++ core, with the Windows text and image backends
#      (src/platform/win32/shaper_win.cpp, src/platform/win32/image_win.cpp), into build/hokka_core.lib.
#   5. Resolves & SHA-256 verifies pinned prebuilt V8 via tools/install-v8.ps1
#      ($env:RUSTY_V8_ARCHIVE), or copies $env:HOKKA_V8_PREBUILT_LIB directly
#      when set (skipping Cargo), producing build/hokka_v8.lib. Cargo's
#      src/services/javascript/v8_host/build.rs compiles the shared JS primitives
#      src/services/javascript/primitives.c into that library [M:JS_ABI].
#   6. Compiles src/services/networking/broker.c, src/render/rasterization/cpu/scene_painter.c, src/browser/input/page_pointer.c, src/developer_tools/{core,host}.c,
#      src/developer_tools/ui.c, src/render/gpu/{backend,wgpu_present}.c and
#      src/platform/win32/{devtools_win,wgpu_renderer,gpu_host,gpu_canvas_ring,hokka_ui,main}.cpp
#      (gpu_host: on-demand GPU owner and --gpu-process helper), then links
#      build/Hokka.exe (/SUBSYSTEM:WINDOWS) with wgpu_native.dll delay-loaded
#      (the backend probe loads it) and required Windows SDK libraries.
#   7. Copies wgpu_native.dll and tests/fixtures/welcome.html into build/, runs
#      `build/Hokka.exe --smoke-check tests/fixtures/welcome.html` and the same
#      with `--no-js` (no JS engine created [M:JS_ABI]) (unless
#      -SkipSmokeTest is set), and packages build/Hokka-v<VERSION>-windows-x64.zip
#      (VERSION generated from the VERSION file by tools/gen_version.py, #278)
#      alongside its .sha256 file.
#
# WHERE
#   CI / developer shell ──runs──▶ src/platform/win32/build-windows-app.ps1 (this file)
#                                   ├──calls──▶ tools/install-goose.ps1
#                                   ├──calls──▶ tools/install-v8.ps1
#                                   ├──calls──▶ cargo build --release --lib
#                                   └──emits──▶ build/Hokka-v<VERSION>-windows-x64.zip
#
# INVARIANTS
#   - Every downloaded toolchain archive is SHA-256 verified before extraction;
#     in-repo pinned binaries (wgpu-native) are SHA-256 verified before use.
#   - build/hokka_core.lib is built before src/services/javascript/v8_host so build.rs links it.
#   - Every native compiler/linker/test invocation checks $LASTEXITCODE.
#
# MONOGRAPH   [M:I9] [M:0.5.2§10b] [M:M1c]
# ============================================================================

param(
    [switch]$SkipSmokeTest
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

$RootDir  = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$BuildDir = Join-Path $RootDir 'build'
$SrcDir   = Join-Path $RootDir 'src'
$WinDir   = Join-Path $SrcDir 'platform\win32'

# wgpu-native 418b61e8 is pinned in-repo (dependencies/wgpu_native/PROVENANCE.txt);
# its SHA256SUMS lists every file the build consumes.
$WgpuDir     = Join-Path $RootDir 'dependencies\wgpu_native'
$WgpuSums    = Join-Path $WgpuDir 'SHA256SUMS'
$WgpuInc     = Join-Path $WgpuDir 'include'
$WgpuLib     = Join-Path $WgpuDir 'lib\wgpu_native.dll.lib'
$WgpuDll     = Join-Path $WgpuDir 'lib\wgpu_native.dll'

# Runs a native executable, surfacing diagnostics without PowerShell treating
# native stderr output as a terminating record, and failing on non-zero exit.
function Invoke-Native([string]$Exe, [string[]]$ToolArgs) {
    $prev = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    # Piping to Out-Host ensures PowerShell waits synchronously even for /SUBSYSTEM:WINDOWS binaries.
    & $Exe @ToolArgs | Out-Host
    $rc = $LASTEXITCODE
    $ErrorActionPreference = $prev
    if ($rc -ne 0) {
        throw "Command failed with exit code ${rc}: $Exe $($ToolArgs -join ' ')"
    }
}

# Ensures MSVC x64 tools (cl.exe, lib.exe, link.exe) are on PATH.
function Initialize-MsvcX64 {
    if ((Get-Command cl.exe -ErrorAction SilentlyContinue) -and
        (Get-Command lib.exe -ErrorAction SilentlyContinue) -and
        (Get-Command link.exe -ErrorAction SilentlyContinue)) {
        return
    }

    $vcvars = $null
    $vswhereCandidates = @(
        (Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'),
        (Join-Path $env:ProgramFiles 'Microsoft Visual Studio\Installer\vswhere.exe')
    )
    foreach ($vswhere in $vswhereCandidates) {
        if (-not [string]::IsNullOrWhiteSpace($vswhere) -and (Test-Path -LiteralPath $vswhere -PathType Leaf)) {
            $installPath = (& $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1)
            if ([string]::IsNullOrWhiteSpace($installPath)) {
                $installPath = (& $vswhere -latest -products * -property installationPath | Select-Object -First 1)
            }
            if (-not [string]::IsNullOrWhiteSpace($installPath)) {
                $cand = Join-Path $installPath.Trim() 'VC\Auxiliary\Build\vcvars64.bat'
                if (Test-Path -LiteralPath $cand -PathType Leaf) {
                    $vcvars = $cand
                    break
                }
            }
        }
    }

    # Fallback probe when vswhere cannot read host instance metadata.
    if (-not $vcvars) {
        foreach ($pf in @($env:ProgramFiles, ${env:ProgramFiles(x86)})) {
            if ([string]::IsNullOrWhiteSpace($pf)) { continue }
            foreach ($ver in @('2022', '2019')) {
                foreach ($ed in @('Enterprise', 'Professional', 'Community', 'BuildTools')) {
                    $cand = Join-Path $pf "Microsoft Visual Studio\$ver\$ed\VC\Auxiliary\Build\vcvars64.bat"
                    if (Test-Path -LiteralPath $cand -PathType Leaf) {
                        $vcvars = $cand
                        break
                    }
                }
                if ($vcvars) { break }
            }
            if ($vcvars) { break }
        }
    }

    if (-not $vcvars) {
        throw 'Unable to locate vcvars64.bat via vswhere.exe or standard Visual Studio install paths.'
    }

    Write-Host "Initializing MSVC x64 from $vcvars ..."
    $prev = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    $envLines = & cmd.exe /c "`"$vcvars`" >nul && set"
    $rc = $LASTEXITCODE
    $ErrorActionPreference = $prev
    if ($rc -ne 0) {
        throw "vcvars64.bat failed with exit code $rc"
    }
    foreach ($line in $envLines) {
        if ($line -match '^([^=]+)=(.*)$') {
            [Environment]::SetEnvironmentVariable($matches[1], $matches[2], 'Process')
        }
    }
}

# 1. Resolve pinned Goose v2026.5 compiler.
$InstallGoose = Join-Path $RootDir 'tools\install-goose.ps1'
$prev = $ErrorActionPreference
$ErrorActionPreference = 'Continue'
$GooseExe = (& $InstallGoose | Select-Object -Last 1)
$gooseRc = $LASTEXITCODE
$ErrorActionPreference = $prev
if ($gooseRc -ne 0 -or [string]::IsNullOrWhiteSpace($GooseExe)) {
    throw "tools/install-goose.ps1 failed (exit $gooseRc)"
}
$GooseExe = $GooseExe.Trim()
if (-not (Test-Path -LiteralPath $GooseExe -PathType Leaf)) {
    throw "Resolved goose.exe not found: $GooseExe"
}
Write-Host "Using Goose: $GooseExe"

# 2. SHA-256 verify the in-repo pinned wgpu-native 418b61e8 (no download).
if (-not (Test-Path -LiteralPath $WgpuSums -PathType Leaf)) {
    throw "Pinned wgpu checksum list missing: $WgpuSums"
}
$WgpuVerified = @{}
foreach ($line in (Get-Content -LiteralPath $WgpuSums)) {
    if ([string]::IsNullOrWhiteSpace($line)) { continue }
    if ($line -notmatch '^([0-9a-fA-F]{64})\s+\*?(.+)$') {
        throw "Malformed line in ${WgpuSums}: $line"
    }
    $Expected = $matches[1].ToLowerInvariant()
    $Relative = $matches[2].Trim()
    $File     = Join-Path $WgpuDir $Relative
    if (-not (Test-Path -LiteralPath $File -PathType Leaf)) {
        throw "Pinned wgpu file missing: $File"
    }
    $Actual = (Get-FileHash -LiteralPath $File -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($Actual -ne $Expected) {
        throw "SHA-256 mismatch for ${File}: expected $Expected, got $Actual"
    }
    $WgpuVerified[$Relative] = $true
}
# The checksum list must cover every file the build consumes below.
foreach ($Required in @('lib/wgpu_native.dll.lib', 'lib/wgpu_native.dll', 'include/webgpu/webgpu.h', 'include/webgpu/wgpu.h')) {
    if (-not $WgpuVerified.ContainsKey($Required)) {
        throw "$WgpuSums does not list $Required"
    }
}
Write-Host "Verified $($WgpuVerified.Count) pinned wgpu-native files in $WgpuDir"

# 3. Initialize MSVC x64 toolchain & ensure cargo is discoverable (unless prebuilt V8 is supplied).
Initialize-MsvcX64
$UsePrebuiltV8 = -not [string]::IsNullOrWhiteSpace($env:HOKKA_V8_PREBUILT_LIB)
if (-not $UsePrebuiltV8 -and -not (Get-Command cargo -ErrorAction SilentlyContinue)) {
    $CargoBin = Join-Path $env:USERPROFILE '.cargo\bin'
    if (Test-Path -LiteralPath (Join-Path $CargoBin 'cargo.exe') -PathType Leaf) {
        $env:PATH = "$CargoBin;$env:PATH"
    } else {
        throw 'cargo.exe not found on PATH or in %USERPROFILE%\.cargo\bin'
    }
}

# 3b. Generate the version header and package variables from VERSION (#278).
#     Fails closed on malformed VERSION or a mismatched release tag. The
#     python3 Store shim on some hosts is inert, so probe candidates.
$PythonCandidates = @(
    @{ Exe = 'py'; Prefix = @('-3') },
    @{ Exe = 'python3'; Prefix = @() },
    @{ Exe = 'python'; Prefix = @() },
    @{ Exe = 'uv'; Prefix = @('run', '--no-project', 'python') }
)
$PythonCommand = $null
foreach ($candidate in $PythonCandidates) {
    $resolved = Get-Command $candidate.Exe -ErrorAction SilentlyContinue
    if (-not $resolved) { continue }
    $probeArgs = $candidate.Prefix + @('--version')
    $probeOutput = (& $candidate.Exe @probeArgs 2>&1 | Out-String)
    if ($LASTEXITCODE -eq 0 -and $probeOutput -match 'Python 3\.') {
        $PythonCommand = $candidate
        break
    }
}
if (-not $PythonCommand) {
    throw 'No working Python 3 found (tried py, python3, python, uv) to generate the version header from VERSION.'
}
$VersionGen = Join-Path $RootDir 'tools\gen_version.py'
$VersionGenArgs = $PythonCommand.Prefix + @($VersionGen, '--print-vars')
$VersionOutput = (& $PythonCommand.Exe @VersionGenArgs | Out-String)
if ($LASTEXITCODE -ne 0) {
    throw "tools/gen_version.py failed (exit $LASTEXITCODE)"
}
$VersionVars = @{}
foreach ($line in ($VersionOutput -split "`r?`n")) {
    if ($line -match '^([^=]+)=(.*)$') { $VersionVars[$matches[1]] = $matches[2].Trim() }
}
$VersionFull = $VersionVars['HOKKA_VERSION_FULL']
Write-Host "Version: $VersionFull (build $($VersionVars['HOKKA_VERSION_BUILD']))"

# 4. Generate C core from Goose and build build/hokka_core.lib.
New-Item -ItemType Directory -Force -Path $BuildDir | Out-Null
$CoreH = Join-Path $BuildDir 'hokka_core.h'
$CoreC = Join-Path $BuildDir 'hokka_core.c'
Invoke-Native $GooseExe @('--standalone', '--header', $CoreH, '-o', $CoreC, (Join-Path $SrcDir 'app.goose'))

$IncludeFlags = @(
    "/I$BuildDir",
    "/I$SrcDir",
    "/I$WinDir",
    "/I$WgpuInc"
)

$CoreObj      = Join-Path $BuildDir 'hokka_core.obj'
$L10nObj     = Join-Path $BuildDir 'hokka_l10n.obj'
$ShaperObj    = Join-Path $BuildDir 'shaper.obj'
$ShaperWinObj = Join-Path $BuildDir 'shaper_win.obj'
$ImageObj     = Join-Path $BuildDir 'image.obj'
$ImageWinObj  = Join-Path $BuildDir 'image_win.obj'
$CoreLib      = Join-Path $BuildDir 'hokka_core.lib'

# Vendored Lexbor Encoding (#176, dependencies/lexbor/PIN) and Hokka's leaf bridge.
$LexborSrc     = Join-Path $RootDir 'dependencies\lexbor\source'
$LexborCompat  = Join-Path $RootDir 'dependencies\lexbor\compat\lexbor_str_compat.c'
$LexborSources = @(Get-ChildItem -Path (Join-Path $LexborSrc 'lexbor\encoding') -Filter '*.c' | ForEach-Object { $_.FullName })
$LexborSources += (Join-Path $LexborSrc 'lexbor\core\shs.c')
$LexborSources += $LexborCompat
$LexborObjs = @()
foreach ($src in $LexborSources) {
    $obj = Join-Path $BuildDir ('lexbor_' + [IO.Path]::GetFileNameWithoutExtension($src) + '.obj')
    $LexborObjs += $obj
    Invoke-Native 'cl.exe' @('/nologo', '/O2', '/MT', '/std:c11', '/DLEXBOR_STATIC', "/I$LexborSrc", '/c', $src, "/Fo$obj")
}
$EncodingLexborObj = Join-Path $BuildDir 'encoding_lexbor.obj'
$LexborObjs += $EncodingLexborObj
Invoke-Native 'cl.exe' @('/nologo', '/O2', '/MT', '/std:c11', '/DLEXBOR_STATIC', "/I$LexborSrc", '/c', (Join-Path $SrcDir 'base\character_encoding\lexbor_bridge.c'), "/Fo$EncodingLexborObj")

Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT') + $IncludeFlags + @('/c', $CoreC, "/Fo$CoreObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT') + $IncludeFlags + @('/c', (Join-Path $SrcDir 'engine\text\shaper.c'), "/Fo$ShaperObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/EHsc', '/std:c++17') + $IncludeFlags + @('/c', (Join-Path $WinDir 'shaper_win.cpp'), "/Fo$ShaperWinObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT') + $IncludeFlags + @('/c', (Join-Path $SrcDir 'engine\images\decoder.c'), "/Fo$ImageObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/std:c11', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $SrcDir 'base\localization\localization.c'), "/Fo$L10nObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/EHsc', '/std:c++17') + $IncludeFlags + @('/c', (Join-Path $WinDir 'image_win.cpp'), "/Fo$ImageWinObj"))

Invoke-Native 'lib.exe' (@('/NOLOGO', "/OUT:$CoreLib", $CoreObj, $L10nObj, $ShaperObj, $ShaperWinObj, $ImageObj, $ImageWinObj) + $LexborObjs)

# 5. Resolve prebuilt V8 via tools/install-v8.ps1 and produce build/hokka_v8.lib.
$InstallV8 = Join-Path $RootDir 'tools\install-v8.ps1'
$V8Lib     = Join-Path $BuildDir 'hokka_v8.lib'

$prev = $ErrorActionPreference
$ErrorActionPreference = 'Continue'
$V8ArchiveOut = (& $InstallV8 | Select-Object -Last 1)
$v8Rc = $LASTEXITCODE
$ErrorActionPreference = $prev
if ($v8Rc -ne 0) {
    throw "tools/install-v8.ps1 failed (exit $v8Rc)"
}

if ($UsePrebuiltV8) {
    $PrebuiltAbs = (Resolve-Path -LiteralPath $env:HOKKA_V8_PREBUILT_LIB).Path
    Write-Host "Using prebuilt hokka_v8.lib (skipping Cargo): $PrebuiltAbs"
    Copy-Item -LiteralPath $PrebuiltAbs -Destination $V8Lib -Force
} else {
    if ([string]::IsNullOrWhiteSpace($V8ArchiveOut)) {
        throw 'tools/install-v8.ps1 returned an empty RUSTY_V8_ARCHIVE path'
    }
    $env:RUSTY_V8_ARCHIVE = $V8ArchiveOut.Trim()
    Write-Host "Using RUSTY_V8_ARCHIVE: $($env:RUSTY_V8_ARCHIVE)"

    Push-Location (Join-Path $SrcDir 'services\javascript\v8_host')
    try {
        Invoke-Native 'cargo' @('build', '--release', '--lib')
        $prev = $ErrorActionPreference
        $ErrorActionPreference = 'Continue'
        $MetaJson = (& cargo metadata --format-version 1 --no-deps | Out-String)
        $metaRc = $LASTEXITCODE
        $ErrorActionPreference = $prev
        if ($metaRc -ne 0) {
            throw "cargo metadata failed with exit code $metaRc"
        }
        $TargetDir = ($MetaJson | ConvertFrom-Json).target_directory
    } finally {
        Pop-Location
    }

    $V8BuiltLib = Join-Path $TargetDir 'release\hokka_v8.lib'
    if (-not (Test-Path -LiteralPath $V8BuiltLib -PathType Leaf)) {
        throw "Expected V8 staticlib not found: $V8BuiltLib"
    }
    Copy-Item -LiteralPath $V8BuiltLib -Destination $V8Lib -Force
}

# 6. Compile portable DevTools/scene/net C modules & Windows shell, then link build/Hokka.exe.
$NetObj      = Join-Path $BuildDir 'net_broker.obj'
$PainterObj  = Join-Path $BuildDir 'scene_painter.obj'
$PointerObj  = Join-Path $BuildDir 'page_pointer.obj'
$DtCoreObj   = Join-Path $BuildDir 'devtools_core.obj'
$DtUiObj     = Join-Path $BuildDir 'devtools_ui.obj'
$DtHostObj   = Join-Path $BuildDir 'devtools_host.obj'
$PageMenuObj = Join-Path $BuildDir 'page_menu.obj'
$DtWinObj    = Join-Path $BuildDir 'devtools_win.obj'
$RendererObj = Join-Path $BuildDir 'wgpu_renderer.obj'
$GpuHostObj  = Join-Path $BuildDir 'gpu_host.obj'
$GpuRingObj  = Join-Path $BuildDir 'gpu_canvas_ring.obj'
$BackendObj  = Join-Path $BuildDir 'hokka_backend.obj'
$InputWinObj = Join-Path $BuildDir 'input_win.obj'
$ShellInObj  = Join-Path $BuildDir 'shell_input.obj'
$PresentObj  = Join-Path $BuildDir 'wgpu_present.obj'
$UiObj       = Join-Path $BuildDir 'hokka_ui.obj'
$MainObj     = Join-Path $BuildDir 'main.obj'
$MainCpp     = Join-Path $WinDir 'main.cpp'
$BrowserUiDocObj = Join-Path $BuildDir 'browser_ui_doc.obj'
$BrowserUiShellObj = Join-Path $BuildDir 'ui_shell.obj'
$DtHtmlObj = Join-Path $BuildDir 'devtools_html.obj'
$BrowserUiUiaObj = Join-Path $BuildDir 'browser_uia.obj'
$L10nSettingsObj = Join-Path $BuildDir 'l10n_settings.obj'
$L10nDetectWinObj = Join-Path $BuildDir 'l10n_detect_win.obj'

Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $SrcDir 'services\networking\broker.c'), "/Fo$NetObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $SrcDir 'render\rasterization\cpu\scene_painter.c'), "/Fo$PainterObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $SrcDir 'browser\input\page_pointer.c'), "/Fo$PointerObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $SrcDir 'developer_tools\core.c'), "/Fo$DtCoreObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $SrcDir 'developer_tools\ui.c'), "/Fo$DtUiObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $SrcDir 'developer_tools\host.c'), "/Fo$DtHostObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $SrcDir 'browser/ui\page_menu.c'), "/Fo$PageMenuObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $SrcDir 'base\localization\settings.c'), "/Fo$L10nSettingsObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/EHsc', '/std:c++17', '/utf-8', '/D_WIN32_WINNT=0x0600') + $IncludeFlags + @('/c', (Join-Path $WinDir 'l10n_detect_win.cpp'), "/Fo$L10nDetectWinObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/std:c11', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $SrcDir 'render\gpu\backend.c'), "/Fo$BackendObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/std:c11', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $SrcDir 'render\gpu\wgpu_present.c'), "/Fo$PresentObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/std:c11', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $SrcDir 'browser/ui\ui_document.c'), "/Fo$BrowserUiDocObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/std:c11', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $SrcDir 'browser/ui\ui_shell.c'), "/Fo$BrowserUiShellObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/std:c11', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $SrcDir 'developer_tools\html_view.c'), "/Fo$DtHtmlObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/EHsc', '/std:c++17', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $WinDir 'browser_uia.cpp'), "/Fo$BrowserUiUiaObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/std:c11', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $WinDir 'input_win.c'), "/Fo$InputWinObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/std:c11', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $SrcDir 'browser\input\shell_input.c'), "/Fo$ShellInObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/EHsc', '/std:c++17', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $WinDir 'devtools_win.cpp'), "/Fo$DtWinObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/EHsc', '/std:c++17', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $WinDir 'wgpu_renderer.cpp'), "/Fo$RendererObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/EHsc', '/std:c++17', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $WinDir 'gpu_host.cpp'), "/Fo$GpuHostObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/EHsc', '/std:c++17', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $WinDir 'gpu_canvas_ring.cpp'), "/Fo$GpuRingObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/EHsc', '/std:c++17', '/utf-8') + $IncludeFlags + @('/c', (Join-Path $WinDir 'hokka_ui.cpp'), "/Fo$UiObj"))
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/EHsc', '/std:c++17', '/utf-8') + $IncludeFlags + @('/c', $MainCpp, "/Fo$MainObj"))

# Version resource from the generated header (#278), linked into Hokka.exe.
$VersionRes = Join-Path $BuildDir 'hokka_version.res'
Invoke-Native 'rc.exe' @('/nologo', "/I$BuildDir", "/fo$VersionRes", (Join-Path $WinDir 'hokka_version.rc'))

$ExePath = Join-Path $BuildDir 'Hokka.exe'
$MainSrc = Get-Content -LiteralPath $MainCpp -Raw
$EntryFlag = '/ENTRY:wWinMainCRTStartup'
if ($MainSrc -match '\bWinMain\s*\(' -and $MainSrc -notmatch '\bwWinMain\s*\(') {
    $EntryFlag = '/ENTRY:WinMainCRTStartup'
} elseif ($MainSrc -match '\bmain\s*\(' -and $MainSrc -notmatch '\bw?WinMain\s*\(') {
    $EntryFlag = '/ENTRY:mainCRTStartup'
}

$WinSdkLibs = @(
    'imm32.lib',
    'dwrite.lib',
    'd2d1.lib',
    'dwmapi.lib',
    'winhttp.lib',
    'windowscodecs.lib',
    'uiautomationcore.lib',
    'ole32.lib',
    'oleaut32.lib',
    'psapi.lib',
    'user32.lib',
    'gdi32.lib',
    'shell32.lib',
    'comdlg32.lib',
    'advapi32.lib',
    'ws2_32.lib',
    'bcrypt.lib',
    'userenv.lib',
    'ntdll.lib',
    'propsys.lib',
    'runtimeobject.lib',
    'winmm.lib',
    'dbghelp.lib',
    'synchronization.lib'
)

$LinkArgs = @(
    '/NOLOGO',
    '/SUBSYSTEM:WINDOWS',
    $EntryFlag,
    "/OUT:$ExePath",
    $NetObj,
    $PainterObj, $PointerObj,
    $DtCoreObj,
    $DtUiObj,
    $DtHostObj, $PageMenuObj,
    $DtWinObj,
    $RendererObj, $GpuHostObj, $GpuRingObj, $BackendObj, $PresentObj, $InputWinObj, $ShellInObj, $BrowserUiDocObj, $BrowserUiShellObj, $DtHtmlObj, $BrowserUiUiaObj, $L10nSettingsObj, $L10nDetectWinObj,
    $UiObj,
    $MainObj,
    $VersionRes,
    $V8Lib,
    $CoreLib,
    $WgpuLib,
    # Delay-load wgpu so a missing DLL becomes a probe result, not a loader
    # failure before WinMain [M:HOKKA_BACKEND].
    '/DELAYLOAD:wgpu_native.dll',
    'delayimp.lib'
) + $WinSdkLibs

Invoke-Native 'link.exe' $LinkArgs

# 7. Stage runtime assets, run smoke check, and package ZIP + SHA-256.
$OutDll     = Join-Path $BuildDir 'wgpu_native.dll'
$OutWelcome = Join-Path $BuildDir 'welcome.html'
Copy-Item -LiteralPath $WgpuDll -Destination $OutDll -Force
Copy-Item -LiteralPath (Join-Path $RootDir 'tests\fixtures\welcome.html') -Destination $OutWelcome -Force

# Chrome document judge (#197): pages cannot reach chrome or hokka: resources.
$BrowserUiDocTestExe = Join-Path $BuildDir 'browser_ui_test.exe'
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/std:c11', '/utf-8') + $IncludeFlags + @(
    (Join-Path $RootDir 'tests\judges\browser_ui\browser_ui_test.c'), $BrowserUiDocObj, $NetObj, $CoreLib,
    "/Fe$BrowserUiDocTestExe", "/Fo$BuildDir\") + $WinSdkLibs)
Invoke-Native $BrowserUiDocTestExe @((Join-Path $RootDir 'resources\browser\ui\browser.html'))

# Memory panel judge (#198): Hokka UI panel shows the native numbers (E23 cost).
$MemPanelExe = Join-Path $BuildDir 'memory_panel_test.exe'
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/std:c11', '/utf-8') + $IncludeFlags + @(
    (Join-Path $RootDir 'tests\judges\memory_panel\memory_panel_test.c'), $BrowserUiDocObj, $CoreLib,
    "/Fe$MemPanelExe", "/Fo$BuildDir\") + $WinSdkLibs + @('psapi.lib'))
Invoke-Native $MemPanelExe @((Join-Path $RootDir 'resources\browser\ui\browser.html'))

# DevTools markup judge (#201): page text in DevTools never becomes chrome markup.
$DtHtmlExe = Join-Path $BuildDir 'devtools_html_test.exe'
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/std:c11', '/utf-8') + $IncludeFlags + @(
    (Join-Path $RootDir 'tests\judges\devtools_html\devtools_html_test.c'), $DtHtmlObj, $BrowserUiShellObj, $BrowserUiDocObj,
    $DtUiObj, $DtCoreObj, $PainterObj, $NetObj, $CoreLib, "/Fe$DtHtmlExe", "/Fo$BuildDir\") + $WinSdkLibs + @('psapi.lib'))
Invoke-Native $DtHtmlExe

# Shell frame judge (#148): the frame Linux and macOS draw, checked here.
$ShellFrameExe = Join-Path $BuildDir 'shell_frame_test.exe'
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/std:c11', '/utf-8') + $IncludeFlags + @(
    (Join-Path $RootDir 'tests\judges\shell_frame\shell_frame_test.c'), $BrowserUiShellObj, $BrowserUiDocObj, $NetObj, $CoreLib,
    "/Fe$ShellFrameExe", "/Fo$BuildDir\") + $WinSdkLibs)
Invoke-Native $ShellFrameExe

# Multi-document judge (#206): page and chrome engines stay independent.
$TwoDocsExe = Join-Path $BuildDir 'two_docs_test.exe'
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/std:c11', '/utf-8') + $IncludeFlags + @(
    (Join-Path $RootDir 'tests\judges\multidoc\two_docs_test.c'), $CoreLib,
    "/Fe$TwoDocsExe", "/Fo$BuildDir\") + $WinSdkLibs + @('psapi.lib'))
Invoke-Native $TwoDocsExe @((Join-Path $RootDir 'tests\fixtures\welcome.html'))

# Input contract judge (#196): the Win32 translator must reproduce the
# shared golden trace byte for byte.
$TraceTestExe = Join-Path $BuildDir 'input_trace_win_test.exe'
Invoke-Native 'cl.exe' (@('/nologo', '/O2', '/MT', '/std:c11', '/utf-8') + $IncludeFlags + @(
    (Join-Path $RootDir 'tests\judges\input_trace\input_trace_win_test.c'), $InputWinObj, $ShellInObj,
    "/Fe$TraceTestExe", "/Fo$BuildDir\"))
Invoke-Native $TraceTestExe @((Join-Path $RootDir 'tests\judges\input_trace\script.golden'), (Join-Path $BuildDir 'input_trace_win.txt'))

if (-not $SkipSmokeTest) {
    Write-Host '--- Running Hokka.exe smoke-check ---'
    Invoke-Native $ExePath @('--smoke-check', (Join-Path $RootDir 'tests\fixtures\welcome.html'))
    Write-Host '--- Running Hokka.exe --no-js smoke-check ---'
    Invoke-Native $ExePath @('--smoke-check', (Join-Path $RootDir 'tests\fixtures\welcome.html'), '--no-js')
}

$ZipName = "Hokka-v$VersionFull-windows-x64.zip"
$ZipPath = Join-Path $BuildDir $ZipName
$ShaPath = "$ZipPath.sha256"

if (Test-Path -LiteralPath $ZipPath) { Remove-Item -LiteralPath $ZipPath -Force }
Compress-Archive -LiteralPath @($ExePath, $OutDll, $OutWelcome) -DestinationPath $ZipPath -Force

$ZipHash = (Get-FileHash -LiteralPath $ZipPath -Algorithm SHA256).Hash.ToLowerInvariant()
[System.IO.File]::WriteAllText($ShaPath, "$ZipHash  $ZipName`n")

Write-Host "$ZipHash  $ZipName"
Get-Item -LiteralPath $ZipPath, $ExePath | Format-Table Name, Length -AutoSize
