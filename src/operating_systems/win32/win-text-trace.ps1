# ============================================================================
# src/operating_systems/win32/win-text-trace.ps1 — build and run the issue #44 text trace
# ============================================================================
#
# WHY   One command reproduces the code-point evidence for issue #44.
# WHAT  Builds src/operating_systems/win32/win-text-trace.cpp against build/hokka_core.lib (made
#       by src/operating_systems/win32/build-windows-app.ps1, run that first), regenerates the
#       fixtures, traces them, and writes the JSON lines to -Out.
# WHERE src/operating_systems/win32/win-text-trace.cpp (tool) · tests/fixtures/text_*.html (inputs)
# ============================================================================
param([string]$Out = 'docs/evidence/issue-44/trace.jsonl')

$ErrorActionPreference = 'Stop'
$Root  = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $PSScriptRoot))
$Build = Join-Path $Root 'build'
$Exe   = Join-Path $Build 'win-text-trace.exe'

# 1. MSVC x64 environment, the same toolchain the app build uses.
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'

# 2. Build: the tool #includes src/operating_systems/win32/shaper_win.cpp, so it links the core
#    library only (the shaper symbols come from the tool itself).
$cl = "cl /nologo /O2 /MT /EHsc /std:c++17 /I`"$Build`" /I`"$Root\core`" " +
      "`"$Root\src\operating_systems\win32\win-text-trace.cpp`" /Fo`"$Build\win-text-trace.obj`" /Fe`"$Exe`" " +
      "/link `"$Build\hokka_core.lib`" dwrite.lib d2d1.lib windowscodecs.lib ole32.lib shell32.lib user32.lib"
cmd /c "`"$vcvars`" >nul && $cl"
if ($LASTEXITCODE -ne 0) { throw "win-text-trace build failed" }

# 3. Fixtures, then the trace. Expected strings are checked in the DOM.
python (Join-Path $Root 'scripts\gen-text-fixtures.py')
$pangram = "Pijamal$([char]0x131) hasta ya$([char]0x11F)$([char]0x131)z $([char]0x15F)of$([char]0xF6)re $([char]0xE7)abucak g$([char]0xFC)vendi."
$upper   = "P$([char]0x130)JAMALI HASTA YA$([char]0x11E)IZ $([char]0x15E)OF$([char]0xD6)RE $([char]0xC7)ABUCAK G$([char]0xDC)VEND$([char]0x130)."
$fx = Join-Path $Root 'fixtures'
New-Item -ItemType Directory -Force -Path (Split-Path -Parent (Join-Path $Root $Out)) | Out-Null
$utf8 = New-Object System.Text.UTF8Encoding($false)
[Console]::OutputEncoding = $utf8   # read the tool's UTF-8 stdout as UTF-8
$lines = & $Exe `
    "$fx\text_tr_utf8.html"        --expect $pangram --expect $upper `
    "$fx\text_tr_windows1254.html" --expect $pangram --expect $upper `
    "$fx\text_tr_iso8859_9.html"   --expect $pangram --expect $upper `
    "$fx\text_unicode_edge.html"   --expect "Hokka $([char]::ConvertFromUtf32(0x1F600))"
$rc = $LASTEXITCODE
[System.IO.File]::WriteAllText((Join-Path $Root $Out), (($lines -join "`n") + "`n"), $utf8)
"win-text-trace exit $rc -> $Out"
exit $rc
