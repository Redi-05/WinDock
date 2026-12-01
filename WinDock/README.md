# WinDock v0.2

Dock minimaliste pour Windows 11, en Win32 natif.

## Changements v0.2

- Code separe en plusieurs fichiers.
- Process de garde pour restaurer la barre des taches si WinDock est tue.
- Dock a emplacements fixes : les icones ne debordent plus.
- Animation de glissement plus stable.
- Icones 256 px et rendu GDI+ haute qualite.
- Etats visibles : epinglee non ouverte, ouverte, active.
- Menu contextuel avec fermeture normale et kill.
- Work area etendue apres masquage de la taskbar pour les fenetres plein ecran.

## Compilation

```powershell
& "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
.\build\Release\WinDock.exe
```

## Applications epinglees

Ajoute les chemins dans `pinned.txt`, un par ligne.

## Restauration de la taskbar

WinDock lance un petit processus de garde. Si `WinDock.exe` est tue, le garde restaure la taskbar et la work area. Si le garde est tue, WinDock le relance.

Si les deux processus sont tues en meme temps, relancer WinDock puis le fermer normalement restaure la taskbar.
