# Architecture de NoLimit

L'exécutable App assemble les modules ci-dessous, avec une cible CMake par module.

| Module | Responsabilité | Dépendances internes |
| --- | --- | --- |
| Core | Trames BGRA, résultats bornés, boîtes de transfert, RAII Windows | aucune |
| Capture | IFrameSource, images WIC, vidéos Media Foundation | Core |
| Inference | IDetector, DemoDetector, environnement ONNX Runtime | Core |
| Renderer | HWND, swap chain DXGI, DirectComposition, rectangles DX11 | Core |
| UI | Serveur HTTP local, configuration web et affichage Dear ImGui | Core, Renderer, Profiling, Aiming |
| Aiming | Sélection de cible, trajectoire et adaptateur de sortie | Core |
| Profiling | FPS, temps CPU et âge de trame | Core |

App possède les threads, orchestre les modules et traite configuration, erreurs et fermeture.

## Threads et propriété

1. Capture : appartement COM MTA, création/lecture/destruction de sa source sur ce thread.
2. Inférence : un détecteur exclusivement possédé par ce thread.
3. Thread principal : messages Win32, contexte immédiat DX11, DirectComposition et Dear ImGui.

Capture → LatestMailbox<Frame> → Inférence → LatestMailbox<DetectionBatch> → Rendu.

Chaque mailbox contient au maximum un élément. Une publication remplace une trame non consommée ; le compteur de pertes correspond à ces remplacements. Le transfert par échange recycle les buffers et le mutex établit la visibilité mémoire. Les verrous ne couvrent ni décodage, ni inférence, ni rendu. Cette politique privilégie la fraîcheur des images à leur traitement exhaustif.

Les résultats utilisent un tableau de 256 détections. Les rectangles de configuration et de rendu utilisent des tableaux fixes. Les buffers d'images se stabilisent après les premières rotations de la mailbox ; un changement de résolution peut réallouer. Le décodeur Windows, ONNX Runtime et Dear ImGui peuvent effectuer leurs propres allocations internes.

Les jthread reçoivent une demande d'arrêt avant leur jointure. Les attentes des mailboxes et de cadence sont interruptibles par stop_token. Un appel synchrone Media Foundation en cours doit finir avant la jointure ; l'arrêt n'a donc pas de garantie de temps réel dur. Les exceptions des workers sont transmises au thread principal.

## Rendu

Fenêtre native à WS_EX_NOREDIRECTIONBITMAP, swap chain composition BGRA double buffer, FLIP_SEQUENTIAL et alpha prémultiplié. Un objet d'attente DXGI avec latence maximale de 1 limite les images soumises en avance ; Present(1,0) suit la cadence du bureau. Le GPU matériel est préféré ; WARP est un repli explicite et indiqué dans l'interface.

Les contours sont quatre régions ClearView de D3D11.1 : aucune génération de shader ni allocation de vertex pour les rectangles. Les couleurs sont prémultipliées et les coordonnées rognées à la surface. Les contours superposés remplacent la couleur précédente ; aucune fusion alpha entre contours n'est demandée. DirectComposition fusionne la surface finale avec le bureau.

La création du backbuffer et son redimensionnement appartiennent exclusivement à Renderer. Le rendu se suspend lorsque la fenêtre est minimisée. Une perte de périphérique est signalée comme erreur ; sa reconstruction automatique est une extension future.

## Mesures

FPS lissé : inverse des intervalles de rendu, moyenne exponentielle (0,1).
Capture : durée CPU de read(), hors attente de cadence du fichier.
Inférence : durée CPU de detect().
Âge de trame : temps monotone depuis la mise à disposition de la trame cadencée jusqu'au début du rendu, incluant les attentes entre threads.
Rendu CPU : préparation et soumission des commandes, hors Present et attente DXGI.

Ces mesures ne constituent pas une latence écran ni un temps d'exécution GPU. Le détecteur de démonstration ne fait aucune inférence neuronale ; ses chiffres ne prédisent pas les performances d'un modèle YOLO.

## Inférence et sources enregistrées

`Inference/YoloDetector.cpp` implémente IDetector avec ONNX Runtime et un fournisseur
DirectML, ou CPU sur demande. Le contrat du modèle détermine les dimensions d'entrée
et le format de décodage. Le prétraitement et la NMS sont dans YoloProcessing ; les
coordonnées sont restituées dans le repère de l'image source. Le Workshop confirme
l'identité de la session chargée ; un changement échoué conserve l'ancien pipeline.

Les sources enregistrées sont sélectionnées avec --source. Les images WIC et les
vidéos Media Foundation servent au test reproductible. Le décodage vidéo utilise
la mémoire CPU ; la capture écran effectue également une copie GPU vers CPU.
L'entraînement Python reste séparé de l'application native et de ses dépendances.

## Module Aim

`AimSettings.hpp` définit la configuration sans dépendre de l'UI. La clé JSON
historique `tiger` et l'alias `ui::TigerBotSettings` sont conservés pour compatibilité.
`TargetSelection.hpp` vérifie les candidats et le point de visée dans le FOV.
En mode FOV (detection_area=1), le calcul de déplacement part du centre de la surface
de rendu, indépendamment du curseur Windows et de son moniteur. Les autres modes
conservent leur référence au curseur.
`AimController` calcule des commandes à partir de détections, de paramètres et d'un
horodatage fourni : aucun accès matériel, clavier ou horloge système dans ce contrôleur.
En mode FOV, `SnapMotion` conduit l'acquisition et le suivi avec une boucle de
poursuite critique, une avance de vitesse et un verrou d'arrivée ; `FovFeedback`
compense les commandes non encore observées avec le gain caméra en pixels par cran.
`HumanizedMovement` reste la trajectoire des modes hors FOV. `MotionOutput` conserve
les fractions et propose une sortie snap à queue légère. `AimingEngine` applique les
commandes via l'adaptateur matériel. Les phases du contrôleur sont nommées ; leurs valeurs publiques restent
compatibles avec le tableau de bord.

Le thread de rendu possède l'état du contrôleur. Le serveur publie des paramètres ;
il ne fait pas évoluer la trajectoire. Les simulations utilisent des graines fixes
et n'envoient aucune commande à la souris. Les équations, unités et limites de
validation sont décrites dans [humanization.md](humanization.md).

## Overlay plein écran

Le mode overlay est une popup couvrant rcMonitor, positionnée avec HWND_TOPMOST. Le mode fenêtre conserve sa position et sa taille pour la restauration. Renderer redimensionne la swap chain au début de l'image suivante.

Le contenu est toujours produit par DirectComposition. WS_EX_LAYERED et SetLayeredWindowAttributes(alpha=255) permettent l'emploi documenté de WS_EX_TRANSPARENT pour transmettre les clics aux applications sous-jacentes ; WS_EX_NOACTIVATE évite de prendre le focus. Les changements de mode d'entrée conservent l'état topmost.

F8 et Ctrl+Alt+Q sont des raccourcis globaux Win32 enregistrés seulement en overlay, puis libérés à la fermeture ou au retour en fenêtre. Un raccourci déjà occupé provoque une erreur explicite et suggère --windowed. F11 reste une touche locale pour laisser le navigateur gérer son propre plein écran quand les clics passent à travers.

Les changements d'affichage et de DPI recalculent les limites du moniteur. Les exceptions des callbacks Win32 sont capturées puis retransmises par pump().

Références : [DirectComposition et fenêtres layered](https://learn.microsoft.com/windows/win32/directcomp/basic-concepts), [passage des clics](https://learn.microsoft.com/windows/win32/winmsg/window-features), [SetWindowPos](https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-setwindowpos).

## Capture écran et YOLO ONNX

App choisit maintenant une source écran par défaut et charge models/best.onnx s'il est présent. Sans modèle, un détecteur vide restitue zéro résultat ; la démonstration simulée nécessite --demo.

Capture possède un device D3D11 sur l'adaptateur du moniteur sélectionné et utilise IDXGIOutputDuplication. Une frame acquise est toujours libérée par RAII, et le mapping de texture de staging est toujours défait. Les rotations du moniteur sont prises en compte lors de la copie BGRA. Une perte d'accès à la duplication provoque sa recréation ; une impossibilité persistante est propagée au panneau. L'attente AcquireNextFrame est bornée à 50 ms et réévalue le stop_token à chaque timeout.

Le chemin actuel transfère les textures GPU vers la mémoire CPU. Les vecteurs sont recyclés par la mailbox ; les allocations se stabilisent après les premiers échanges et peuvent reprendre lors d'un changement de résolution. La mesure de capture live inclut l'attente d'une nouvelle image. Les timestamps de trame correspondent à sa disponibilité CPU.

SetWindowDisplayAffinity(WDA_EXCLUDEFROMCAPTURE) exclut uniquement notre propre HWND, pour que le modèle voie le contenu derrière le panneau et les rectangles. Aucun autre processus n'est ouvert ou modifié.

YoloDetector implémente IDetector. Il possède son environnement ORT, sa session, ses noms d'E/S, son tenseur RGB float32 NCHW et sa sortie préallouée après un warmup. Le letterboxing conserve le rapport d'aspect avec un padding 114 ; le redimensionnement bilinéaire et la conversion BGRA vers RGB sont natifs. Le décodage YOLOv5 multiplie objectness et score de classe, puis applique seuil et NMS par classe, avant de ramener les coordonnées à l'image originale. Les formats YOLOv8/11 brut et xyxy final sont explicitement sélectionnables.

Les réglages de confiance, IoU et classe passent par des atomiques et sont lus une fois par inférence, sans modifier la session en concurrence. Un changement de fichier, de format ou de moteur crée d'abord un détecteur valide, puis arrête l'ancien pipeline et le remplace. Les dialogues de fichiers s'exécutent dans l'appartement STA du thread principal ; la capture conserve son propre appartement MTA.

DirectML utilise le runtime natif ONNX Runtime 1.24.4 et DirectML 1.15.4. La session est séquentielle, la memory pattern est désactivée selon les exigences du fournisseur, et un seul thread appelle Run. Le moteur CPU est explicitement sélectionnable. Les opérations de forme peuvent rester sur CPU même dans une session DirectML ; le libellé GPU ne signifie pas que chaque nœud du graphe est exécuté sur le GPU.

Pour une source écran, les résultats portent l'origine du moniteur. App ajoute cette origine puis retire l'origine écran du client de l'overlay. Il n'y a donc pas d'étirement des coordonnées d'écran vers la fenêtre. Pour les fichiers, l'ancienne mise à l'échelle vers le rendu reste utilisée.

Le maintien topmost est également imposé dans WM_WINDOWPOSCHANGING lorsque le mode overlay est actif ; le mode fenêtre restaure sa position, sa taille et son groupe Z normaux. Les raccourcis et le passage des clics restent indépendants de l'inférence.

L'application n'entraîne pas le modèle. Une future chaîne d'entraînement devra définir les annotations, les classes, les jeux train/validation/test et un export correspondant à l'un des contrats supportés.

## Interface web locale (version actuelle)

Les descriptions des phases précédentes sont conservées ci-dessus comme historique. Les réglages ImGui et les dialogues natifs sont désormais remplacés par le tableau de bord web ; ImGui ne dessine plus que le compteur FPS et un éventuel message d'erreur. F8 ouvre l'interface dans Chrome, sans rendre l'overlay interactif.

UI possède WebControl et un serveur cpp-httplib lié uniquement à 127.0.0.1. Trois workers HTTP servent les fichiers HTML/CSS/JS livrés avec le programme, les réglages, les imports de modèles/médias et la télémétrie. Aucun environnement Python ou Node n'est utilisé à l'exécution. Host et Origin sont vérifiés ; les mutations exigent un jeton de session anti-CSRF. Aucun accès réseau distant n'est exposé.

Le thread principal consomme les révisions de configuration par try_lock. La télémétrie est publiée environ dix fois par seconde ; sa sérialisation JSON et la sauvegarde disque restent hors du rendu. Les changements visuels ne reconstruisent pas le modèle. Les seuils passent par les atomiques existantes ; les changements de source ou de moteur remplacent le pipeline. Les préférences sont sauvegardées par remplacement atomique de nolimit.settings.json.

Le rendu prend en charge contours complets ou huit segments de coins, couleur et opacité, épaisseur, remplissage et rainbow natif. La couleur de tête utilise exclusivement une classe explicitement choisie parmi les sorties du modèle. Aucun emplacement de tête n'est extrapolé. Le rainbow continue lorsque le navigateur est fermé. La simulation affichée dans le tableau de bord illustre les styles et ne constitue pas un flux vidéo réel.

Le build normal synchronise web dans le dossier binaire même sans recompilation C++. La publication à la racine conserve NoLimit.exe comme exécutable officiel. Le package portable inclut également web et les dépendances natives.

## Pipeline et Workshop — mise à jour du 29 novembre 2026

Le moteur candidat est construit, échauffé et vérifié dans un worker MTA indépendant ; une session valide reste active jusqu'à son remplacement. Le SHA256 avant/après chargement, les dimensions et le format effectif accompagnent chaque génération. Une requête HTTP acceptée et un moteur effectivement actif sont des états distincts.

Le rendu lit la dernière détection après l'attente de présentation. MotionTracker utilise des tableaux bornés, associe par classe et géométrie, puis applique une prédiction bornée sans lissage des positions mesurées. Une confirmation DXGI explicite de scène inchangée préserve les résultats statiques ; sans confirmation, les résultats anciens expirent. Les autres utilisateurs de la source reçoivent toujours des images complètes par défaut.

Le prétraitement conserve les tables de rééchantillonnage et vectorise les pixels avec SSE2. Le format YOLO dépend de la forme de sortie lorsqu'elle est non ambiguë. Le profil équilibré et le FOV visuel sont persistés par le même contrat HTTP que les autres préférences. Les mesures et limites sont détaillées dans performance-2026-11-29.md.
