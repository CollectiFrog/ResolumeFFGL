# Texte2Graff

Source FFGL pour Resolume Arena 7.23 : un texte devient un tag à la bombe peint en direct sur le mur projeté.
Presta Collecti'FROG, Ubu (Rennes), soirée Techno Cambrousse, nuit du 8 janvier 2027.

- Brief : [docs/BRIEF.md](docs/BRIEF.md)
- Maquette de référence (artefact claude.ai, privé) : https://claude.ai/artifact/3wmwk2cPTqHXLic85gRwCc

## État

Étape 2 : interface V1 proposée ([INTERFACE.md](INTERFACE.md)), maquette v2 publiée (source : [maquette/index.html](maquette/index.html)).

À venir : `ARCHITECTURE.md`, le plugin (CMake), le mode de test et la checklist de validation.

## Compiler

Rien à installer sur Windows à part Docker Desktop : la compilation se fait dans un conteneur Debian ([.devcontainer/Dockerfile](.devcontainer/Dockerfile)).

- **Cible Arena** : DLL Windows x64 cross-compilée avec MinGW-w64 (threads posix), liée en statique. Elle n'importe que `KERNEL32.dll` et `msvcrt.dll`.
- **Tests du cœur** : compilation Linux native (gcc 12, clang 14), avec ASan et UBSan.

Depuis un terminal, à la racine de `Texte2Graff`. Le lanceur `build.cmd` contourne la politique d'exécution de PowerShell sans la modifier :

```powershell
tools\build.cmd                                      # build (une fois le projet CMake en place)
tools\build.cmd -Cmd "bash tools/check-toolchain.sh" # vérifie la chaîne de compilation
tools\build.cmd -Shell                               # shell dans le conteneur
```

Si les scripts locaux sont autorisés (`Set-ExecutionPolicy -Scope CurrentUser RemoteSigned`), `.\tools\build.ps1` s'utilise directement, avec les mêmes options.

Ou dans VS Code : « Reopen in Container », avec l'extension Dev Containers ([.devcontainer/devcontainer.json](.devcontainer/devcontainer.json)).

Plan B si Arena refuse la DLL MinGW : clang-cl et les en-têtes MSVC (`xwin`), dans le même conteneur.

## Polices

- Relief SingleLine (isdaT), SIL OFL 1.1 : licence dans [maquette/OFL-ReliefSingleLine.txt](maquette/OFL-ReliefSingleLine.txt).
- Union Gothic (Matthew Hinders-Anderson) : licence CC non commerciale. Elle n'est pas embarquée ; le fichier reste sur la machine de régie. À ne pas pousser sur un dépôt public.
