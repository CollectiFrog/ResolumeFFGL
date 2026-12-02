<#
  Installe Texte2Graff dans Resolume Arena : copie la DLL et la police Union Gothic
  dans le dossier des plugins FFGL (par défaut Documents\Resolume Arena\Extra Effects).

  tools\install.cmd                          # dossier par défaut
  tools\install.cmd -Dest "D:\Plugins FFGL"  # autre dossier (celui réglé dans Arena > Preferences > Video)

  Arena doit être fermé : il verrouille la DLL tant qu'il tourne.
#>
param([string]$Dest = "")
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot          # Texte2Graff
$repo = Split-Path -Parent $root                  # racine du dépôt

if (-not $Dest) { $Dest = Join-Path ([Environment]::GetFolderPath("MyDocuments")) "Resolume Arena\Extra Effects" }
$dll = Join-Path $root "build\win64\Texte2Graff.dll"
if (-not (Test-Path $dll)) { Write-Host "DLL absente : lancer d'abord tools\build.cmd"; exit 1 }

if (Get-Process -Name "Arena" -ErrorAction SilentlyContinue) {
  Write-Host "Arena tourne : le fermer avant d'installer (la DLL est verrouillée)."; exit 1
}

New-Item -ItemType Directory -Force $Dest | Out-Null
Copy-Item $dll $Dest -Force
Write-Host "Plugin  -> $Dest\Texte2Graff.dll"

$font = Get-ChildItem -Path $repo, $root -Filter "union_gothic*.ttf" -ErrorAction SilentlyContinue | Select-Object -First 1
if ($font) {
  Copy-Item $font.FullName $Dest -Force
  Write-Host "Police  -> $Dest\$($font.Name)"
} else {
  Write-Host "Union Gothic introuvable : seule la police Industrielle sera disponible."
}
Write-Host "Relancer Arena : la source s'appelle « Texte2Graff » (onglet Sources)."
