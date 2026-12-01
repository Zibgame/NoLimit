$ErrorActionPreference = "Stop"
[Console]::OutputEncoding = [Text.Encoding]::UTF8

$original = [IO.File]::ReadAllBytes("C:\Users\faniz\Documents\Projects\NoLimit\dev\app.js.original")
$text = [Text.Encoding]::UTF8.GetString($original)
$lines = [System.Collections.Generic.List[string]]($text -split "`n")

# Find line numbers
$startInner = -1; $endInner = -1; $startCol = -1; $endCol = -1
for ($i = 0; $i -lt $lines.Count; $i++) {
    if ($lines[$i] -match '^\$\(\"#tiger-controls\"\)\.innerHTML = tigerStatusBar \+') { $startInner = $i }
    if ($startInner -ge 0 -and $endInner -lt 0 -and $lines[$i] -match '^\s*\);$' -and $i -gt $startInner + 2) { $endInner = $i }
    if ($lines[$i] -match '^const tigerCards=') { $startCol = $i }
    if ($startCol -ge 0 -and $endCol -lt 0 -and $lines[$i] -match '^// Controls with no engine') { $endCol = $i }
}
Write-Host "innerHTML: lines $startInner-$endInner, columns: $startCol-$endCol"

# Build new tiger block
$newInner = @'
$("#tiger-controls").innerHTML = tigerStatusBar +

  // === 1. Activation ===
  kushSection('1. Activation' +
    '<span class="kush-sub">Activation du module, raccourcis et options de suivi.</span>',
    kushToggle('tiger.enabled', 'Activer Aim Assist') +
    '<div class="kush-keybind-row"><label>Raccourci principal</label>'+keybindField('tiger.aimKeybind', 'Raccourci principal')+'</div>' +
    '<div class="kush-keybind-row"><label>Raccourci secondaire</label>'+keybindField('tiger.secondAimKeybind', 'Raccourci secondaire')+'</div>' +
    '<p class="kush-hint">Un seul raccourci maintenu suffit. Cliquez sur le champ puis appuyez sur une touche ou un bouton. Echap annule.</p>' +
    kushToggle('tiger.stickyAim', 'Sticky Aim') +
    '<p class="kush-hint">Privilegie une detection proche de la precedente plutot que la plus proche du centre. La cible est conservee brievement si elle n''est plus detectee.</p>' +
    kushToggle('tiger.autoFire', 'Tir automatique') +
    '<p class="kush-hint">Clic maintenu automatiquement tant que le reticule est sur la cible. Se desengage au relachement du raccourci ou au changement de cible.</p>' +
    kushSelect('tiger.detectionArea', 'Zone d''activation', [['1', 'FOV - cercle centre'], ['3', 'Desactive']]) +
    '<p class="kush-hint">Mode FOV : seules les cibles dans le cercle de visee sont retenues. Le rayon se regle dans ESP - FOV.</p>'
  ) +

  // === 2. Vitesse et reactivite ===
  kushSection('2. Vitesse et reactivite' +
    '<span class="kush-sub">Controle de la convergence et de la fluidite du mouvement.</span>',
    kushSlider('tiger.snapStrength', 'Vitesse d''acquisition', 0, 100, 1, ' %') +
    '<p class="kush-hint">Rapidite de rattrapage et de suivi d''une cible. 100 = convergence quasi-immediate ; 0 = aucun rattrapage. Modifie directement le temps de reponse du controleur.</p>' +
    kushSlider('tiger.flickSpeed', 'Vitesse maximale', 0, 100, 1, ' %') +
    '<p class="kush-hint">Limite superieure de la vitesse du viseur (px/s). 0 = tres lent, 100 = tres rapide. Plafonne le deplacement sans le desactiver.</p>' +
    kushSlider('tiger.snapSmoothing', 'Fluidite', 0, 100, 1, ' %') +
    '<p class="kush-hint">Lissage du mouvement sans supprimer le rattrapage. 0 = brut (instantanee), 100 = tres adouci. N''affecte pas la vitesse nominale.</p>' +
    kushSlider('tiger.reactionTime', 'Delai de reaction', 0, 250, 10, ' ms') +
    '<p class="kush-hint">Temps minimal avant la premiere correction sur une nouvelle cible. 0 = reaction instantanee.</p>' +
    kushSlider('tiger.skillLevel', 'Profil de competence', 0, 1, .05, '') +
    '<p class="kush-hint">0 = novice (trajectoires plus lentes, corrections espacees) ; 1 = expert (reactivite maximale).</p>'
  ) +

  // === 3. Tolerance et stabilite ===
  kushSection('3. Tolerance et stabilite' +
    '<span class="kush-sub">Filtrage des fluctuations de detection et conservation temporaire.</span>',
    kushSlider('tiger.aimTolerance', 'Tolerance bruit (corps)', 0, 50, 1, ' px') +
    '<p class="kush-hint">Filtre adaptatif 1 euro : lisse les micro-fluctuations d''une box immobile sans ajouter de retard sur une cible rapide. 0 = aucune filtration ; 20 = filtre modere.</p>' +
    kushSlider('tiger.aimToleranceHead', 'Tolerance bruit (tete)', 0, 50, 1, ' px') +
    '<p class="kush-hint">Tolerance separee pour les petites boxes de tete. Une valeur trop elevee peut ralentir le suivi.</p>' +
    kushSlider('tiger.stickyThreshold', 'Rayon d''association', 0, 100, 1, ' px') +
    '<p class="kush-hint">Rayon de recherche pour associer une detection a la cible actuelle. Un rayon de 0 desactive l''association.</p>' +
    kushSlider('tiger.stickyGrace', 'Conservation cible perdue', 0, 300, 5, ' ms') +
    '<p class="kush-hint">Duree pendant laquelle une cible momentanement non detectee reste suivie sans correction. 0 = perte immediate.</p>' +
    kushSlider('tiger.predictionTicks', 'Prediction de latence', 0, 5, 1, '') +
    '<p class="kush-hint">Avance speculative pour compenser le delai de capture. 0 = pas d''avance ; 1-2 ticks utiles si la CV est stable. Unites : 1/60 seconde.</p>'
  ) +

  // === 4. Compensation et suivi ===
  kushSection('4. Compensation et suivi' +
    '<span class="kush-sub">Conversion des unites souris et compensation automatique.</span>',
    kushSlider('tiger.cameraGain', 'Gain camera', 0.5, 4, 0.05, ' px/cran') +
    '<p class="kush-hint">Pixels ecran deplaces par cran de souris dans le jeu. L''auto-calibration corrige une erreur initiale en 1-2 acquisitions. La compensation de vitesse (velocity matching) est automatique et couplee a la vitesse d''acquisition.</p>'
  ) +

  // === 5. Zone de visee ===
  kushSection('5. Zone de visee' +
    '<span class="kush-sub">Selection de la zone corporelle et ajustement du point de visee.</span>',
    kushToggle('tiger.targetHead', 'Cibler la tete de preference') +
    '<p class="kush-hint">Tete prioritaire lorsqu''elle est detectee. Sans tete : la box corps est utilisee. Le reticule peut bouger librement dans la zone.</p>' +
    kushSelect('tiger.headAimBoundary', 'Position dans la tete', [['0', 'Haut'], ['1', 'Centre'], ['2', 'Bas']]) +
    kushSelect('tiger.aimBoundary', 'Position dans le corps', [['0', 'Haut'], ['1', 'Centre'], ['2', 'Bas']]) +
    '<p class="kush-hint">Point de visee a l''interieur de la box, en fraction de sa hauteur. Haut = 10%, Centre = 50%, Bas = 90%.</p>' +
    '<div class="tiger-future"><details><summary>Ajustements fins <span>+/- px</span></summary>' +
    kushSlider('tiger.xOffset', 'Decalage horizontal', -50, 50, 1, ' px') +
    kushSlider('tiger.yOffset', 'Decalage vertical', -50, 50, 1, ' px') +
    '<p class="kush-hint">Decalage absolu en pixels par rapport a la position fractionnaire ci-dessus.</p>' +
    kushToggle('tiger.xOffsetPctEnabled', 'Position horizontale en %') +
    kushToggle('tiger.yOffsetPctEnabled', 'Position verticale en %') +
    kushSlider('tiger.xOffsetPct', 'Position horizontale (%)', 0, 100, 1, ' %') +
    kushSlider('tiger.yOffsetPct', 'Position verticale (%)', 0, 100, 1, ' %') +
    '</details></div>'
  ) +

  // === MAKCU (avance) ===
  '<div class="tiger-future"><details><summary>MAKCU - connexion serie <span>Avance</span></summary>' +
  '<select id="makcu-port" aria-label="Port MAKCU"><option value="COM3">COM3 - port par defaut</option></select>' +
  '<div class="makcu-actions"><button id="makcu-refresh" class="secondary-button" type="button">Actualiser</button><button id="makcu-self-test" class="primary-button" type="button">Tester MAKCU - 3 mouvements</button></div>' +
  '<p id="makcu-status" class="kush-hint" role="status">Le test envoie trois deplacements sans clic. Aim est mis en pause pendant le test puis reprend avec vos reglages.</p>' +
  '</details></div>' +

  // === Bouton reset ===
  '<button id="tiger-defaults" class="kush-action-btn">Reinitialiser les parametres Aim</button>';
'@

$newColumns = @'
// Column layout: 5 cards in 2 columns
const tigerCards=[...$("#tiger-controls").querySelectorAll(".kush-card")];
const tigerColumns=document.createElement("div");tigerColumns.className="tiger-columns";
const tigerLeft=document.createElement("div"),tigerRight=document.createElement("div");
tigerLeft.className=tigerRight.className="tiger-column";
tigerCards.forEach((el,idx)=>el.classList.add(["tiger-activation","tiger-speed","tiger-tolerance","tiger-compensation","tiger-zone"][idx]));
tigerLeft.append(tigerCards[0],tigerCards[1],tigerCards[2]);
tigerRight.append(tigerCards[3],tigerCards[4]);
tigerColumns.append(tigerLeft,tigerRight);$("#tiger-controls").append(tigerColumns);

// Reset to defaults
$("#tiger-defaults").addEventListener("click",()=>{
  const defs={
    enabled:true, stickyAim:true, stickyThreshold:20, stickyGrace:150,
    autoFire:false, detectionArea:1,
    snapStrength:85, flickSpeed:70, snapSmoothing:30, reactionTime:50,
    skillLevel:.7,
    aimTolerance:20, aimToleranceHead:10, predictionTicks:0,
    cameraGain:2,
    targetHead:false, headAimBoundary:1, aimBoundary:1,
    xOffset:0, yOffset:0, xOffsetPct:50, yOffsetPct:50,
    xOffsetPctEnabled:false, yOffsetPctEnabled:false
  };
  const patch={};for(const[k,v]of Object.entries(defs))patch["tiger."+k]=v;
  queue(patch);renderControls();
});
'@

# Replace the blocks
$newLines = [System.Collections.Generic.List[string]]::new()
for ($i = 0; $i -lt $lines.Count; $i++) {
    if ($i -eq $startInner) {
        $newLines.Add($newInner)
        $i = $endInner
        continue
    }
    if ($i -eq $startCol) {
        $newLines.Add($newColumns)
        $i = $endCol
        continue
    }
    $newLines.Add($lines[$i])
}

# Update updateLabels: remove tremorStrength and fov-stability-hint lines
for ($i = 0; $i -lt $newLines.Count; $i++) {
    if ($newLines[$i] -match "tiger\.tremorStrength") {
        $newLines.RemoveAt($i)
        $i--
        continue
    }
    if ($newLines[$i] -match "fov-stability-hint") {
        $newLines.RemoveAt($i)
        $i--
        continue
    }
}

$result = [string]::Join("`n", $newLines)
[IO.File]::WriteAllText("C:\Users\faniz\Documents\Projects\NoLimit\src\web\app.js", $result, [Text.Encoding]::UTF8)
[IO.File]::WriteAllText("C:\Users\faniz\Documents\Projects\NoLimit\runtime\web\app.js", $result, [Text.Encoding]::UTF8)
Write-Host "Done. Written $(($result -split '`n').Count) lines"