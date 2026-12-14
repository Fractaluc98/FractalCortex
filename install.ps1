# FractalCortex installer / updater for Windows
# Use:  irm https://raw.githubusercontent.com/Fractaluc98/fractalcortex/main/install.ps1 | iex
$ErrorActionPreference = 'Stop'
$url = 'https://github.com/Fractaluc98/fractalcortex/releases/download/latest/FractalCortex-Windows.zip'

$admin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
if (-not $admin) {
    Write-Host 'Admin rights are needed for the VST3 folder - asking Windows...'
    Start-Process powershell -Verb RunAs -ArgumentList "-NoProfile -ExecutionPolicy Bypass -NoExit -Command `"irm https://raw.githubusercontent.com/Fractaluc98/fractalcortex/main/install.ps1 | iex`""
    return
}

$vst3 = Join-Path $env:CommonProgramFiles 'VST3'
New-Item -ItemType Directory -Force -Path $vst3 | Out-Null
$tmp = Join-Path $env:TEMP ('FractalCortex_' + [guid]::NewGuid())
New-Item -ItemType Directory -Path $tmp | Out-Null
$zip = Join-Path $tmp 'FractalCortex.zip'

Write-Host 'Downloading the newest FractalCortex...'
Invoke-WebRequest -Uri $url -OutFile $zip -UseBasicParsing
Expand-Archive -Path $zip -DestinationPath $tmp -Force

$target = Join-Path $vst3 'FractalCortex.vst3'
if (Test-Path $target) {
    Write-Host 'Moving the old version to the Recycle Bin...'
    Add-Type -AssemblyName Microsoft.VisualBasic
    [Microsoft.VisualBasic.FileIO.FileSystem]::DeleteDirectory($target, 'OnlyErrorDialogs', 'SendToRecycleBin')
}
Move-Item -Path (Join-Path $tmp 'FractalCortex.vst3') -Destination $target
Write-Host "FractalCortex installed to $target"
Write-Host 'Rescan plug-ins in Cubase (Studio > VST Plug-in Manager). It is listed under Fractaluc.'
