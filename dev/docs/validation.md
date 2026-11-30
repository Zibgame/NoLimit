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

## Mise à jour overlay

Compilation Release MinGW64 réussie ; 16/16 tests passent, journal out/build-overlay.log.

Le test Window vérifie les limites exactes du moniteur, la taille du client, les styles de passage des clics et de non-activation, le maintien au-dessus des fenêtres lors du passage en interaction, puis la restauration des dimensions et styles initiaux. Un test applicatif de 120 images confirme le plein écran 1920×1080 sur GPU, l'alpha et un pixel de rectangle. Rapport : out/build/mingw-release/overlay-smoke-report.json.

Le helper computer-use reste indisponible (répertoire de travail non valide). La validation repose sur les API Win32 et le backbuffer ; aucune inspection visuelle du bureau composé ni manipulation physique du navigateur n'est revendiquée.

## Modèle fourni, capture DXGI et inférence réelle

Le fichier C:\Users\faniz\Downloads\best.onnx est copié dans models/best.onnx et ignoré par Git.
SHA256 : 6E714C9B05E13D3FC4E59B1151970B055D8F412B9423BD840D4F95942B583370.
Taille : 83 540 296 octets. Entrée float32 [batch,3,640,640] ; sortie effective [1,25200,7].
Le contrat est compatible YOLOv5 brut à deux classes. Aucun nom de classe n'est présent dans les métadonnées.

ONNX Runtime a été remplacé par le paquet natif officiel DirectML 1.24.4, avec Microsoft.AI.DirectML 1.15.4 ; les deux archives sont figées et vérifiées par SHA512. Aucun environnement Python n'a été ajouté.

Compilation Release MinGW64 réussie et 23/23 tests passent. Journal : out/build-yolo-final.log. Les nouveaux tests vérifient le letterboxing, la conversion RGB planaire normalisée, la récupération de coordonnées, objectness × score YOLOv5, la NMS par classe, les formats v8 et xyxy, les entrées invalides, la capture réelle du moniteur et son arrêt. L'essai topmost a révélé une instabilité ; son maintien est désormais assuré dans WM_WINDOWPOSCHANGING, et le test de restauration passe.

Deux tests conditionnels exécutent le modèle fourni :
- CPU avec la fixture WIC : 240 images rendues, 7 inférences, environ 142 ms pour le dernier detect().
- Capture écran réelle et DirectML sur l'unique GPU matériel détecté, NVIDIA GeForce GTX 1660 Ti : 480 images rendues, 50 inférences, environ 33 ms pour le dernier detect(), capture environ 4 ms et rendu proche de 240 FPS.

Rapports : out/build/mingw-release/model-cpu-report.json et screen-model-report.json.
Le remplacement des trames en attente est volontaire : le compteur de pertes indique une capture plus rapide que l'inférence.

Ces tests valident l'exécution complète du graphe et du pipeline. Ils n'évaluent pas la précision du modèle sur des joueurs Fortnite ; aucune référence annotée n'a été fournie. Un compteur nul sur un bureau ou une image synthétique est un résultat valide. Les captures d'écran sont utilisées en mémoire et ne sont pas envoyées à un service.

Le helper computer-use reste indisponible. La transparence est vérifiée par lecture du backbuffer, et la géométrie et les styles par les API Win32. Aucune inspection visuelle indépendante du bureau composé n'est revendiquée.

## Stabilité et deux moniteurs

Deux écrans ont été identifiés : principal DISPLAY2, 1920×1080 à (0,0), et DISPLAY1 en portrait, 1080×1920 à (1920,-661). Leur sélection est désormais explicite et épinglée ; elle ne dépend pas de la souris. Le retour en plein écran utilise également ce moniteur.

Le chemin DXGI ignore les mises à jour de pointeur seul (LastPresentTime=0). Référence : https://learn.microsoft.com/windows/win32/api/dxgi1_2/ns-dxgi1_2-dxgi_outdupl_frame_info.

Compilation Release MinGW64 sans avertissement dans le journal final out/build-stability-final.log. 30/30 tests CTest réussis :
- positions, dimensions et maintien de la sélection sur chacun des deux moniteurs ;
- rendu de régions rouges et vertes dans notre fenêtre, suivi de leur lecture dans la capture du bureau aux positions attendues, sur le moniteur paysage et le moniteur portrait ;
- maintien bref de rectangles, expiration non prolongée par les résultats vides, activation/désactivation et remise à zéro en changeant de moniteur ;
- score maximal sous le seuil, redimensionnement étiré et récupération des coordonnées ;
- cadence d'inférence indépendante des répétitions de rendu ;
- CPU et DirectML sur exactement la même image capturée, avec vérification des scores et des boîtes à confiance élevée.

Sur un premier essai de comparaison, les scores maximaux CPU et GPU étaient tous deux 0,798467. Cette concordance ponctuelle vérifie le chemin de calcul, pas la précision sémantique du modèle.

Le test applicatif --monitor 2 a aussi réussi : capture (1920,-661), surface 1080×1920, environ 36 inférences/s. Rapport : out/build/mingw-release/monitor2-stability-report.json. Le test principal distingue environ 240 FPS de rendu et 31,5 nouvelles inférences/s.

L'inspection de pixels du bureau composé est maintenant couverte par notre test natif ; aucune automatisation du navigateur ou du déplacement physique de la souris n'a été effectuée. Le symptôme exact « déplacer seulement la souris sur le second écran » n'a donc pas été reproduit automatiquement. La précision sur joueurs Fortnite reste à mesurer sur des images annotées.

## Tableau de bord web local — 29 novembre 2026

Compilation Release MinGW64 réussie, sans avertissement dans out/build-web-final.log. 39/39 tests CTest passent, dont les neuf nouveaux tests de configuration HTTP, validation atomique, restrictions Host/Origin/CSRF, persistance, import de modèle, actions natives, calcul rainbow et pixels du rendu coins/remplissage. Les tests existants de capture, CPU et DirectML restent réussis. MSVC n'est pas installé sur cette machine et n'a pas été testé.

La syntaxe de web/app.js est vérifiée avec node --check, uniquement comme outil de développement. Le build final synchronise les assets même lorsqu'aucun fichier C++ ne change. Les empreintes SHA256 du binaire racine et du binaire construit sont identiques ; les trois copies de app.js (source, build et package) correspondent.

Le helper de capture a pu démarrer après restauration du répertoire de travail initial manquant. Le tableau de bord a été inspecté visuellement dans une fenêtre Chrome native : disposition, simulation explicitement étiquetée, connexion et télémétrie. Des changements effectués dans la session Chrome active ont été observés dans l'API avec revision == appliedRevision et sans erreur du moteur. Aucun clic supplémentaire n'a été injecté pendant les interactions de l'utilisateur. Les refus de démarrage du helper mentionnés dans les phases précédentes ne s'appliquent donc plus à cette vérification.

Le package out/NoLimit-mingw-release.zip contient les assets web et les dépendances natives. Le serveur actif est celui de NoLimit.exe, pas un serveur de développement séparé. La précision sémantique des classes et du modèle reste indépendante de cette validation d'interface.

## Optimisation, modèles et FOV — validation finale du 29 novembre 2026

Correction ultérieure du changement de modèle en capture écran : le chargement candidat créait une seconde duplication DXGI du même écran dans le même processus, refusée avec E_INVALIDARG. Le chargement conserve désormais la capture et remplace seulement le détecteur après arrêt/jonction de son thread d'inférence. Les résultats de l'ancien détecteur sont vidés et la dernière image est retraitée, même si le bureau reste statique. Les 46 tests repassent ; tools/check_screen_switch.py confirme en capture DXGI réelle trois bascules Fortnite/Robrun avec empreintes et générations vérifiées, sans remise à zéro de la capture. Rapport : out/benchmarks/screen-switch-integration.json. Le test Workshop sur média enregistré reste réussi.

46/46 CTests passent dans out/tests-final-heartbeat.log. Le contrat de capture inchangée est opt-in : la régression détectée par le test des pixels sur les deux écrans a été corrigée sans supprimer ni affaiblir ce test. Les tests ajoutés couvrent prétraitement SSE2 contre référence scalaire, formats YOLO, prédiction et expiration, configuration FOV et pixels du cercle GPU.

Le test d'intégration native tools/check_workshop.py réussit : changement réel Fortnite/Robrun/v1, format inféré, génération et empreinte de session, réglages acquittés, erreur de fichier ONNX ou média et conservation de l'ancienne session. Il utilise out/qa-integration et ne remplace pas les préférences utilisateur à la racine. Rapport : out/benchmarks/workshop-integration.json.

La syntaxe JavaScript est vérifiée. Le Workshop et les transitions ont été inspectés visuellement dans le navigateur ; la simulation n'est pas utilisée comme preuve d'inférence. Le benchmark natif et celui du pipeline utilisent un exécutable antérieur préservé, la même image et des rapports JSON. Résultats et limites : performance-2026-11-29.md.

Robrun v1 est entraîné et exporté, puis réellement exécuté par DirectML dans l'intégration native. Sa précision est évaluée séparément sur les ensembles validation/test ; les têtes restent insuffisantes. training/robrun/README.md décrit les 147 images, les divisions par scène, la comparaison v0/v1 et l'absence de revue humaine indépendante des annotations.
## Rangement du projet (29 novembre 2026)

Les chemins des sections historiques ci-dessous précèdent le rangement :
`tools` est désormais `dev/tools`, `web` est `src/web` et les données du
déploiement sont dans `data`. Le lanceur et le moteur sont deux binaires distincts.
47 tests CTest passent après déplacement des sources. Les intégrations Workshop
et changement de modèle en capture DXGI passent dans des déploiements isolés.
`dev/tools/check_distribution.py` vérifie aussi un déplacement dans un dossier
avec espaces, un lancement depuis C:/Windows, la lecture et sauvegarde des réglages,
les ressources HTTP, un argument Unicode avec espaces et les codes de retour 0/1.
Les rapports sont conservés dans `out/benchmarks`.

