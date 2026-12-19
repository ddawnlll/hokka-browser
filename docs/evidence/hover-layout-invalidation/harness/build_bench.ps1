param([string]$Tag = 'cur', [string]$CoreDir = 'C:\Users\lgtm\Documents\src\hokka-browser\core')
$ErrorActionPreference = 'Stop'
$Root = 'C:\Users\lgtm\Documents\src\hokka-browser'
$Scratch = 'C:\Users\lgtm\AppData\Local\Temp\claude\s\442838399896\scratchpad'
$Out = Join-Path $Scratch "out_$Tag"
New-Item -ItemType Directory -Force -Path $Out | Out-Null
$goose = (& (Join-Path $Root 'scripts\install-goose.ps1') | Select-Object -Last 1).Trim()

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = (& $vswhere -latest -products * -property installationPath | Select-Object -First 1).Trim()
$vcvars = Join-Path $vs 'VC\Auxiliary\Build\vcvars64.bat'
cmd /c "`"$vcvars`" >nul && set" | ForEach-Object { if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($matches[1])" -Value $matches[2] } }

& $goose --standalone --header (Join-Path $Out 'hokka_core.h') -o (Join-Path $Out 'hokka_core.c') (Join-Path $CoreDir 'hokka.goose')
if ($LASTEXITCODE -ne 0) { throw 'goose failed' }
$B = Join-Path $Root 'build'
$objs = @('shaper.obj','shaper_win.obj','image.obj','image_win.obj','hokka_l10n.obj','encoding_lexbor.obj') | ForEach-Object { Join-Path $B $_ }
$objs += Get-ChildItem -Path $B -Filter 'lexbor_*.obj' | ForEach-Object { $_.FullName }
Push-Location $Out
cl.exe /nologo /O2 /MT /Zi /I$Out "/I$Root\core" "/I$Root\host" "/I$Root\windows" `
  (Join-Path $Scratch 'hover_bench.c') (Join-Path $Out 'hokka_core.c') $objs `
  "/Fe$Out\hover_bench.exe" dwrite.lib d2d1.lib windowscodecs.lib ole32.lib oleaut32.lib user32.lib gdi32.lib psapi.lib shell32.lib winhttp.lib /link /DEBUG > "$Out\cl.log" 2>&1
Pop-Location
if ($LASTEXITCODE -ne 0) { throw 'cl failed' }

