# Robrun : entraînement v1

## Essai policiers v3 — 29 novembre 2026

Vidéo `2026-11-29 06-09-04.mp4`, 1280 × 720, 30 FPS, 8 min 23 s ; SHA256 `c610a64e09a1d2df75a0f3cf5ca79c26c32a76c1b6a73e5cdad6eb7ec6caa4b0`. La fin navigateur et les parties invisibles ne sont pas annotées. 16 points de départ visuels corrigés sur crops agrandis, suivi aller-retour court et contrôles d'apparence : 552 nouvelles frames positives, 11 négatives, 75 recadrages d'entraînement. Les propositions propagées restent des annotations semi-automatiques, sans revue humaine indépendante de chaque frame ; elles ne représentent pas 552 scènes indépendantes.

Les 600 images de v2 sont conservées et comparées octet par octet. Les nouveaux noms incluent un identifiant de vidéo pour éviter les collisions de numéros de frames. Les 25 annotations Studio validées sont intégrées : 23 images supplémentaires et deux corrections d'annotations IA existantes. Total : 1 261 images/vues, dont 932 entraînement, 193 validation, 136 test. Les séquences nouvelles à 212 s sont réservées à la validation, celles de 392–400 s au test ; aucune augmentation n'est ajoutée aux ensembles réservés. Les divisions historiques sont conservées.

Le job `D:/NoLimit-training/robrun-v3` repart du meilleur checkpoint v2, qui avait terminé normalement à 47 époques, et conserve le modèle actuellement publié comme référence. Même protocole d'évaluation comparative et exécution native ONNX que v2. Le candidat n'est publié que si les critères de validation sont atteints. `dataset-check.json` conserve les contrôles, `annotations.json` la provenance et `progression.html` l'état. L'ancienne page v2 redirige vers la nouvelle ; sa copie terminée est conservée comme historique. Sonnerie et notification à la fin ; garder le PC éveillé.

## Exécution locale v2 — 29 novembre 2026

Vidéo utilisateur : `C:/Users/faniz/Videos/2026-11-29 03-33-08 - pseudo retire.mp4`, 1280 × 720, 30 FPS, environ 7 minutes. SHA256 : `af59fc5fec8a8745706745f107908af73c9ea3afc230e064a81e1566fd5aceda`. La source reste intacte. Les copies d'entraînement masquent les zones de pseudonymes/HUD repérées.

Le dataset v2 comprend **600 images/vues**, contre 147 : 375 entraînement, 145 validation, 80 test. Il conserve les 147 images précédentes et ajoute 381 frames positives sélectionnées, 21 négatives et 51 recadrages d'entraînement favorisant les petites têtes. Les 381 frames proviennent de 46 annotations visuelles initiales corrigées sur des vues agrandies, étendues par de courts suivis optiques de 0,8 seconde maximum dans chaque direction. Les frames voisines sont corrélées : 600 vues ne signifient pas 600 scènes indépendantes. Les suivis incertains sont interrompus, les exemples ambigus écartés. Les annotations propagées ne sont pas toutes revues individuellement.

Tête et corps sont annotés séparément, exclusivement sur les parties visibles, y compris un conducteur visible à travers le pare-brise. Aucun occupant caché ni emplacement de tête supposé n'est ajouté. L'avatar au premier plan est généralement exclu ; il n'existe pas d'identification personnelle permettant de distinguer automatiquement l'ami du joueur. Validation : fin de la séquence extérieure à partir de 347 secondes ; test : rencontre intérieure tardive. Les frames adjacentes et leurs recadrages ne sont jamais mélangés aléatoirement entre ensembles. Ces divisions temporelles dans une même vidéo ne certifient pas une généralisation à d'autres joueurs, costumes ou cartes.

Le processus indépendant `run_local_independent.py` entraîne à partir du checkpoint Robrun conservé, sans gel des couches, en 960 pixels, batch 4, jusqu'à 100 époques avec arrêt anticipé. Il écrit `D:/NoLimit-training/robrun-v2/progression.html`, `status.json`, `STATUT.txt` et `train.log`. La page se recharge automatiquement ; une sonnerie et une notification Windows sont prévues en fin de travail, y compris en cas d'échec. Garder le PC allumé et éveillé. Aucun service cloud n'est utilisé.

La suite compare ancien et nouveau sur les validations et tests historiques/enrichis, puis exécute l'ONNX dans le moteur natif CPU et DirectML. Le modèle actuel n'est remplacé que si chaque classe ne régresse sur aucune des deux validations et que leurs mAP50 globales progressent. Sinon le candidat reste sur D: avec ses résultats. Les scores de test sont rapportés séparément. Le candidat et les sauvegardes sont hors du Workshop, qui conserve exactement Fortnite et Robrun. Un modèle publié reste expérimental ; recharger Robrun dans le Workshop pour l'utiliser. Résultats finaux : `D:/NoLimit-training/robrun-v2/RESULTATS.json`.

Après nettoyage, le modèle v1 est nommé `models/robrun.onnx` et son checkpoint `models/robrun.pt`. Le modèle Fortnite est nommé `models/fortnite.onnx`. Les anciens noms dans les rapports ci-dessous sont historiques ; v0 et les imports en doublon ont été supprimés.

L'entraînement indépendant est terminé : 67 époques avec arrêt anticipé, YOLOv8n préentraîné, entrée 960, batch 4, AdamW, seed 42. L'application native ne dépend pas de cet environnement Python.

Les trois sources sont la vidéo initiale `2MccYHBwsC8`, puis `XUkHeaAgMyo` et `-YcxwiYerZc`. Les deux ajouts ont été téléchargés en 1080p et examinés par planches de contact. 27 images de combat ou personnages visibles ont été sélectionnées et annotées visuellement, en écartant menus, conduite et scènes ambiguës. Le joueur au premier plan n'est pas une cible annotée. Il n'y a pas de mécanisme d'identification personnelle dans le modèle.

Le dataset total comprend 147 images : 104 entraînement, 28 validation, 15 test. Les ensembles comprennent des images négatives conservées de la version initiale. Les nouvelles scènes de couloir nocturne sont réservées au test ; les divisions suivent les scènes plutôt qu'un mélange aléatoire d'images adjacentes. Les annotations sont des annotations initiales de l'assistant, sans revue humaine indépendante. Elles ne constituent pas une vérité terrain certifiée.

Classes : `0 = corps`, `1 = tête`. Les têtes ont leurs propres boîtes ; elles ne sont pas calculées à partir des corps.

| Test enrichi identique | v0 | v1 |
|---|---:|---:|
| mAP50 globale | 0,220 | 0,320 |
| mAP50–95 globale | 0,115 | 0,155 |
| AP50 corps | 0,412 | 0,554 |
| AP50 tête | 0,028 | 0,085 |

La progression ne suffit pas à qualifier le modèle de fiable. Le rappel des corps au point de fonctionnement évalué est seulement de 0,4375 et celui des têtes est nul au seuil optimal global utilisé par l'évaluateur. Le test ne comprend que 16 corps et 15 têtes. Il faut davantage de scènes indépendantes, de petites têtes annotées précisément et une revue des annotations avant une utilisation exigeante.

Fichiers :

- `models/robrun-v1.onnx` : export natif float32, opset 17, sans NMS intégré ; testé dans le moteur DirectML.
- `models/robrun-v1.pt` : checkpoint réentraînable. L'ONNX seul n'est pas un checkpoint d'entraînement.
- `evaluation-v1.json` et `comparison-v0-v1.json` : métriques brutes, comparaison des deux modèles sur les mêmes ensembles.
- `annotations-v1-additions.json` : coordonnées et provenance des ajouts ; `build_v1_dataset.py` : préparation locale.
- `D:/NoLimit-training/robrun-v1/STATUT.txt`, `train.log`, `RESULTATS.json` : état et résultats de l'exécution indépendante.
- `D:/NoLimit-training/robrun-v1/dataset/data.yaml` : dataset local ; vidéos et poids volumineux ignorés par Git.

Pour un nouvel entraînement après ajout/revue des annotations, depuis la racine du projet :

```powershell
& D:/NoLimit-training/venv/Scripts/python.exe training/robrun/train.py --data D:/NoLimit-training/robrun-v1/dataset/data.yaml --weights models/robrun.pt --project D:/NoLimit-training/robrun-v2/runs --name body-head-v2 --epochs 100 --batch 4
```

Les métriques historiques sont conservées. Les scripts d'entraînement ne téléchargent ni n'envoient les données à un service d'annotation.
## Reprise accélérée sur cette machine

Le run robrun-v3 a été repris depuis last.pt après 25 époques terminées,
avec l'optimiseur et le meilleur score restaurés par Ultralytics.
Les checkpoints et le CSV précédents sont sauvegardés dans
`D:/NoLimit-training/robrun-v3/restarts/pre-boost`.

La configuration retenue garde les 932 images d'entraînement, les séparations
validation/test et la résolution 960. Batch 6, quatre workers et cache RAM
remplacent batch 4, zéro worker et absence de cache. Le mode boost active
l'autotuning cuDNN et désactive les contraintes de déterminisme ; la graine reste 42.
L'allocation CUDA du processus est plafonnée à 70 % de la VRAM, avec une priorité
CPU BelowNormal pour le processus indépendant et ses enfants.

Le microbenchmark de calcul est enregistré dans boost-microbenchmark.json dans
le dossier du run. Le batch 8 ne gagnait qu'environ 3 % sur le batch 6 et prenait
plus de mémoire. Le test FP16 était plus lent et présentait des gradients non
finis ; la reprise conserve FP32. Ces tests synthétiques ne mesurent pas à eux
seuls la durée d'une époque ou la précision du modèle.

Les variables du superviseur sont NOLIMIT_RESUME (checkpoint), NOLIMIT_BOOST=1,
NOLIMIT_BATCH=6, NOLIMIT_CACHE=ram et NOLIMIT_ORIGINAL_START (horodatage initial).
Une reprise ne recopie pas le modèle publié dans baseline et ne remplace pas
les règles de validation, d'export ou de publication. Elle conserve la page de
progression et la notification de fin. Le plafond VRAM vise à laisser de la place
aux autres applications ; il ne réserve pas une part du temps GPU.

