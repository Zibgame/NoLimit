# Architecture de NoLimit

L'exécutable App assemble six modules, avec une cible CMake par module.

| Module | Responsabilité | Dépendances internes |
| --- | --- | --- |
| Core | Trames BGRA, résultats bornés, boîtes de transfert, RAII Windows | aucune |
| Capture | IFrameSource, images WIC, vidéos Media Foundation | Core |
| Inference | IDetector, DemoDetector, environnement ONNX Runtime | Core |
| Renderer | HWND, swap chain DXGI, DirectComposition, rectangles DX11 | Core |
| UI | Interface Dear ImGui et édition du rectangle | Core, Renderer, Profiling |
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

## Intégration future YOLO

Implémenter IDetector dans Inference avec une session ORT possédée par le détecteur. Préallouer les tenseurs et buffers, définir explicitement le letterboxing, le format RGB, la normalisation, les dimensions de tenseur et la NMS selon le modèle. Restituer les coordonnées dans le repère de l'image source et au plus max_detections résultats. App mappe ensuite ces coordonnées à la fenêtre.

OnnxRuntime vérifie dès maintenant le chargement de la bibliothèque et permet de valider un fichier ONNX. L'overlay vcpkg utilise le paquet natif CPU officiel vérifié par son hash SHA512, figé à 1.23.2. Le lien MinGW passe par l'ABI C et une bibliothèque d'import générée par dlltool ; les objets C++ de l'application ne traversent pas cette frontière. CUDA/DirectML et leur choix de fournisseur restent une étape ultérieure.

Les sources enregistrées sont sélectionnées avec --source. Les images sont répétées à 30 Hz ; les vidéos suivent leurs horodatages et s'arrêtent en fin de fichier. Les trames sont BGRA contiguës, top-down. Le décodage vidéo est une voie CPU de test ; une future capture GPU devra introduire des textures possédées et synchronisées explicitement.
