param([string]$Tag)
$ErrorActionPreference = 'Stop'
$Root = 'C:\Users\lgtm\Documents\src\hokka-browser'
$Scratch = 'C:\Users\lgtm\AppData\Local\Temp\claude\s\442838399896\scratchpad'
$Out = Join-Path $Scratch "out_$Tag"
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = (& $vswhere -latest -products * -property installationPath | Select-Object -First 1).Trim()
cmd /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && set" | ForEach-Object { if ($_ -match '^([^=]+)=(.*)$') { Set-Item -Path "env:$($matches[1])" -Value $matches[2] } }
$B = Join-Path $Root 'build'
$objs = @('shaper.obj','shaper_win.obj','image.obj','image_win.obj','hokka_l10n.obj','encoding_lexbor.obj') | ForEach-Object { Join-Path $B $_ }
$objs += Get-ChildItem -Path $B -Filter 'lexbor_*.obj' | ForEach-Object { $_.FullName }
Push-Location $Out
cl.exe /nologo /O2 /MT /I$Out "/I$Root\core" (Join-Path $Scratch 'rects_dump.c') (Join-Path $Out 'hokka_core.obj') $objs "/Fe$Out\rects_dump.exe" dwrite.lib d2d1.lib windowscodecs.lib ole32.lib oleaut32.lib user32.lib gdi32.lib psapi.lib shell32.lib winhttp.lib > "$Out\dump_cl.log" 2>&1
Pop-Location
