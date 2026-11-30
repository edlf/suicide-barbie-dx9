# Packs the textures of every scene folder (BarbieData\...\dx9\*.png) into one Xbox resource bundle,
# textures.xpr, compressed as DXT1 or, with transparency, DXT5, with all mip levels.
# Beside it textures.txt lists the PNG file names in bundle order, which is how the player finds them.
# The Bundler of the XDK compresses only images it reads natively, so the PNG files go through TGA.
# A folder is skipped when its bundle is newer than its PNG files.
param(
  [Parameter(Mandatory = $true)][string]$DataRoot,
  [Parameter(Mandatory = $true)][string]$OutDir,
  [Parameter(Mandatory = $true)][string]$WorkDir,
  [Parameter(Mandatory = $true)][string]$Bundler
)
$ErrorActionPreference = 'Stop'

Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Runtime.InteropServices;

public static class TgaWriter
{
  // writes an uncompressed TGA, bottom row first; 32 bits when the image has transparency, else 24.
  // returns whether it has transparency
  public static bool Convert(string pngPath, string tgaPath)
  {
    using (Bitmap source = new Bitmap(pngPath))
    {
      int width = source.Width, height = source.Height;
      BitmapData data = source.LockBits(new Rectangle(0, 0, width, height), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
      byte[] pixels = new byte[width * height * 4];
      for (int row = 0; row < height; ++row)
        Marshal.Copy(new IntPtr(data.Scan0.ToInt64() + (long)row * data.Stride), pixels, row * width * 4, width * 4);
      source.UnlockBits(data);

      bool transparent = false;
      for (int q = 3; q < pixels.Length && !transparent; q += 4)
        transparent = pixels[q] != 255;

      int bytesPerPixel = transparent ? 4 : 3;
      using (BinaryWriter file = new BinaryWriter(File.Create(tgaPath)))
      {
        file.Write(new byte[] { 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0 });
        file.Write((ushort)width);
        file.Write((ushort)height);
        file.Write((byte)(bytesPerPixel * 8));
        file.Write((byte)(transparent ? 8 : 0));
        byte[] line = new byte[width * bytesPerPixel];
        for (int row = height - 1; row >= 0; --row)
        {
          for (int column = 0; column < width; ++column)
          {
            int from = (row * width + column) * 4;
            int to = column * bytesPerPixel;
            line[to] = pixels[from];
            line[to + 1] = pixels[from + 1];
            line[to + 2] = pixels[from + 2];
            if (transparent)
              line[to + 3] = pixels[from + 3];
          }
          file.Write(line);
        }
      }
      return transparent;
    }
  }
}
"@

$DataRoot = (Resolve-Path $DataRoot).Path.TrimEnd('\')
$folders = Get-ChildItem -Path $DataRoot -Recurse -Directory -Filter dx9 | Where-Object { (Get-ChildItem $_.FullName -Filter *.png).Count -gt 0 }
$built = 0
foreach ($folder in $folders) {
  $relative = $folder.FullName.Substring($DataRoot.Length + 1)
  $target = Join-Path $OutDir $relative
  $bundle = Join-Path $target 'textures.xpr'
  $list = Join-Path $target 'textures.txt'
  $pngs = Get-ChildItem $folder.FullName -Filter *.png | Sort-Object Name

  $newest = ($pngs | Measure-Object -Property LastWriteTimeUtc -Maximum).Maximum
  if ((Test-Path $bundle) -and (Test-Path $list) -and (Get-Item $bundle).LastWriteTimeUtc -gt $newest) { continue }

  $work = Join-Path $WorkDir $relative
  New-Item -ItemType Directory -Force $work, $target | Out-Null
  $rdf = New-Object System.Text.StringBuilder
  for ($q = 0; $q -lt $pngs.Count; ++$q) {
    $tga = Join-Path $work ("t{0}.tga" -f $q)
    $transparent = [TgaWriter]::Convert($pngs[$q].FullName, $tga)
    $format = if ($transparent) { 'D3DFMT_DXT5' } else { 'D3DFMT_DXT1' }
    [void]$rdf.AppendLine("Texture t$q")
    [void]$rdf.AppendLine('{')
    [void]$rdf.AppendLine("    Source $tga")
    [void]$rdf.AppendLine("    Format $format")
    [void]$rdf.AppendLine('    Levels 0')
    [void]$rdf.AppendLine('}')
  }
  $rdfPath = Join-Path $work 'textures.rdf'
  [System.IO.File]::WriteAllText($rdfPath, $rdf.ToString())

  $output = & $Bundler $rdfPath -o $bundle -h (Join-Path $work 'textures.h') 2>&1
  if ($LASTEXITCODE -ne 0) { $output | Write-Host; throw "the Bundler failed for $relative" }
  [System.IO.File]::WriteAllLines($list, [string[]]($pngs | ForEach-Object { $_.Name }))
  ++$built
}
Write-Host "Texture bundles: $built built, $($folders.Count - $built) up to date"
