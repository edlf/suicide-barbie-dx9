# Packs the demo's data for the Xbox disc into one zip file, which the demo unpacks to the hard disk (Xbox\DiscCache.cpp).
# Every file under AssetDir goes in, deflated, except the music, which is compressed already and is stored.
# Skipped when the zip is newer than every file it would hold.
param(
  [Parameter(Mandatory = $true)][string]$AssetDir,
  [Parameter(Mandatory = $true)][string]$Zip
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem

$root = (Resolve-Path $AssetDir).Path.TrimEnd('\')
$files = Get-ChildItem -Path $root -Recurse -File | Sort-Object FullName
if (Test-Path $Zip) {
  $zipTime = (Get-Item $Zip).LastWriteTimeUtc
  $newer = $files | Where-Object { $_.LastWriteTimeUtc -gt $zipTime } | Select-Object -First 1
  if (-not $newer) { Write-Host "assets.zip is up to date"; return }
  Remove-Item $Zip
}

$stream = [System.IO.File]::Open($Zip, [System.IO.FileMode]::CreateNew)
try {
  $archive = New-Object System.IO.Compression.ZipArchive($stream, [System.IO.Compression.ZipArchiveMode]::Create)
  try {
    foreach ($file in $files) {
      # zip paths use forward slashes
      $name = $file.FullName.Substring($root.Length + 1).Replace('\', '/')
      $level = if ($file.Extension -eq '.wma') { [System.IO.Compression.CompressionLevel]::NoCompression } else { [System.IO.Compression.CompressionLevel]::Optimal }
      [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $file.FullName, $name, $level) | Out-Null
    }
  }
  finally { $archive.Dispose() }
}
finally { $stream.Dispose() }

$packed = (Get-Item $Zip).Length
$unpacked = ($files | Measure-Object -Property Length -Sum).Sum
Write-Host ("Wrote {0}: {1} files, {2:N1} MB from {3:N1} MB" -f $Zip, $files.Count, ($packed / 1MB), ($unpacked / 1MB))
