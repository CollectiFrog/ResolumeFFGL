<#
  Compile Texte2Graff dans Docker, sans outil installé sur Windows (Docker Desktop suffit).

  .\tools\build.ps1                       # build par défaut (preset win64, une fois le projet CMake en place)
  .\tools\build.ps1 -Cmd "bash tools/check-toolchain.sh"
  .\tools\build.ps1 -Shell                # shell interactif dans le conteneur
#>
param(
  [string]$Cmd = "",
  [switch]$Shell
)
# PowerShell 5.1 : docker écrit sa progression sur stderr ; on juge sur le code de retour, pas sur stderr.
$ErrorActionPreference = "Continue"
$root  = Split-Path -Parent $PSScriptRoot
$image = "texte2graff-build"

docker build -t $image (Join-Path $root ".devcontainer")
if ($LASTEXITCODE) { exit $LASTEXITCODE }

$run = @("run", "--rm", "-v", "${root}:/work", "-v", "texte2graff-linux:/work/build/linux", "-w", "/work")
if ($Shell) {
  docker @run -it $image bash
} else {
  if (-not $Cmd) { $Cmd = "cmake --preset win64 && cmake --build --preset win64" }
  docker @run $image bash -lc $Cmd
}
exit $LASTEXITCODE
