# Humanisation : calculs, références et vérification

Les unités internes sont le pixel, la milliseconde et le radian. La sortie entière
est exprimée en comptes de déplacement. Leur correspondance avec les pixels dépend
du périphérique, de l'accélération Windows et de l'application observée ; aucune
calibration universelle pixels/degrés n'est supposée par ce module.

## Références et portée

| Référence | Utilisation dans NoLimit |
| --- | --- |
| [Flash & Hogan, 1985](https://doi.org/10.1523/JNEUROSCI.05-07-01688.1985) | Progression quintique `10u³−15u⁴+6u⁵`, avec position, vitesse et accélération nulles aux extrémités pour le déplacement rectiligne repos-à-repos. |
| [Plamondon & Djioua, 2006](https://doi.org/10.1016/j.humov.2006.07.004) | Densité et intégrale lognormales ; amplitudes et temps explicites des sous-mouvements. |
| [Strokes of Insight, 2016](https://jeffhuang.com/papers/KinematicCursor_IPM16.pdf) | Équations 2–3 : somme vectorielle des vitesses et angle interpolé par la CDF. Le noyau de déplacement circulaire est intégré analytiquement et testé contre une intégration numérique. L'extraction d'intention et la compression de traces sont hors du rôle de ce générateur. |
| [Fitts, 1954](https://doi.org/10.1037/h0055392), [MacKenzie, 1992](https://www.yorku.ca/mack/GI92.html) | Formulation de Shannon `T=1000(a+b·log₂(1+D/W))`, adaptée à l'IHM. Cette formulation est distinguée de l'indice original `log₂(2D/W)`. `W` provient désormais de la détection. |
| [Gawthrop et al., 2011](https://doi.org/10.1007/s00422-010-0416-4) | Observations continues, réévaluations intermittentes, intervalle réfractaire et seuil de déplacement. Il s'agit d'une adaptation géométrique, pas du contrôleur prédictif complet en espace d'état de l'article. |
| [Harris & Wolpert, 1998](https://doi.org/10.1038/29528) | Principe `Var(ε|u)=k²u²`, appliqué ici à l'incrément de commande à résolution temporelle fixe. Cette adaptation ne constitue pas un solveur biomécanique de variance minimale. |
| Bézier cubique | Géométrie paramétrique du chemin. Une courbe Bézier animée par une progression quintique est une composition d'ingénierie ; elle n'est pas présentée comme la solution générale du problème variationnel de minimum jerk sur chemin courbe. |

Le profil par défaut de l'application conserve le chemin Bézier automatique et
une progression Minimum Jerk. Le profil temporel lognormal est une alternative
du générateur, couverte par les tests. Les deux progressions ne sont plus
additionnées arbitrairement. La normalisation lognormale utilise une constante
calculée à l'échéance, jamais la norme du déplacement à l'instant courant.

## Corrections de l'intégration

- Intégration à pas fixe de 1 ms, indépendante des FPS ; une graine donnée produit
  la même trajectoire pour une même durée observée. La quantification temporelle
  est inférieure à 1 ms. Les paramètres et les pas de temps invalides sont rejetés.
- Position interne égale à la somme des déplacements retournés, bruit compris.
  Le tremblement est calculé avec le temps écoulé, ajouté une seule fois et amorti
  aux extrémités. Le facteur de vitesse « two-thirds » non normalisé a été retiré.
- Durée planifiée compatible avec la limite de vitesse. La fin exige l'arrivée à
  la cible ; si nécessaire la limitation de vitesse prolonge la convergence.
  Une grande image temporelle ne supprime plus tout le mouvement.
- Taille de cible réelle : l'application utilise le minimum largeur/hauteur de la
  box comme tolérance conservatrice. Le délai de réaction est appliqué une fois
  dans Aim. Aucun délai sensorimoteur artificiel supplémentaire n'est ajouté au
  pipeline réel ; le générateur sait traiter un délai explicitement configuré.
- Les corrections replanifient les nouvelles observations avant la fin de
  l'ancienne trajectoire. Leur transition conserve la vitesse initiale ; elle ne
  prétend pas garantir une solution globale de minimum jerk entre tous les plans.
- `MotionOutput` conserve les fractions et les commandes retenues par le lissage.
  Son coefficient est ajusté au temps écoulé, avec l'ancienne réponse à 240 Hz
  comme référence. Le retour de position tient compte de ce retard de sortie.
- Relâchement de touche, pause MAKCU et changement de sensibilité purgent les
  anciennes commandes. La sensibilité zéro ne laisse plus s'écouler une ancienne
  commande. Aucun test numérique n'envoie de mouvement à un périphérique.

## Chaîne Aim Assist et paramètres

`AimController` calcule les commandes sans lire le clavier, l'horloge ou un
périphérique. `AimingEngine` vérifie les raccourcis et la connexion puis transmet
ces commandes au MAKCU. Un échec d'écriture annule l'ancien plan ; un relâchement
non confirmé est réessayé avant toute nouvelle action. Le test MAKCU attend
l'arrêt du contrôleur et le relâchement des clics avant ses trois déplacements.

Sticky Aim privilégie une détection voisine de la précédente et garde brièvement
la dernière position lors d'un manque de détection. Le rayon est un rayon
d'association, sans correction directe à l'intérieur : le générateur de mouvement
est identique avec ou sans Sticky. L'association utilise la géométrie des boxes,
pas une identification certaine du joueur ; les croisements/occlusions restent
des cas à vérifier sur des séquences réelles.

La réactivité (`mouseSensitivity`, nom historique conservé dans le JSON) agit sur
la durée souhaitée et l'intervalle des corrections. Elle ne multiplie plus les
déplacements après leur limitation. Le paramètre flick règle aussi la vitesse
maximale du profil, de sorte que sa plage haute a un effet sur les longs trajets.
La réactivité zéro suspend et purge la sortie. Les valeurs négatives sont refusées.
Les changements de profil ou de lissage purgent l'ancienne commande au lieu de
la vider d'un coup. La réponse du lissage 0–95 est conservée ; la plage 95–100
prolonge progressivement la constante de temps jusqu'à environ 415 ms à 100.

Un changement de cible détecté géométriquement réapplique le délai de réaction.
Une cible qui poursuit son déplacement n'est pas réacquise à chaque image.
Le FOV et la validité du point sont revérifiés pendant le maintien ; désactiver
la sélection empêche aussi ce maintien. Un rechargement de modèle/source annule
le plan précédent.

La prédiction utilise des vitesses en pixels/seconde et les horodatages de capture.
Les `predictionTicks` historiques représentent désormais des unités fixes de
1/60 seconde ; l'horizon total est borné à 100 ms. Les répétitions d'une même
capture ne fabriquent plus une nouvelle vitesse. Si le point anticipé sort du
FOV, le point visible admissible est conservé. Quand la prédiction Aim est activée,
elle reçoit les détections avant la projection visuelle pour éviter deux projections.
Les clics automatiques conservent des échéances échantillonnées une fois, pas à
chaque rendu ; ils sont relâchés lors d'une perte de cible, désactivation, changement
de cible ou pause. Un clic demandé ne constitue pas une mesure d'impact dans un jeu.

## Vérification

Les tests dédiés couvrent les conditions aux limites, les noyaux lognormaux
scalaires et vectoriels, les deux profils temporels, les tailles 0,2 à 3 000 pixels,
les cadences 20 à 1 000 Hz, les fractions de pixel, le bruit, les dépassements et
retours à la cible, les corrections retardées et la boucle avec lissage.
Les sous-mouvements et observations utilisent des tableaux fixes ; la boucle
d'intégration ne crée pas de vecteurs dynamiques.

Mesures locales reproductibles dans `out/benchmarks/` :
`humanization-before/comparable.csv`, `humanization-after.csv` et les journaux
associés. À 240 Hz, sans bruit/tremblement, l'ancienne simulation d'un trajet de
2 pixels perdait toutes ses commandes entières ; la nouvelle en produit 2.
Les trajets de 100 et 1 000 pixels terminent à leur véritable point final.

Le microbenchmark CPU inclut la création du plan et le générateur. Il ne mesure
ni la latence USB, ni le ressenti, ni le mouvement réel d'une caméra de jeu.
Les coefficients de Fitts, bruit, dépassement, tremblement et courbure restent
des paramètres d'ingénierie à calibrer sur des traces réelles. Les articles ne
valident pas automatiquement le comportement biologique de cet assemblage.

## Stabilisation du mode FOV

Le mode FOV converge sans dépassement volontaire, courbe latérale, bruit ni
tremblement ajouté. Les autres modes conservent leur profil. Une zone neutre
par axe de 1 à 2 pixels autour du point visé évite les corrections incessantes.
Le point visé respecte toujours les offsets et le choix haut/centre/bas de la box.

L'adaptateur tient un historique fixe de 512 commandes effectivement envoyées.
Les commandes postérieures à la capture restent réservées dans la position de
référence ; une image répétée ne remet pas cette réserve à zéro. Les captures
vieilles de plus de 100 ms suspendent les mouvements. La correction finale est
bornée vers le point observé, avec un budget réduit à l'approche de la cible.
Une commande écrêtée abandonne seulement sa trajectoire et son lissage en attente,
sans refaire le délai de réaction. Un clic automatique attend une arrivée observée.

La réserve utilise une marge conservatrice de deux pixels par compte souris.
Ce n'est pas une calibration de caméra : DPI, sensibilité du jeu, accélération et
mouvements manuels peuvent modifier ce rapport. Les simulations couvrent des gains
0,5/1/2, des captures 30 Hz retardées de 45 ms et des rendus 60/240 Hz ; elles ne
certifient pas une absence de dépassement pour toute sensibilité réelle.

La projection des boîtes pour le rendu ne sert plus d’observation au contrôle :
le contrôleur reçoit les détections horodatées, afin de ne pas cumuler deux anticipations.

Le suivi FOV suspend désormais toute commande de déplacement lorsque le viseur
est déjà dans la hitbox sélectionnée, ou que les commandes encore en attente
devraient le faire entrer. Il ne recentre plus continuellement un viseur déjà
dans une tête ou un corps. La priorité tête s’applique avant ce contrôle.

## Suivi continu

En FOV, TrackingMotion remplace les plans ponctuels par une vitesse continue de
correction. Une erreur proche donne une vitesse faible avec un filtre réactif ;
une erreur lointaine permet une vitesse supérieure. La vitesse filtrée et son
intégrale sont calculées analytiquement pour chaque intervalle. Le limiteur
réinjecte la vitesse autorisée sans réinitialiser le suivi à chaque écrêtage.
Le délai de réaction configuré reste celui de l'acquisition d'une nouvelle cible,
pas celui de chaque correction de la même cible. Le retour visuel inclut les
changements de caméra dus au clavier et à la souris ; il ne distingue pas leur
cause. Ce réglage n'est pas une validation biologique du comportement humain.

## Assistance régionale

En FOV, une cible corps qui contient déjà le viseur ne provoque plus de recentrage.
Quand une tête est sélectionnée et que le viseur est dans le corps correspondant,
l'attraction s'atténue progressivement autour de la tête : liberté dans le corps,
maintien près de la tête. Cette association utilise uniquement la géométrie des
boîtes, sans identité certaine. Hors de toute box, l'approche garde sa vitesse
adaptée à la distance. La limitation d'un axe ne supprime plus les fractions et
la vitesse de l'autre. Les réglages de priorité tête et de FOV restent applicables.

## Suivi après contact

Le premier contact avec la région du joueur engage le suivi continu de cette
cible. Le corps ne désactive alors plus l'assistance jusqu'à sa sortie de la box :
les nouvelles positions alimentent directement le suivi, sans délai de réaction
répété. Le relâchement du raccourci, une perte de cible ou un changement de cible
réinitialisent cet état. La priorité tête, les limites de FOV et les délais de
sécurité lors d'une disparition de tête restent applicables. Une arrivée au point
visé donne une correction nulle, sans abandonner l'état de suivi acquis.

## Tolérance aux recalculs des boîtes

Le point de commande FOV utilise une hystérésis spatiale de 2 à 4 pixels,
proportionnelle à la petite dimension de la box. Il reste fixe dans cette bande ;
un déplacement cumulé au-delà la fait avancer immédiatement, sans délai ajouté.
Le redimensionnement d'une box ne déclenche donc plus systématiquement une
correction de son point haut. Le filtre est réinitialisé au changement de cible,
de classe, de géométrie d'écran ou d'offsets utilisateur. La vitesse de prédiction
est estimée depuis ce point stabilisé pour ne pas amplifier le bruit brut.
Le limiteur reçoit le même point stabilisé ; l'éligibilité FOV et les clics restent
vérifiés depuis les observations. Une marge spatiale ne permet pas de distinguer
avec certitude un vrai mouvement de même amplitude et une erreur de détection.

## Priorité tête et repli sur le corps

Le suivi préfère une tête géométriquement associée à la cible courante. Si elle
manque, il utilise le corps associé : aucune correction au sein de sa zone
intérieure, une attraction progressive dans une bordure de 2 à 8 pixels, et une
approche vers le point configuré si le viseur est dehors. Ce repli ne réapplique
pas le délai de changement tête/corps. Une tête associée qui redevient éligible
reprend la priorité. Le suivi conserve ses limites de FOV et sa tolérance spatiale.
L'association est géométrique ; elle ne certifie pas l'identité d'une personne.
