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

La hauteur du corps peut �tre r�gl�e librement de 0 � 100 % avec activation
explicite ; sinon les positions anatomiques restent utilis�es. La t�te mesur�e
a une hauteur ind�pendante (50 % par d�faut). Ces positions sont communes �
la poursuite et � la v�rification du FOV, et sont persist�es dans les pr�f�rences.
