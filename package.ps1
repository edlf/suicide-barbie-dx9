# Builds the demo in Release and packs it with the data it loads into build\package\SuicideBarbie.zip.
# The executable, the effect files and the data share one folder, so the demo runs by opening ScenePlayer.exe.
# -XP builds for Windows XP with the v141_xp toolset instead (ReleaseXP or DebugXP) and writes SuicideBarbieXP.zip.
param(
  [string]$Configuration = 'Release',
  [switch]$XP
)

$ErrorActionPreference = 'Stop'
$packageName = 'SuicideBarbie'
if ($XP) {
  $Configuration = "${Configuration}XP"
  $packageName = 'SuicideBarbieXP'
}
$root = $PSScriptRoot
$solution = Join-Path $root 'ScenePlayer_2022.sln'
$buildFolder = Join-Path $root "build\$Configuration"
$dataFolder = Join-Path $root 'BarbieData'
$packageFolder = Join-Path $root 'build\package'
$stagingFolder = Join-Path $packageFolder $packageName
$zipPath = Join-Path $packageFolder "$packageName.zip"

function Find-MSBuild {
  $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
  if (-not (Test-Path $vswhere)) {
    throw "vswhere.exe not found at $vswhere; install Visual Studio 2022"
  }
  $msbuild = & $vswhere -latest -version '[17.0,18.0)' -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
  if (-not $msbuild) {
    throw 'MSBuild of Visual Studio 2022 not found'
  }
  return $msbuild
}

function Invoke-MSBuild([string]$msbuild, [string[]]$arguments) {
  & $msbuild $solution -nologo -verbosity:minimal @arguments
  if ($LASTEXITCODE -ne 0) {
    throw "MSBuild failed with exit code $LASTEXITCODE (arguments: $arguments)"
  }
}

function Build-Demo {
  $msbuild = Find-MSBuild
  Invoke-MSBuild $msbuild @('-t:restore', '-p:RestorePackagesConfig=true')
  Invoke-MSBuild $msbuild @('-t:ScenePlayer', "-p:Configuration=$Configuration", '-p:Platform=x86')
}

function Get-RuntimeDataFiles {
  $sceneFiles = Get-ChildItem $dataFolder -Recurse -File | Where-Object { $_.Directory.FullName -match '\\dx9(\\|$)' }
  $introFiles = Get-ChildItem (Join-Path $dataFolder 'intro') -File -Include '*.tga', '*.bin' -Recurse | Where-Object { $_.Directory.Name -eq 'intro' }
  # the Ogg Vorbis file only, which the demo plays when it is there; the WAV is five times its size
  $music = Get-Item (Join-Path $dataFolder 'music\suicidebarbie.ogg')
  return @($sceneFiles) + @($introFiles) + @($music)
}

function Copy-ToStaging([System.IO.FileInfo]$file, [string]$sourceFolder) {
  $relativePath = $file.FullName.Substring($sourceFolder.Length).TrimStart('\')
  $target = Join-Path $stagingFolder $relativePath
  New-Item -ItemType Directory -Force (Split-Path $target) | Out-Null
  Copy-Item $file.FullName $target
}

function New-Staging {
  if (Test-Path $stagingFolder) {
    Remove-Item -Recurse -Force $stagingFolder
  }
  New-Item -ItemType Directory -Force $stagingFolder | Out-Null

  $programFiles = Get-ChildItem $buildFolder -File -Include 'ScenePlayer.exe', 'd3dx9_43.dll', 'D3DCompiler_43.dll', '*.fx' -Recurse | Where-Object { $_.DirectoryName -eq $buildFolder.TrimEnd('\') }
  if (-not ($programFiles | Where-Object { $_.Name -eq 'ScenePlayer.exe' })) {
    throw "ScenePlayer.exe not found in $buildFolder"
  }
  foreach ($file in $programFiles) {
    Copy-ToStaging $file $buildFolder
  }
  foreach ($file in Get-RuntimeDataFiles) {
    Copy-ToStaging $file $dataFolder
  }
}

Build-Demo
New-Staging
if (Test-Path $zipPath) {
  Remove-Item -Force $zipPath
}
Compress-Archive -Path $stagingFolder -DestinationPath $zipPath
Write-Host "Packaged $zipPath"
