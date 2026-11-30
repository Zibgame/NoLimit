# Modèles locaux

fortnite.onnx est le fichier best.onnx fourni par l'utilisateur, renommé sans modifier ses poids.
Il est ignoré par Git et copié dans le dossier du binaire et le paquet portable.

Entrée : float32 [batch,3,640,640].
Sortie sur batch 1 : float32 [1,25200,7], format YOLOv5 avec deux classes.
Les noms de classes ne sont pas disponibles dans les métadonnées.
SHA256 : 6E714C9B05E13D3FC4E59B1151970B055D8F412B9423BD840D4F95942B583370.

Le catalogue du Workshop F8 contient Fortnite et Robrun ; les imports locaux supplémentaires sont découverts automatiquement. Le modèle Robrun courant est la version 0.3 expérimentale. Les états et empreintes proviennent de la session native réellement chargée.

robrun.onnx : YOLOv8n float32, entrée [1,3,960,960], sortie [1,6,18900], corps=0, tête=1. robrun.pt est le checkpoint conservé pour le réentraînement ; seuls les ONNX sont inclus dans le paquet portable.

La v0.3 a terminé son entraînement à 59 époques avec arrêt anticipé : 932 images/vues d'entraînement, 193 de validation et 136 de test, résolution 960. Elle améliore les résultats sur les deux jeux de test, mais régresse sur le petit lot de validation historique. Les annotations restent partiellement automatiques : ces mesures ne certifient pas une fiabilité générale. L'ancienne version est sauvegardée dans D:/NoLimit-training/robrun-v3/publication-backup. Voir training/robrun/README.md et les métriques JSON. Aucune licence de redistribution des poids fournis n'a été présumée.
