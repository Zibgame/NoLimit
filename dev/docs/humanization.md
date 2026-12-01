# Moteur AimBuddy

L'ancien moteur de mouvement est remplacé par le cœur C++ original d’AimBuddy.
Voir [provenance et adaptations](../../src/third_party/aimbuddy/README.md).
Le suivi utilise les identifiants du Tracker, ses filtres IMM/Kalman, l’association
corps/tête de aim_point.h et le contrôleur exponentiel avec compensation caméra.
Les adaptations de transport sont documentées dans UPSTREAM.json ; les algorithmes de suivi restent ceux d’AimBuddy.

La CV et son filtre joueur local ne changent pas. Les horodatages restent ceux de
la capture ; une image répétée ne vaut pas une nouvelle détection. Les tableaux
sont bornés (64 détections, 24 pistes dans AimBuddy). Seules les coordonnées de
TouchMove produisent des déplacements relatifs ; TouchDown/Up ne produisent pas
de clics. L'adaptateur conserve les fractions et bloque les cibles hors FOV.

L'ancienne API JSON est conservée pour charger les préférences, mais les anciens
algorithmes, offsets, snapping, tremblement, délai de réaction et tir automatique
ne sont plus exécutés. L'interface affiche seulement les paramètres réellement
mappés. Le gain caméra configuré est une valeur initiale ; les mesures de scène qualifiées permettent au moteur original de corriger le gain et le délai.

La licence spécifique impose gratuité, attribution et même licence aux dérivés.
Ce moteur ne constitue pas une garantie de comportement humain ni de précision.

La hauteur du corps peut être réglée librement de 0 à 100 % avec activation
explicite ; sinon les positions anatomiques restent utilisées. La tête mesurée
a une hauteur indépendante (50 % par défaut). Ces positions sont communes à
la poursuite et à la vérification du FOV, et sont persistées dans les préférences.

## Enveloppe d'acquisition — 1 décembre 2026

Le module HumanizedMovement complet a été supprimé par fc20019. Sa fonction
minimum_jerk_position est réutilisée dans Aiming/Humanization.hpp pour une
enveloppe du plafond de vitesse, sans réintroduire ses anciennes trajectoires.
SunOner a été comparé mais son moteur n'est pas importé : le suivi reste AimBuddy.

L'option « Humanization · acquisition progressive » est désactivée par défaut
pour préserver les réglages existants. Activée, elle fait croître le plafond de
40 % à 100 % pendant 60 ms (réglable 0–120 ms). La durée nulle conserve la sortie
originale. Le changement de cible relance la rampe ; une détection ou un changement
tête/corps de la même piste ne la relance pas. Après cette rampe, aucune modulation.
Ce n'est pas une garantie de mouvement humain, ni une trajectoire minimum jerk complète.

L'enveloppe intervient dans le contrôleur avant les budgets de mouvements non
observés. Ni positions, ni CV, ni horodatages modifiés. Seuls les paquets envoyés
sont enregistrés pour la compensation caméra. Aucun second suivi, délai de réaction,
tremblement, filtre de boxes, file de mouvements ou allocation par pas ajouté.
L'activation et la durée sont persistées dans le contrat JSON habituel.

Simulation identique au banc LandingBenchmark : 240 Hz contrôle, 30 Hz détection,
gain initial 0,5, délai détection 30 ms, délai caméra 80 ms, graine 42, durée 5 s.
Avec 60 ms de rampe, désactivée puis activée :

| Cas | Dépassement avant/après | Premier passage à 5 px avant/après |
| --- | --- | --- |
| Proche, gain réel 2 | 1 / 1 px | 200 / 200 ms |
| Proche, gain réel 4 | 9 / 9 px | 192 / 192 ms |
| Distant, gain réel 2 | 40 / 32 px | 288 / 288 ms |
| Mobile 150 px/s | 29,875 / 21,875 px | 196 / 200 ms |

Le P95 après 1 s du cas mobile passe de 6,875 à 6,625 px. Une rampe plus longue
peut ralentir l'acquisition ; les résultats ne garantissent pas chaque jeu.
Tests : 75/75 CTest réussis, dont landing_humanized_simulation ; navigateur,
cinq menus en ligne/hors ligne et persistance après redémarrage vérifiés.

## Sous-menu Humanization et effets indépendants

Dans Aim, les boutons « Réglages Aim » et « Humanization » séparent le contrôle
AimBuddy des effets facultatifs. Chaque effet possède son interrupteur et ses
paramètres persistants. Tous les nouveaux interrupteurs sont désactivés par défaut.
L'acquisition minimum jerk existante et son réglage restent conservés.

Réutilisation ciblée du module historique fc20019^ : dérivée de Bézier cubique,
sinus à deux harmoniques et réponse exponentielle dépendante du temps. Le moteur
historique complet, sa file d'observations et ses replanifications ne sont pas rétablis.
- Bézier : courbure latérale pendant 20–300 ms, atténuée près du point.
- Tremblement : amplitude 0–1,5 px, fréquence 1–20 Hz ; différence de positions
  périodiques, sans marche aléatoire ni dérive. Aucun mouvement ajouté au repos.
- Smoothing : constante de temps 0–12 ms, par défaut 2 ms.
- Transitions : adoucissement initial des changements de direction, 10–120 ms.
  Smoothing et transitions utilisent une seule interpolation (constante maximale),
  sans cumuler deux filtres ou conserver une file de mouvements à rejouer.

Ces effets modifient seulement la correction, pas le feed-forward d'AimBuddy.
Leur influence diminue avec la confiance dans le mouvement de la cible.
La longueur ne dépasse pas la correction d'entrée et aucune composante éloignant
du point n'est ajoutée. Les limites de vitesse et de déplacement non observé
s'appliquent ensuite ; la compensation caméra enregistre toujours les paquets
réellement envoyés. Relâchement, pause et invalidité remettent l'état à zéro.
Pas de dépendance ni allocation dans ce traitement. Les anciens délais de réaction,
overshoot volontaire et bruit aléatoire ne sont pas réintroduits : ils contredisent
la stabilité demandée. Les sous-crans sont soumis à la quantification du périphérique.

Banc en boucle fermée étendu aux deux axes : tous effets aux valeurs par défaut,
proche gain 2/délai 80 ms : dépassement 1 px, arrivée 204 ms (200 ms sans effets).
Mobile 150 px/s : P95 après 1 s 7,5 px (6,875 px sans effets), arrivée 200 ms
(196 ms sans effets). Les effets ont donc un coût mesuré, restent facultatifs,
et ne garantissent pas la précision pour toutes les combinaisons extrêmes.
Le test landing_effects_simulation vérifie les mêmes limites que le banc d'origine.

Validation après ajout du sous-menu : 79/79 tests CTest et intégration navigateur réussis ;
les cinq menus, les interrupteurs indépendants et la persistance après redémarrage sont vérifiés.

Préréglage doux par défaut : acquisition 60 ms, Bézier 0,04 / 120 ms,
smoothing 2 ms et transitions 30 ms activés ; tremblement désactivé
(amplitude préparée 0,15 px / 9 Hz). L'activation générale de l'assistance
reste inchangée. Tous les effets restent indépendamment désactivables.
Ce réglage n'est pas une certification de mouvement humain.

## Recoil Dynamics

Onglet Aim / Recoil Dynamics, désactivé par défaut. Puissance verticale en
crans relatifs par seconde, horizontal signé (gauche négatif), smoothing en ms,
variations 0–1, montée progressive 0–500 ms, délai 0–1000 ms.
Le module réutilise le minimum jerk et les deux harmoniques du module Humanization.
Il fonctionne sans détection et sans activation générale Aim, avec MAKCU connecté.
Aucun appui ou déplacement manuel n'est bloqué. Pendant le suivi actif d'une
cible AimBuddy, la compensation autonome est suspendue et sa temporisation remise
à zéro ; elle reprend avec le délai configuré si le suivi cesse pendant le tir.
Une seule écriture relative par frame, suivie de l'enregistrement du paquet réel
pour la compensation caméra. Au relâchement, pause, déconnexion ou grand intervalle
de temps, vitesses et fractions sont effacées : aucun mouvement différé à rejouer.
La limite d'arrêt dépend de la cadence du rendu et de la disponibilité de Windows,
pas d'une promesse de temps réel matériel. La CV reste inchangée.

### Recoil : débordements indépendants et variations fortes

La compensation horizontale constante n'est plus exécutée ; son ancienne clé JSON
reste lisible pour conserver les préférences. Deux bornes indépendantes 0–100 crans
(gauche/droite) et une fréquence 0,2–12 Hz pilotent un déplacement latéral absolu.
La différence de positions arrondies produit les paquets relatifs : leur somme
pendant un appui reste dans les bornes, sans intégrer une vitesse latérale biaisée.
La référence repart à la position courante à chaque appui ; aucun recentrage forcé
n'est envoyé au relâchement. Le mouvement manuel reste superposé et non limité.
Humanization 0–5 module la vitesse verticale avec deux échelles temporelles et
fait varier la phase et l'amplitude latérales. La descente reste positive ; les
valeurs supérieures à 1 sont volontairement plus visibles. Smoothing et montée
minimum jerk restent en place. Ce procédé ne certifie pas un comportement humain.

### Rythme Recoil non périodique

Les sinusoïdes à fréquences fixes sont remplacées dans Recoil Dynamics par
deux séquences de segments : durées tirées entre 120–420 ms et 25–90 ms,
valeurs bornées entre -1 et 1, interpolation minimum jerk. Le générateur est
initialisé une fois ; son état est conservé au relâchement pour ne pas rejouer
le même motif au prochain appui. Un seed explicite permet une simulation
reproductible. Aucune allocation par pas. Le rythme latéral varie avec le
signal lent, en conservant ses limites de position. Ce bruit lisse paramétré
n'est pas une validation biomécanique d'un mouvement humain.

### Effets Aim sans oscillateur fixe

RandomSource et RandomSegment sont partagés par Humanization et Recoil Dynamics.
Les segments ont des amplitudes et des durées pseudo-aléatoires et se raccordent
avec le polynôme minimum jerk. Dans Aim, le rythme est une moyenne : les durées
varient entre 50 et 150 % de l'intervalle nominal. Les deux axes sont indépendants.
A chaque acquisition, sens et amplitude de courbure sont tirés à nouveau ; durées
de courbe, transition et montée d'acquisition varient entre 80 et 100 % du réglage.
La constante de smoothing varie dans le même intervalle, une fois par acquisition,
pour éviter un gain de filtre fluctuant en permanence. Les effets ne dépassent
pas leurs limites configurées ; les protections et l'anticipation AimBuddy restent
appliquées. Aucune périodicité sinusoidale restante dans ces effets ; aucune
prétention à une validation physiologique d'un comportement humain.

Protection des acquisitions fines : les déformations décoratives sont suspendues
pour les pistes acquises près de la boîte ; l'enveloppe d'acquisition variable
reste active. Après reconnaissance d'un mouvement de cible, les effets ne sont
pas réintroduits par une simple fluctuation de sa vitesse estimée. Banc seed 42 :
cas mobile 150 px/s, erreur P95 7 px, première arrivée 200 ms ; vérifications
des bornes, de la reproductibilité et du nouveau motif au relâchement réussies.

### Connexion MAKCU automatique

Au démarrage normal, un worker indépendant connecte le port enregistré
(COM3 par défaut) par la vérification km.version / km.echo existante, sans
envoyer les trois déplacements du test. Le port sélectionné est sauvegardé.
Nouvelle tentative toutes les deux secondes si absent ou déconnecté ; aucune
opération série bloquante dans le rendu. Le bouton de test reste facultatif.
Le worker est désactivé pour --smoke-test et suspend ses tentatives pendant
une demande de pause/test manuel.
