# Classe du joueur local

Le travail v4 est séparé dans `D:/NoLimit-training/robrun-v4-local`.
Les vidéos originales, les anciennes annotations et le modèle publié restent conservés.

Contrat : `0=body`, `1=head`, `2=local_player`. La classe 2 représente le
personnage au premier plan dans une caméra à la troisième personne, pas son identité.
On annote seulement les parties visibles, sans reconstruire un occupant caché.

`prepare_local_player.py` utilise les propositions COCO dans `self-proposals.json`,
les anciennes annotations corps/tête et les corrections visuelles explicites.
813 images d'entraînement, 173 de validation, 121 de test. Les vues zoomées
d'autres joueurs sont conservées comme exemples sans classe locale. Les images
sans annotation locale suffisamment sûre sont exclues. Ce jeu est semi-automatique,
pas entièrement vérifié par un humain. Les anciens découpages temporels sont conservés.

`local_player_holdout.py` réserve 17 images d'un enregistrement distinct : deux
personnages peuvent porter la même tenue. Ces annotations servent uniquement aux
mesures de rôle et de confusion, pas à calculer un AP complet des têtes.

`run_local_player.py` réentraîne depuis une copie de Robrun 0.3, en processus
indépendant : 960 px, batch 6, FP32, 4 workers, cache RAM, AdamW 0.0005,
100 époques maximum et arrêt anticipé. Les augmentations mosaïque et miroir sont
désactivées pour conserver le contexte caméra. L'allocateur CUDA est limité à 70 %.

Suivi : `progression.html`, `status.json`, `train.log`, puis `result.json`.
Une notification Windows et un son signalent la fin ou une erreur.

Après entraînement : comparaison AP50 des classes 0/1 sur l'ancien jeu val/test,
test de rappel local et confusion avec l'autre joueur à confiance 0.35 / IoU 0.30,
et exécution ONNX dans le moteur natif DirectML. Publication conditionnelle :
aucune baisse AP50 supérieure à 0.02 sur chaque classe/split, rappel local ≥ 0.80,
aucun autre corps classé local dans ce petit test, et rappel des autres corps ne
baissant pas de plus de 0.10. Un remplacement manuel du modèle pendant le travail
empêche sa publication automatique. Ces seuils sont des garde-fous, pas une garantie.

L'export ajoute la métadonnée ONNX `nolimit.ignore_class=2`.
Le moteur C++ rejette une proposition dont **la classe gagnante** est ignorée,
avant NMS. Il ne la remplace pas par le deuxième score (qui recréerait un faux corps).
Les autres modèles sans cette métadonnée gardent leur comportement.
Le moteur compilé est déployé dans `runtime/NoLimit.Engine.exe` ; redémarrer
l'application pour utiliser un moteur déjà lancé avant cette modification.
Après publication, recharger Robrun dans le Workshop. En cas d'échec des critères,
le candidat reste dans `runs/body-head-local-player/weights` et la version 0.3 reste publiée.
