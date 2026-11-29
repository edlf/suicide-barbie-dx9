# Checks that converting the scenes to FBX 7.4 loses nothing the demo uses.
# Each scene a goDx9.bat exports is exported with ImportScene from its original .fbx and from the FBX 7.4 conversion, in a copy of BarbieData,
# and the DX9 files of both exports are compared byte by byte.
#
# usage: powershell -ExecutionPolicy Bypass -File BarbieData\checkFbxRoundTrip.ps1 [-WorkFolder <folder>]

param(
  [string]$WorkFolder = (Join-Path $env:TEMP "suicide-barbie-fbx-roundtrip")
)

$ErrorActionPreference = "Stop"
$dataFolder = $PSScriptRoot
$toolsFolder = Join-Path $PSScriptRoot "..\build\tools"
$importScene = Join-Path $toolsFolder "ImportScene.exe"
$convertFbx = Join-Path $toolsFolder "ConvertFbx.exe"

function Assert-ToolsBuilt {
  foreach ($tool in @($importScene, $convertFbx)) {
    if (-not (Test-Path $tool)) {
      throw "$tool not found, build Tools\ImportScene and Tools\ConvertFbx first"
    }
  }
}

function Copy-SceneSources {
  if (Test-Path $WorkFolder) {
    Remove-Item -Recurse -Force $WorkFolder
  }
  robocopy $dataFolder $WorkFolder /E /XD dx9 /XF *.mb *.out *.fbx74.fbx /NFL /NDL /NJH /NJS /NP | Out-Null
  if ($LASTEXITCODE -ge 8) {
    throw "copying $dataFolder to $WorkFolder failed (robocopy exit code $LASTEXITCODE)"
  }
}

function Export-Scene([System.IO.FileInfo]$scene, [string]$label) {
  $output = Join-Path $scene.DirectoryName "dx9"
  if (Test-Path $output) {
    Remove-Item -Recurse -Force $output
  }
  Push-Location $scene.DirectoryName
  try {
    & $importScene dx9 $scene.Name > "$($scene.Name).$label.out"
  }
  finally {
    Pop-Location
  }
  if (-not (Test-Path (Join-Path $output "*.msk"))) {
    throw "exporting $($scene.FullName) ($label) produced no .msk, see $($scene.Name).$label.out"
  }
  $exportFolder = Join-Path $scene.DirectoryName "$($scene.BaseName).$label"
  Move-Item $output $exportFolder
  return $exportFolder
}

function Convert-Scene([System.IO.FileInfo]$scene) {
  & $convertFbx $scene.FullName $scene.FullName | Out-Null
  if ($LASTEXITCODE -ne 0) {
    throw "converting $($scene.FullName) failed"
  }
}

function Get-FileHashes([string]$folder) {
  $hashes = @{}
  foreach ($file in Get-ChildItem -Recurse -File $folder) {
    $hashes[$file.FullName.Substring($folder.Length + 1)] = (Get-FileHash $file.FullName -Algorithm SHA256).Hash
  }
  return $hashes
}

function Compare-Exports([string]$original, [string]$converted) {
  $originalHashes = Get-FileHashes $original
  $convertedHashes = Get-FileHashes $converted
  $files = @($originalHashes.Keys) + @($convertedHashes.Keys) | Sort-Object -Unique
  return [PSCustomObject]@{
    Files       = $originalHashes.Count
    Differences = @($files | Where-Object { $originalHashes[$_] -ne $convertedHashes[$_] })
  }
}

function Get-ExportedScenes {
  foreach ($script in Get-ChildItem -Recurse -File -Filter goDx9.bat $WorkFolder) {
    if ($script.DirectoryName -eq $WorkFolder) {
      continue
    }
    foreach ($match in Select-String -Path $script.FullName -Pattern 'ImportScene\.exe"? dx9 (\S+\.fbx)') {
      Get-Item (Join-Path $script.DirectoryName $match.Matches[0].Groups[1].Value)
    }
  }
}

function Test-SceneRoundTrip([System.IO.FileInfo]$scene) {
  $original = Export-Scene $scene "original"
  Convert-Scene $scene
  $converted = Export-Scene $scene "fbx74"
  $comparison = Compare-Exports $original $converted
  return [PSCustomObject]@{
    Scene       = $scene.FullName.Substring($WorkFolder.Length + 1)
    Files       = $comparison.Files
    Differences = $comparison.Differences -join ", "
  }
}

Assert-ToolsBuilt
Copy-SceneSources
$results = foreach ($scene in Get-ExportedScenes) {
  Write-Host "Checking $($scene.FullName.Substring($WorkFolder.Length + 1))"
  Test-SceneRoundTrip $scene
}
$results | Format-Table -AutoSize -Wrap

$failedScenes = @($results | Where-Object { $_.Differences })
if ($failedScenes.Count -gt 0) {
  Write-Host "$($failedScenes.Count) of $($results.Count) scenes export differently from FBX 7.4. The exports are in $WorkFolder."
  exit 1
}
Write-Host "All $($results.Count) scenes export identically from FBX 7.4."
exit 0
