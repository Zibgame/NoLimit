# Aim Assist Engine V3 — Refonte du moteur de contrôle adaptatif

Date : 2026-11-30. Périmètre : moteur d'Aim Assist uniquement. La Computer Vision
(capture, inférence YOLO, tracking) n'a pas été modifiée ; elle est traitée comme
un fournisseur de `DetectionBatch` horodaté.

## 1. Fichiers modifiés

| Fichier | Nature de la modification |
|---|---|
| `src/native/include/NoLimit/Aiming/OneEuroFilter.hpp` | **Nouveau** : filtre 1€ (Casiez et al., CHI 2012) |
| `src/native/include/NoLimit/Aiming/SnapMotion.hpp` | Velocity matching actif à erreur de position nulle |
| `src/native/include/NoLimit/Aiming/AimController.hpp` | État box stabilisée, ledger horodaté des commandes, télémétrie |
| `src/native/Aiming/AimController.cpp` | Erreur géométrique box-clampée, feedforward/feedback séparés, filtre 1€ |
| `src/native/Aiming/AimingEngine.cpp` | Enregistrement des commandes réellement émises (`record_applied`) |
| `dev/tests/AimControllerTests.cpp` | 4 nouveaux tests, tolérances mises à jour (bord de box vs point de visée) |

## 2. Défauts identifiés lors de l'audit

1. **Aucune compensation de vitesse (cause principale du retard sur cible rapide).**
   `SnapMotion::update` acceptait `target_vx/target_vy` en feedforward mais
   `AimController` ne les passait jamais. Le contrôleur était purement
   proportionnel sur une position extrapolée : retard stationnaire
   `v × response_ms` sur toute cible mobile. Le membre prévu pour reconstruire
   la vitesse monde (`last_delta_px_*`) était écrit mais jamais lu.
2. **Erreur calculée vers un point fractionnaire, pas vers la box.** Le réticule
   déjà dans la bounding box était recentré en permanence vers le point de visée
   (violation du principe « inside = aucune correction de position »).
3. **Vitesse mesurée = vitesse écran**, incluant l'effet des propres corrections
   de caméra → risque de boucle de rétroaction, oscillations, double comptage.
   Mesuré en test boucle fermée : sans correction, la vitesse estimée oscillait
   entre −400 et +2200 px/s pour une cible réelle de +600 px/s.
4. **Filtrage à constante de temps fixe** (EMA 1–18 ms) : soit du jitter résiduel,
   soit du retard sur cible rapide, selon le réglage.
5. **Extrapolation de latence avec la vitesse écran** : pendant la poursuite la
   caméra bouge vite, la vitesse écran est grande, le lead projetait la box au
   mauvais endroit → zigzag (reproduit en test).
6. **Calibration du gain (`FovFeedback.observe`) biaisée par une cible rapide** :
   le déplacement observé mélange mouvement de la cible et effet caméra.
   Documenté comme limitation (§7), non corrigé dans cette itération.

Composants existants conservés car corrects : ledger `FovFeedback` (commandes en
vol), auto-calibration du gain sur cible lente, `MotionOutput` (résidus
fractionnaires + anti-burst), `SnapMotion` (intégrale exacte, arrival clamp,
anti-windup `accepted`), machine sticky/grace, gestion des timestamps de capture.

## 3. Modifications et équations

### 3.1 Erreur géométrique vers la zone valide (§6 du cahier des charges)
Box stabilisée `B` (centre filtré 1€, taille EMA 30 ms), réticule de référence `R`
(centre écran + compensation des commandes en vol) :

```
Q = clamp(R, B.min, B.max)      // point valide le plus proche
E = Q − R                        // vecteur d'erreur, nul à l'intérieur
D = ‖E‖
```

Hystérésis indépendante du filtrage : entrée dès que `D = 0`, sortie seulement
quand `D > max(2 px, camera_gain)`. Aucune correction de recentrage à l'intérieur.

### 3.2 Vitesse monde de la cible (compensation exacte, une seule fois)
Ledger horodaté des commandes **réellement émises** (`record_applied`, appelé par
`AimingEngine` après envoi au périphérique). Entre deux timestamps de capture :

```
appliqué      = Σ commandes émises dans (capture_k, capture_k+1]  [px]
v_écran       = Δbox_filtrée / Δt_capture
v_monde_inst  = v_écran + appliqué / Δt_capture     // signe : caméra → box glisse en sens opposé
v_monde       = EMA(v_monde_inst, τ = 80 ms), bornée à 2400 px/s
```

Le premier intervalle adopte directement l'estimation instantanée (pas de montée
progressive depuis zéro). Chaque effet physique n'est comptabilisé qu'une fois :
le déplacement du personnage est déjà dans `v_écran`, aucune correction clavier
additionnelle n'existe (et ne doit pas exister, cf. §6).

### 3.3 Deux composantes de contrôle indépendantes (feedforward + feedback)
```
V_désirée = v_monde  (velocity matching / sticky follow)
          + E / response_ms   (rattrapage proportionnel, seulement si D > 0)
```
- Cible immobile, réticule dedans : `E = 0`, `v_monde ≈ 0` → **commande nulle**.
- Cible mobile, réticule dedans : `E = 0`, suivi à `v_monde` → conservation du
  décalage relatif (sticky aim), liberté de l'utilisateur dans la zone.
- Cible mobile, réticule dehors : les deux termes actifs ; la convergence est
  vectorielle dans la direction de `E`, plafonnée en **norme** (pas par axe).
- Décélération à l'approche : `E/response` décroît avec `D` ; l'arrival clamp de
  `SnapMotion` interdit tout dépassement. La composante de suivi n'est pas
  supprimée à l'arrivée.

### 3.4 Compensation de latence bornée
```
horizon = clamp(âge_observation + ticks × 1000/60, 0, 40 ms)
lead    = v_monde × horizon, borné à ‖lead‖ ≤ 32 px
```
Le lead utilise la vitesse **monde** (jamais la vitesse écran, qui réinjecterait
nos propres corrections). Si le tracker amont fournit déjà une position prédite,
il faut mettre `prediction_ticks = 0` — le lead de base ne compense que l'âge
réel de l'observation.

### 3.5 Filtre 1€ sur la box (pas de seuil de déplacement fixe)
```
cutoff = min_cutoff + β × |vitesse filtrée|,   β = 0.05, dt réel
min_cutoff = 1 / (2π τ),  τ = 1 ms + 0.35 ms × aim_tolerance (0 = filtre désactivé exactement)
```
Une fluctuation aléatoire de ±4 px est réduite sous 2 px ; une rampe réelle de
~960 px/s est suivie avec < 30 px de retard (là où un filtre fixe 1 Hz en
aurait ~150). Les dérives lentes cohérentes s'accumulent : le filtre s'ouvre dès
qu'une vitesse cohérente apparaît (test `SlowRealDrift…`, 100 px/s, tolérance 20).

## 4. Paramètres (existants, sémantique précisée)

| Paramètre | Unité | Rôle après refonte |
|---|---|---|
| `aim_tolerance` / `aim_tolerance_head` | 0–50 (px→ms) | Constante de lissage du filtre 1€ (0 = off). N'agrandit **plus** la zone valide. |
| `snap_strength` | 0–100 | Gain du rattrapage : `response_ms = 4 − 3.6 s` |
| `snap_smoothing` | 0–100 | Queue exponentielle de sortie, τ = 1 + 0.08 s ms |
| `camera_gain` | px/count | Bridge unités ; auto-calibré par `FovFeedback` |
| `sticky_threshold` / `sticky_grace` | px / ms | Association et conservation temporaire de cible (inchangés) |
| `fov_radius` | px | Zone d'activation (inchangée) |

Intensités indépendantes : `snap_strength` (rattrapage) et le suivi (feedforward)
sont des termes séparés ; réduire l'un ne réduit pas l'autre. Aucun paramètre de
smoothing n'a été utilisé pour masquer un défaut structurel.

## 5. Tests exécutés et résultats

Build `mingw-release`, **112/112 tests CTest** (dont 52 visée/contrôle). Nouveaux :

- `ReticleInsideStationaryBoxGetsNoRecentringCorrection` — 240 ticks, 0 commande.
- `SlowRealDriftIsNotSwallowedByTheJitterFilter` — dérive 100 px/s suivie.
- `VelocityMatchingContinuesWithZeroPositionError` — suivi actif à `E = 0`.
- `OneEuroFilter.StillSignalIsSmoothedAndFastSignalIsTracked` — chiffré ci-dessus.
- `MovingTargetIsCaughtUpAndFollowedWithoutGrowingLag` — **boucle fermée** :
  cible 600 px/s, captures 60 Hz, latence 16 ms, gains 1 et 2.
  Résultat : vitesse monde estimée = 600.0 px/s exactement, vitesse écran
  résiduelle 0.0 px/s, réticule dans la box **239/239 ticks**, écart max 0.5 px.
  Avant la refonte ce scénario produisait un retard stationnaire permanent
  (contrôleur purement proportionnel) ou des oscillations ±75 px.

Tests préexistants mis à jour uniquement sur leurs tolérances d'atterrissage
(±2,5 px autour du point de visée → ±6,5 px = demi-box de 10 px + marge),
conséquence voulue du nouveau principe « arrêt au bord de la zone ».

## 6. Limitations restantes (données indisponibles — non inventées)

1. **Pas d'entrée souris physique** : le périphérique MAKCU est en écriture seule ;
   le moteur ne peut pas distinguer un mouvement volontaire d'un mouvement
   automatique. Le User Override repose sur : relâchement du keybind (arrêt
   immédiat, prioritaire), sortie de FOV, changement de cible. Stratégie de
   repli documentée ; l'amplitude/direction de la souris physique reste
   indisponible (§22–23 du CDC partiellement implémentés).
2. **Pas d'état clavier de déplacement ni de vélocité 3D** : une touche pressée
   n'étant pas une vitesse, et le déplacement du personnage étant déjà visible
   dans `v_écran`, le Rotational Assist est couvert par la compensation de
   mouvement relatif — sans double comptage. Avec une box 2D seule, profondeur
   et vélocité monde restent indéterminées.
3. **Calibration du gain biaisée sur cible très rapide** (§2.6) : recommandation
   de geler `FovFeedback.observe` quand `|v_monde| > ~800 px/s`.
4. **CV lente = limite fondamentale** : à 60 Hz/16 ms, une cible à 600 px/s se
   déplace de 10 px entre deux captures ; l'horizon de prédiction est borné
   (40 ms/32 px) pour rester stable — au-delà de ~2400 px/s le rattrapage n'est
   plus garanti, le moteur reste stable au lieu d'augmenter la commande.
5. Modes `detection_area` 0/2 (desktop cursor) : trajectoire humanisée conservée
   telle quelle ; la refonte géométrique (box-clamp) ne s'y applique pas encore.

## 7. Recommandations de calibration

1. Laisser `camera_gain` à sa valeur mesurée ; l'auto-calibration corrige une
   erreur initiale en 1–2 acquisitions (tests `SelfCalibrates…`, `LearnedGain…`).
2. `aim_tolerance` : 0 pour une CV propre ; 10–20 si la box tremble au repos.
   Ne pas l'utiliser comme zone morte — la box elle-même est la zone.
3. `snap_strength` 85–100 pour l'acquisition ; la stabilité proche est garantie
   par l'arrival clamp, pas besoin de baisser la force pour éviter le zigzag.
4. `prediction_ticks = 0` si le tracker amont prédit déjà ; sinon 0–1 tick.
5. Valider tout réglage avec les métriques du test boucle fermée (temps
   d'acquisition, écart max, % de ticks dans la box) et non visuellement.
