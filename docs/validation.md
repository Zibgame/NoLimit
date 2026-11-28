# Validation de la phase 1

Validation exécutée le 28 novembre 2026 sur Windows x64.

## Environnement de compilation

- MinGW64 GCC 15.2.0 existant : D:\Other\MSYS2\mingw64.
- CMake 3.31.8, Ninja 1.12.1 et vcpkg : D:\NoLimit-tools.
- C++20, Release, Ninja, triplet x64-mingw-dynamic.
- Registre vcpkg fixé au commit ba33ef1a2fb3c6519e819cd767bb8fd1677f1323.
- ONNX Runtime CPU officiel 1.23.2 par overlay, SHA512 vérifié.

MSVC et le SDK Visual Studio sont absents. Après échange avec l'utilisateur, la validation utilise MinGW64 existant. Les presets MSVC x64 restent fournis et devront être validés sur une machine équipée.

## Compilation

scripts/build.ps1 a exécuté la configuration CMake, la compilation et CTest avec succès. Journal : out/build-final.log. L'outillage n'a pas été ajouté au PATH global.

## Tests

14/14 tests CTest réussis, y compris le test applicatif de 120 images. La suite a aussi réussi avec un PATH réduit à Windows, après copie des DLL MinGW à côté des exécutables.

Les tests couvrent la politique de dernière trame, le transfert concurrent cohérent, l'annulation, les métriques déterministes, la lecture WIC, la lecture MP4 H.264 et ses 12 images, les erreurs de source, le modèle ONNX Identity, le pipeline et les pixels DX11 via WARP (alpha, coordonnées, rognage et prémultiplication).

## Exécution du paquet

Le dossier out/NoLimit-mingw-release a été exécuté avec le PATH réduit à Windows :

- Source MP4, GPU matériel, 180 images de rendu : code retour 0 ; 12 images capturées et traitées, 0 perte.
- Repli WARP, 120 images : code retour 0.
- Alpha transparent et pixel de rectangle vérifiés dans les deux essais.

Rapports : out/video-smoke-report.json, out/warp-smoke-report.json et out/build/mingw-release/smoke-report.json.

Le test matériel synthétique a observé environ 240 FPS sur cette machine. Ce chiffre concerne des rectangles et un détecteur de démonstration sans réseau neuronal. L'âge final de la trame vidéo continue à augmenter après la fin du fichier, puisque la dernière détection reste affichée.

## Limites de vérification

Le helper computer-use n'a pas démarré (erreur de répertoire de travail non valide). Aucune inspection visuelle humaine ou automatisée par screenshot n'est donc revendiquée. La validation du rendu repose sur des lectures de pixels du backbuffer DX11 et sur l'exécution applicative.

Les mesures de rendu sont CPU ; aucune latence physique de l'écran ni durée GPU n'est mesurée. Le GPU d'inférence et l'intégration YOLO ne font pas partie de cette phase.
