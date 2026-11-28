# NoLimit

Application Windows native C++20 de computer vision : fenêtre transparente Win32, rendu DX11/DirectComposition et interface Dear ImGui. Aucun interpréteur Python n'est utilisé à la compilation de ce projet ni à l'exécution.

## Démarrage immédiat

Après le build, ouvrir `out/build/mingw-release/NoLimit.exe` ou le dossier portable `out/NoLimit-mingw-release/NoLimit.exe`. Conserver les DLL à côté du binaire. Échap ou le bouton Quit ferme l'application. La bande supérieure permet le déplacement et les bords permettent le redimensionnement.

```powershell
.\scripts\run.ps1
.\scripts\run.ps1 -Source .\assets\demo.bmp
.\scripts\run.ps1 -Source .\assets\demo.mp4
```

L'interface affiche les FPS, les durées CPU de capture, d'inférence et de rendu, ainsi que l'âge de la trame. Position et Size modifient le premier rectangle en direct. Les autres rectangles sont définis dans `assets/demo.json`, copié à côté de l'exécutable lors du build.

Les contours jaunes correspondent à un détecteur de démonstration déterministe. Aucun modèle YOLO n'est encore intégré. Le fichier source est effectivement décodé et envoyé au thread d'inférence ; la phase 1 affiche les détections et rectangles, sans aperçu de l'image.

## Compiler et tester

Configuration principale prévue : Windows 10/11 x64, MSVC avec outils C++20 et SDK Windows, CMake >= 3.25, Ninja et vcpkg. Depuis un terminal développeur **x64** Visual Studio :

```powershell
$env:VCPKG_ROOT='D:\dev\vcpkg'
$env:NINJA_EXE='D:\dev\ninja\ninja.exe'
.\scripts\build.ps1 -Preset msvc-release
# ou msvc-debug
```

vcpkg doit déjà être amorcé avec `bootstrap-vcpkg.bat -disableMetrics`. Le manifeste fixe le registre de dépendances à un commit précis ; la configuration utilise le toolchain vcpkg. Les scripts acceptent aussi -VcpkgRoot, -CMakeExe et -NinjaExe.

Sur la machine initiale, MSVC et le SDK Visual Studio sont absents. Conformément au choix d'utiliser l'outillage existant, le build et les tests ont été exécutés avec **MinGW64 GCC 15.2.0 x64**, CMake et Ninja sous Windows natif. Le preset MSVC est fourni mais n'a pas été validé ici.

```powershell
$env:MINGW_ROOT='D:\Other\MSYS2\mingw64'
$env:VCPKG_ROOT='D:\NoLimit-tools\vcpkg'
$env:NINJA_EXE='D:\NoLimit-tools\ninja\ninja.exe'
.\scripts\build.ps1 -Preset mingw-release
```

Les outils portables installés pour cette initialisation se trouvent dans D:\NoLimit-tools ; le script les détecte automatiquement à cet emplacement. Aucune modification globale du PATH n'est requise.

Les tests GoogleTest vérifient concurrence, annulation, propagation d'erreurs, mesures, images WIC, vidéo MP4 et fin de flux, ONNX Runtime et pixels DX11 via WARP. Un test applicatif complète la suite sur le GPU disponible avec 120 images et produit `smoke-report.json` dans le répertoire du binaire.

```powershell
.\out\build\mingw-release\NoLimit.exe --smoke-test --frames 120 --report .\out\rapport.json
.\out\build\mingw-release\NoLimit.exe --source .\assets\demo.mp4 --frames 180
.\out\build\mingw-release\NoLimit.exe --warp --smoke-test --frames 120
.\scripts\package.ps1
```

Le paquet contient les DLL applicatives et MinGW nécessaires. La DLL officielle ONNX Runtime utilise le runtime Microsoft Visual C++ : si celui-ci est absent sur une autre machine, installer le Redistributable Visual C++ x64 officiel. Les codecs vidéo disponibles dépendent de Windows ; le MP4 H.264 fourni a été validé sur cette machine. Aucun codec tiers n'est requis pour les images.

## Structure et extension

- `include/NoLimit/{Core,Capture,Inference,Renderer,UI,Profiling}` : contrats publics.
- `src/` : implémentations par module et assemblage App.
- `tests/` : tests unitaires et d'intégration natifs.
- `assets/` : configuration, image BGRA 64×48, vidéo H.264 de 12 images et modèle ONNX Identity minimal.
- `ports/onnxruntime/` : overlay vcpkg du paquet natif CPU officiel 1.23.2, SHA512 vérifié ; aucune reconstruction lourde du runtime.
- `tools/` : générateurs de fixtures de développement, sans Python.
- `docs/architecture.md` : dépendances, threads, propriété, mesures et contrat YOLO.

Les fichiers ONNX et MP4 fournis sont des fixtures synthétiques générées localement. Pour régénérer la vidéo, construire explicitement la cible NoLimitGenerateVideo puis lui passer le chemin du MP4 à créer. Le modèle Identity est régénéré par tools/generate-model-fixture.ps1.

Les coordonnées des détections sont exprimées en pixels de l'image source ; App les met à l'échelle vers la fenêtre. IDetector reçoit une trame BGRA et remplit un tableau de résultats borné, sans dépendance à Win32 ou au moteur de rendu. L'intégration YOLO devra ajouter son prétraitement, son exécution ORT et sa NMS.

## Limites de la phase 1

L'inférence CPU officielle est préparée ; les fournisseurs GPU d'inférence viendront ensuite. Le rendu utilise déjà le GPU. Les métriques actuelles sont des temps CPU et l'âge de trame avant soumission, pas une latence physique écran. Les sources enregistrées privilégient la simplicité de validation ; le décodage zéro-copie et une source de capture GPU sont des évolutions futures.

Sources officielles : [DirectComposition / swap chain](https://learn.microsoft.com/windows/win32/api/dxgi1_2/nf-dxgi1_2-idxgifactory2-createswapchainforcomposition), [Media Foundation Source Reader](https://learn.microsoft.com/windows/win32/medfound/processing-media-data-with-the-source-reader), [ONNX Runtime C++](https://onnxruntime.ai/docs/get-started/with-cpp.html).
