# Validation technique du 29 novembre 2026

## Pipeline et corrections

La capture DXGI, l'inférence ONNX, le rendu et le serveur HTTP restent séparés. Les boîtes aux lettres ne conservent que la dernière image : aucune file d'images ne doit augmenter progressivement le retard. Le rendu récupère maintenant le résultat après l'attente DXGI, juste avant de dessiner. L'horodatage de capture précède la lecture GPU vers CPU.

Le prétraitement RGB bilinéaire conserve ses tables de coordonnées et utilise SSE2 pour traiter quatre pixels à la fois. Les buffers sont réutilisés. Le suivi associe les boîtes de même classe, estime une vitesse à partir des horodatages et applique une prédiction bornée, désactivable. Il n'ajoute pas de moyenne des positions qui retarderait les mouvements. Il peut néanmoins mal associer deux personnages proches ou lors d'un changement de caméra.

Un résultat périmé expire après 150 ms par défaut ; la tolérance aux détections vides est de 40 ms. Une scène de bureau réellement inchangée conserve ses dernières boîtes sans prédiction ni nouvelle inférence. Ce signal est une option explicite de la source DXGI ; les autres lecteurs conservent le contrat « lecture réussie = image complète ». Le déplacement de la souris ne change pas le moniteur sélectionné.

## Mesures reproductibles

Machine : GTX 1660 Ti 6 Go, Windows x64, MinGW64 GCC 15.2, Release, DirectML. MSVC n'est pas installé et n'a pas été testé. Les rapports bruts sont dans `out/benchmarks`, ignorés par Git. L'exécutable précédent a été conservé dans `out/benchmarks/baseline`.

Benchmark natif : même image 1920 × 1080, mêmes modèles et GPU, cinq échauffements puis 100 passages. L'image `D:/NoLimit-training/robrun/keyframes/0584.jpg` appartient à l'entraînement : elle sert uniquement à mesurer la vitesse et vérifier le contrat d'exécution, pas à mesurer la généralisation.

| Modèle | Moyenne avant | Moyenne après | p95 avant | p95 après |
|---|---:|---:|---:|---:|
| Robrun v0, entrée 960 | 14,03 ms | 11,73 ms | 15,32 ms | 12,83 ms |
| Fortnite, entrée 640 | 21,48 ms | 20,75 ms | 22,39 ms | 21,69 ms |

Robrun conserve les quatre mêmes détections et scores à l'arrondi flottant près. Après optimisation, son prétraitement prend 2,82 ms et ONNX 8,85 ms ; pour Fortnite, 1,33 ms et 19,30 ms. L'exécution GPU domine encore. Conserver C++20, DX11 et DirectML évite une réécriture sans gain démontré. La copie GPU vers CPU reste une limite ; aucun gain zéro-copie n'est revendiqué.

Le benchmark de pipeline `tools/bench_pipeline.py` exécute successivement les deux binaires avec la même source enregistrée et recueille 120 échantillons par version. Les fichiers `pipeline-*-samples.json` contiennent les mesures. Cette mesure capture-vers-soumission du rendu comprend l'attente et le vieillissement du dernier résultat ; elle ne mesure pas la présentation physique de l'écran. Elle n'est pas un benchmark de capture d'une vidéo YouTube en mouvement. La charge du navigateur et les autres applications influencent les résultats.

Dernière exécution appariée, entraînement terminé : âge moyen 38,17 → 32,17 ms (−15,7 %), médiane 36,39 → 29,00 ms, p95 57,86 → 55,14 ms. Le gain de queue de distribution reste plus modeste que celui de la moyenne ; ces chiffres ne démontrent pas une amélioration identique dans toutes les scènes.

Reproduction : compiler la cible `NoLimitBenchmark`, puis lancer `NoLimitBenchmark.exe modèle.onnx image.jpg rapport.json v8 gpu 100`. Le script Python de comparaison est un outil de développement uniquement.

## Robrun : origine des boîtes absentes

La sortie `[1,6,18900]` est une sortie YOLOv8 avec deux classes. Un réglage YOLOv5 hérité interprétait cet axe comme des propositions et multipliait des valeurs qui n'étaient pas une objectness. Sur le même fichier et la même image : mauvais décodeur, zéro boîte et meilleur score 0,000030516 ; bon décodeur, quatre boîtes et meilleur score 0,982572. Les rapports `robrun-before-wrong-format.json` et `robrun-before-correct.json` conservent la preuve.

La forme de sortie détermine maintenant le format pour ces modèles non ambigus. Une forme ambiguë doit être déclarée explicitement ; elle n'est pas silencieusement acceptée. Cela corrige le problème logiciel sans garantir la qualité du modèle.

## Interface et état réel

Le Workshop expose le chemin réellement actif, le SHA256 calculé sur le fichier chargé, la génération de session, les dimensions, les classes et le format effectif. Le chargement et l'échauffement ont lieu hors du rendu. L'ancien moteur reste disponible jusqu'à validation du candidat ; un échec est affiché et conserve la session précédente. « Actif » exige un premier résultat consommé par le rendu, pas seulement l'acceptation d'un clic HTTP.

Le FOV est un cercle visuel centré dans l'overlay, avec rayon, épaisseur, couleur et opacité persistés. Il ne filtre pas les détections. Le profil équilibré utilise une confiance de 0,50, NMS 0,45, maintien 40 ms, prédiction 40 ms et expiration 150 ms. Les préférences existantes restent prioritaires : le bouton du panneau applique explicitement ce profil.

Les indicateurs distinguent FPS de rendu et d'inférence, capture, attente, prétraitement, ONNX, post-traitement, âge des résultats, p50/p95, CPU du processus, RAM et VRAM locale de l'adaptateur 0. La VRAM n'est pas un pourcentage d'occupation GPU. Les ressources sont échantillonnées une fois par seconde.

## Vérification et limites

46/46 tests CTest réussis, dont pixels composités sur les deux écrans paysage/portrait, prétraitement de référence contre SSE2, formats YOLO, prédiction/expiration, API et persistance du FOV, cercle GPU transparent et inférence CPU/GPU. Le test natif `tools/check_workshop.py` vérifie les bascules Robrun/Fortnite/v1, les erreurs ONNX et média, la conservation de l'ancienne session et l'acquittement des paramètres, dans un dossier isolé.

Le tableau de bord a été inspecté visuellement et les transitions chargement/actif/erreur ont été observées. La précision sur de longues séquences de mouvements réels, les changements brutaux de caméra et le temps photon-à-photon ne sont pas certifiés par ces tests. Le modèle v1 reste expérimental ; voir les résultats d'entraînement.
