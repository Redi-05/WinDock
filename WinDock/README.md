# WinDock v0.1.1

Dock minimaliste pour Windows 11, en Win32 natif.

## Compilation

Dans VS Code, ouvre un terminal PowerShell puis execute :

```powershell
& "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\Launch-VsDevShell.ps1" -Arch amd64
```

Puis :

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
.\build\Release\WinDock.exe
```

## Applications epinglees

Ajoute les chemins d'executables dans `pinned.txt`, un par ligne.

## Fonctionnement

- La barre des taches native est masquee au demarrage.
- Une zone invisible de 3 pixels en bas revele le dock.
- Le dock affiche les applications epinglees et ouvertes.
- Le survol grossit les icones autour du curseur.
- Le survol d'une application ouverte affiche des previews DWM.
- Le clic droit ouvre un menu contextuel.
- La fermeture propre restaure la barre des taches native.

## Corrections v0.1.1

- Renommage de `small` en `smallIcon` pour eviter le conflit avec le type Windows `small`.
- Ajout de `windowsx.h` pour `GET_X_LPARAM` et `GET_Y_LPARAM`.
- Definition de `WINVER` et `_WIN32_WINNT` pour `TPM_NOANIM`.
- Conversion explicite des types `LONG` en `int` pour `std::min` et `std::max`.
- Suppression des redefine warnings liees a `WIN32_LEAN_AND_MEAN` et `NOMINMAX`.
