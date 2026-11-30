# Organisation de NoLimit

Les sources de l'application sont regroupées dans src : native, web, assets.
Les modules natifs conservent leurs responsabilités et leurs API publiques dans
src/native/include/NoLimit. Les tests, outils, ports et documents de développement
sont regroupés dans dev. La compilation reste dans out/build ; aucun changement
de ce chemin n'est imposé aux entraînements déjà lancés.

Le dépôt conserve les fichiers CMake et vcpkg standards à la racine. Cette séparation
entre sources et produits de compilation suit le fonctionnement recommandé de
[CMake](https://cmake.org/cmake/help/latest/manual/cmake.1.html#introduction-to-cmake-buildsystems).
Les dépôts GitHub Zibgame consultés regroupent également leurs projets et exercices
par dossier ; l'application conserve ici ses modules et ses outils distincts.

## Exécutable et dépendances

NoLimit.exe est un petit lanceur C++ natif lié statiquement à son runtime C++.
Il lance runtime/NoLimit.Engine.exe par CreateProcessW, attend sa fin et retourne
son code de sortie. Les arguments Unicode et leurs guillemets sont conservés.
Le dossier de travail est fixé au dossier d'installation ; NOLIMIT_HOME indique
ce même dossier au moteur. Les préférences sont indépendantes du dossier courant.

Les DLL tierces restent à côté du moteur, dans runtime, conformément à la
[recherche des DLL documentée par Microsoft](https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-search-order).
Déplacer simplement les DLL sans adapter le lancement casserait les imports avant
l'entrée dans main. Le lanceur importe seulement les bibliothèques système Windows.
Cette disposition ne transforme pas l'application en exécutable autonome :
runtime et models doivent accompagner NoLimit.exe lors d'un déplacement.

## Données et nettoyage

Les réglages sont conservés dans data/nolimit.settings.json, les journaux dans
data/logs, les rapports dans data/reports et les médias importés dans data/media.
Les poids, annotations, scripts d'entraînement et anciens rapports de mesure sont
conservés. Le cache Ultralytics qui encombrait la racine est rangé dans out/cache.

Les deux scripts .cmd redondants et obsolètes ont été supprimés. scripts/run.ps1
utilise le vrai lanceur et ne référence plus des variables de paramètres absentes.
L'ancien InspectModel.cpp, non compilé et limité arbitrairement à une entrée 640,
est supprimé : le Workshop affiche le contrat réellement chargé et Benchmark
reste disponible pour les essais natifs.

scripts/package.ps1 réutilise le même déploiement CMake que la compilation ;
le ZIP contient seulement le lanceur, runtime, models, README et licences.
La compilation directe et ses tests conservent leur disposition autonome dans out.
