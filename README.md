# NoLimit — Overlay Studio

Application native Windows C++20 de détection ONNX, avec un overlay DirectX 11/DirectComposition et une interface de réglages dans Chrome.

## Lancer

Ouvrir **NoLimit.exe à la racine du projet**. L'application lance l'overlay et ouvre son tableau de bord local, normalement à http://127.0.0.1:9876.

- **F8** ouvre à nouveau l'interface web.
- **Ctrl+Alt+Q** ferme NoLimit.
- NoLimit.url contient l'adresse de l'instance active si le port habituel est déjà occupé.
- Les dossiers `runtime/` et `models/` accompagnent le .exe. Les réglages et journaux sont dans `data/`.
- Aucun Python ni Node n'est nécessaire à l'exécution.

La vidéo reste lue par le navigateur ou un lecteur. Placer le tableau de bord sur l'autre écran pour garder la vidéo visible sur l'écran capturé.

## Interface web

**ESP** est le nom du panneau de personnalisation de l'overlay :

- couleur, épaisseur et transparence des boxes ;
- rectangle complet ou coins uniquement ;
- effet rainbow et vitesse ;
- remplissage discret et intensité ;
- style indépendant des têtes, après association à une classe du modèle ;
- affichage et couleur du compteur FPS ;
- ambiances Classique, Néon et Rainbow.

L'aperçu est une illustration du style, clairement identifié comme une simulation. Les compteurs et diagnostics viennent de l'application native.

Les réglages sont appliqués au moteur en direct et sauvegardés dans data/nolimit.settings.json. Les changements de style ne rechargent pas le modèle. Les modifications de modèle, de source, d'écran, de fournisseur CPU/GPU ou de format reconstruisent le pipeline.

L'onglet **Détection** permet de charger un modèle par chemin local ou par import depuis le navigateur, de choisir son format et de régler confiance, NMS, classe et anti-clignotement.

L'onglet **Système** permet de sélectionner l'écran fixe, de charger un média local et d'afficher l'état du moteur. Les imports restent sur ce PC et sont limités à 256 Mo par fichier.

L'overlay n'affiche plus de panneau de réglages natif : il dessine les boxes et le compteur uniquement. Dear ImGui est conservé pour le rendu GPU du texte.

## Classes de tête

Le fortnite.onnx fourni possède deux classes sans noms dans ses métadonnées. Le panneau permet d'associer la classe 0 ou 1 à la tête. Sans association, les détections utilisent le style général des boxes. Aucune tête n'est déduite artificiellement d'une box de corps.

Le fichier fourni est compatible YOLOv5 brut, entrée RGB float32 [batch,3,640,640], sortie effective [1,25200,7].
SHA256 : 6E714C9B05E13D3FC4E59B1151970B055D8F412B9423BD840D4F95942B583370.
Il est conservé localement et ignoré par Git ; sa licence doit être confirmée avant redistribution.

## Compilation et distribution

Windows x64, C++20, CMake >=3.25, Ninja et vcpkg. Le build validé sur cette machine utilise MinGW64 GCC 15.2.0. Les presets MSVC x64 sont fournis, mais MSVC n'est pas installé ici.

Depuis PowerShell :

    .\scripts\build.ps1 -Preset mingw-release
    .\scripts\package.ps1

Le build dépose automatiquement NoLimit.exe à la racine et le moteur, ses DLL et ressources dans runtime/. Les fichiers web sont actualisés même sans recompilation C++.

Pour MSVC, utiliser un terminal développeur x64 et le preset msvc-release. Les variables VCPKG_ROOT, NINJA_EXE et MINGW_ROOT permettent de choisir les outils. Les outils portables locaux sont dans D:\NoLimit-tools.

La distribution utilise ONNX Runtime DirectML 1.24.4 et DirectML 1.15.4. Le serveur HTTP local utilise cpp-httplib sans ses fonctionnalités de compression ni TLS superflues pour cette liaison loopback. Il ne s'écoute que sur 127.0.0.1.

## Options utiles

    NoLimit.exe --no-browser
    NoLimit.exe --screen --monitor 2
    NoLimit.exe --source C:\Videos\test.mp4 --model models/fortnite.onnx --format yolov5
    NoLimit.exe --cpu
    NoLimit.exe --windowed --demo --smoke-test --frames 120
    NoLimit.exe --web-port 9877

Les options explicites de moteur prennent le pas sur les préférences enregistrées. Les smoke tests ne lisent ni ne sauvegardent les préférences et n'ouvrent pas de navigateur.

## Architecture et vérification

Modules séparés Core, Capture, Inference, Renderer, UI, Profiling et Aiming ; App assemble les threads. La capture, l'inférence, le rendu et le serveur HTTP sont dissociés. Les JSON et sauvegardes sont traités côté serveur ; les échanges avec le rendu utilisent des verrous non bloquants.

La suite de tests couvre : concurrence, sources WIC/Media Foundation/DXGI, pixels sur les écrans paysage et portrait, ONNX CPU/GPU, prétraitement SIMD comparé à la référence, formats YOLO, suivi et expiration, NMS, API locale, sauvegarde, FOV, rendu GPU et lanceur déployé. Le test d'intégration du Workshop vérifie aussi les modèles effectivement chargés et la récupération après erreur.

Le tableau de bord a été inspecté dans Chrome et la réception des réglages par le moteur a été confirmée. Ces tests ne mesurent pas la précision du modèle sur des annotations Fortnite.

La capture actuelle transfère les pixels GPU vers la mémoire CPU avant le prétraitement ; elle n'est pas zéro-copie. Les FPS jaunes mesurent le rendu ; la cadence d'inférence et les temps CPU sont indiqués séparément dans le tableau de bord.

L'application utilise des API Windows documentées et ne modifie aucun autre processus.

## Workshop, FOV et performances

Dans l'onglet local ouvert par F8, le Workshop sélectionne les modèles Fortnite et Robrun et affiche le modèle réellement actif, son empreinte, sa version et les erreurs de chargement. Un chargement échoué conserve l'ancien moteur. Robrun v1 est disponible comme modèle expérimental, sans remplacement automatique de votre sélection.

Le panneau ESP propose un cercle FOV purement visuel : activation, rayon, couleur, épaisseur et opacité. Les réglages sont sauvegardés. Le panneau Système expose les étapes du pipeline, les percentiles de latence, CPU, RAM et VRAM. Le bouton « Appliquer le profil équilibré » applique les nouveaux réglages conseillés, dont la confiance 0,50 ; vos anciennes préférences ne sont pas écrasées.

Mesures, diagnostic Robrun et limites : [rapport technique](dev/docs/performance-2026-11-29.md). Dataset, réentraînement et précision encore limitée des têtes : [rapport Robrun](training/robrun/README.md).

## Organisation des fichiers

- `src/native/` : code C++ et en-têtes publics, séparés par module.
- `src/web/` : interface locale ; `src/assets/` : démos et fixtures.
- `dev/` : tests, outils, documentation, auxiliaires CMake et ports vcpkg.
- `scripts/` : compilation, lancement et distribution.
- `models/` : catalogue et poids locaux ; `training/` : préparation et entraînement hors moteur.
- `runtime/` : moteur, DLL et ressources déployées automatiquement.
- `data/` : réglages, médias importés, journaux et rapports utilisateur.
- `out/` : compilation, distributions et résultats de vérification.

Les fichiers CMake et vcpkg restent à la racine pour les outils standards.
`runtime/`, `data/` et `out/` sont ignorés par Git.
Le lanceur natif `NoLimit.exe` transmet les arguments et le code de retour au moteur dans `runtime/`.
Aucune dépendance Python n'est nécessaire au lancement de l'application.

Les décisions de rangement sont décrites dans [organisation](dev/docs/layout.md).

Pour vérifier les menus dans Chrome sans modifier les réglages réels, lancer
NoLimit puis `node dev/tests/WebNavigation.cjs`. Cet outil de développement
utilise `playwright-core`, installé séparément avec
`npm install --prefix out/browser-check playwright-core --no-audit --no-fund`.
Si Node est disponible, CTest vérifie également la syntaxe de l'interface avec
le test `web_script_syntax`.

### Raccourcis et options de visée

Les fonctions de visée sont désactivées par défaut ; la sélection est sur
« Désactivé » et les raccourcis ne sont pas affectés sur une installation neuve.
Les paramètres d'affichage et de détection restent indépendants.

Dans le panneau Tiger Bot, le champ ou « Définir » capture une touche clavier ou un bouton
souris, y compris les boutons latéraux. Échap annule, « Effacer » retire la touche.
Les deux raccourcis sont indépendants : maintenir l'un des deux suffit après
activation explicite de la visée et choix d'un mode de sélection. Sans touche
affectée ou maintenue, le moteur reste inactif. Relâcher la touche ou désactiver
la visée réinitialise le mouvement. Le critère de sélection, l'alignement et les
décalages sont appliqués dans le repère de l'overlay.

Le suivi permanent, Sticky Aim et le choix de trajectoire n'étaient pas
implémentés dans le moteur ; leurs commandes sont indiquées comme indisponibles.
Le backend MAKCU est maintenant disponible en USB série : choisissez le port puis « Tester MAKCU · 3 mouvements ». Le test identifie le boîtier avec km.version() avant d’envoyer trois km.move, à 4 000 000 ou 115 200 bauds. Aim Assist doit être désactivé pendant le test. La connexion reste ouverte pour le backend MAKCU ; après redémarrage, utilisez le test pour reconnecter le boîtier. Aucun repli Win32 n'est utilisé pour ce test. Protocole : https://makcu.com/en/api/.

`node dev/tests/WebBindings.cjs` vérifie les commandes du navigateur contre une
instance native isolée : affectation, souris, annulation, effacement, sélection,
curseurs et sauvegarde après redémarrage. Ce test ne génère aucun mouvement ni
clic système et laisse la visée désactivée.

### Style du code natif

`.clang-format` définit le format C++ partagé. Le module Aiming sépare configuration,
calcul pur et accès matériel ; ses paramètres ne dépendent pas des composants UI.
Voir [architecture](dev/docs/architecture.md) pour les responsabilités et les flux.

## Tracking AimBuddy et licence

Based on [AimBuddy](https://github.com/1337Xcode/AimBuddy), commit
9a5987ea4a6e7b0f437b4323f2172d77d234cc1e. Le moteur Aim est désormais son cœur
C++ original, adapté à la sortie MAKCU ; capture et inférence NoLimit conservées.
[Provenance, dépendances et limites](src/third_party/aimbuddy/README.md).

Cette version dérivée est soumise à l’AimBuddy Community Free Use License v1.0
([LICENSE](LICENSE)) : gratuité, attribution et même licence, sans usage commercial.
Les bibliothèques tierces gardent leurs propres licences.
