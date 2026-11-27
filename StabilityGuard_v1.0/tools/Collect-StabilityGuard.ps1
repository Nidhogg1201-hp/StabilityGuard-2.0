param(
  [Parameter(Mandatory=$true)]
  [string]$GameRoot,
  [string]$OutputRoot = (Get-Location).Path
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $GameRoot).Path
$stamp = Get-Date -Format 'yyyyMMdd_HHmmss'
$out = Join-Path $OutputRoot "StabilityGuard_Collected_$stamp"
New-Item -ItemType Directory -Path $out -Force | Out-Null
$candidates = @(
  (Join-Path $root 'Data\F4SE\Plugins\StabilityGuard.log'),
  (Join-Path $root 'f4se.log'),
  (Join-Path $root 'Data\F4SE\f4se.log'),
  (Join-Path $env:USERPROFILE 'Documents\My Games\Fallout4\F4SE')
)
foreach ($p in $candidates) {
  if (Test-Path -LiteralPath $p -PathType Leaf) {
    Copy-Item -LiteralPath $p -Destination $out -Force
  } elseif (Test-Path -LiteralPath $p -PathType Container) {
    Get-ChildItem -LiteralPath $p -File -ErrorAction SilentlyContinue |
      Where-Object { $_.Name -match '^(crash-|f4se).*\.(log|txt)$' } |
      Copy-Item -Destination $out -Force
  }
}
$crashDirs = @(
  (Join-Path $root 'Data\F4SE\Plugins'),
  (Join-Path $env:USERPROFILE 'Documents\My Games\Fallout4\F4SE')
)
foreach ($d in $crashDirs) {
  if (Test-Path -LiteralPath $d -PathType Container) {
    Get-ChildItem -LiteralPath $d -File -Filter 'crash-*.log' -ErrorAction SilentlyContinue |
      Sort-Object LastWriteTime -Descending | Select-Object -First 10 |
      Copy-Item -Destination $out -Force
  }
}
@("Collected: $(Get-Date -Format o)", "GameRoot: $root", "This script copies logs only; it does not modify game files.") |
  Set-Content -LiteralPath (Join-Path $out 'collection_info.txt') -Encoding UTF8
Write-Host "Collected diagnostic files: $out"
