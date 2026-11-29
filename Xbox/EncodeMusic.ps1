# Encodes the music for the Xbox: BarbieData\music\suicidebarbie.wav to suicidebarbie.wma beside it,
# WMA version 2 at 160 kbit/s, which the XDK's WMA decoder plays. Needs ffmpeg on the PATH.
# The WMA file is committed, so this is only needed after changing the music.
param([string]$Music = (Join-Path $PSScriptRoot '..\BarbieData\music\suicidebarbie.wav'))
$ErrorActionPreference = 'Stop'

if (-not (Get-Command ffmpeg -ErrorAction SilentlyContinue)) { throw 'ffmpeg is not on the PATH' }
$source = (Resolve-Path $Music).Path
$target = [System.IO.Path]::ChangeExtension($source, '.wma')
& ffmpeg -hide_banner -loglevel error -y -i $source -c:a wmav2 -b:a 160k $target
if ($LASTEXITCODE -ne 0) { throw "ffmpeg failed for $source" }
Write-Host "Wrote $target"
