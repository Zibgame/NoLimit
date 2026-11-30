"use strict";
const $=s=>document.querySelector(s),$$=s=>[...document.querySelectorAll(s)];
const id=p=>p.replaceAll(".","-");
const icon=n=>'<svg aria-hidden="true"><use href="#'+n+'"/></svg>';
const toggle=(p,label)=>'<label class="switch"><input type="checkbox" data-setting="'+p+'" aria-label="'+label+'"><span></span></label>';
const row=(label,content,note="")=>'<div class="control-row"><div><label>'+label+'</label>'+(note?'<p>'+note+'</p>':"")+'</div>'+content+'</div>';
const range=(p,label,min,max,step,unit="",percent=false)=>'<div class="control-label"><label for="'+id(p)+'">'+label+'</label><output data-value="'+p+'" data-unit="'+unit+'" '+(percent?"data-percent":"")+'></output></div><input id="'+id(p)+'" type="range" min="'+min+'" max="'+max+'" step="'+step+'" data-setting="'+p+'">';
const color=(p,label)=>row(label,'<div class="color-field"><input id="'+id(p)+'" aria-label="'+label+'" type="color" data-setting="'+p+'"><span data-hex="'+p+'"></span></div>');
const select=(p,label,items,number=false)=>row(label,'<select aria-label="'+label+'" data-setting="'+p+'" '+(number?"data-number":"")+'>'+items.map(([v,t])=>'<option value="'+v+'">'+t+'</option>').join("")+'</select>');
const card=(title,subtitle,content,symbol="box",switchPath="")=>'<section class="card"><div class="card-heading"><span class="card-icon '+(title==="Têtes"?"rose-icon":"violet-icon")+'">'+icon(symbol)+'</span><div><h2>'+title+'</h2><p>'+subtitle+'</p></div>'+(switchPath?toggle(switchPath,title):"")+'</div><div class="card-content">'+content+'</div></section>';
const formats=[["1","YOLOv5 brut"],["0","YOLOv8 / YOLO11 brut"],["2","Final xyxy"]];
const styles=[["full","Rectangle complet"],["corners","Coins uniquement"]];
const classes=[["-1","Toutes les classes"],["0","Classe 0"],["1","Classe 1"]];
const swatches='<div class="swatches">'+["#00ff00","#a78bfa","#38bdf8","#fb7185","#fbbf24"].map((c,i)=>'<button class="swatch '+["lime","purple","blue","rose","amber"][i]+'" data-color="'+c+'" aria-label="Couleur '+c+'"></button>').join("")+'</div>';
$("#visual-controls").innerHTML=
card("Boxes","Les contours de vos détections",
color("boxes.color","Couleur principale")+swatches+
range("boxes.width","Épaisseur",1,6,.5," px")+range("boxes.opacity","Opacité",0,1,.01,"",true)+
select("boxes.style","Forme des contours",styles)+
'<div class="effect-panel">'+row('Effet rainbow <span class="mini-badge">ANIMÉ</span>',toggle("boxes.rainbow","Activer le rainbow"),"Un dégradé de couleurs en mouvement.")+'<div class="rainbow-strip"></div>'+range("boxes.speed","Vitesse de l’effet",.02,2,.01," cycle/s")+'</div>'+
row("Remplissage discret",toggle("boxes.filled","Remplir les boxes"),"Une légère couleur à l’intérieur du cadre.")+
range("boxes.fillOpacity","Intensité du remplissage",0,.5,.01,"",true),"box","boxes.enabled")+
card("Têtes","Un style indépendant pour la classe associée",
select("heads.classId","Classe tête du modèle",[["-1","Non associée"],["0","Classe 0"],["1","Classe 1"]],true)+
'<p class="field-note">Robrun : tête = classe 1. Fortnite Original : classes à confirmer. Le Workshop configure les classes connues automatiquement.</p>'+
color("heads.color","Couleur des têtes")+range("heads.width","Épaisseur",1,6,.5," px")+
range("heads.opacity","Opacité",0,1,.01,"",true)+select("heads.style","Forme",styles)+
row("Rainbow sur les têtes",toggle("heads.rainbow","Rainbow sur les têtes"))+
range("heads.speed","Vitesse du rainbow",.02,2,.01," cycle/s")+row("Remplissage des têtes",toggle("heads.filled","Remplir les boxes de tête"))+range("heads.fillOpacity","Intensité du remplissage",0,.5,.01,"",true),"box","heads.enabled")+
'<section class="card compact-card">'+row("<h2>Compteur FPS</h2>",'<input class="small-color" type="color" aria-label="Couleur des FPS" data-setting="hud.color">'+toggle("hud.fps","Afficher les FPS"),"Le compteur de rendu de l’overlay")+'</section>';
$("#detection-controls").innerHTML=
card("Modèle ONNX","Inférence native sur votre ordinateur",
'<label for="model-path">Fichier du modèle</label><div class="input-action"><input id="model-path" type="text" placeholder="models/fortnite.onnx" spellcheck="false"><button id="apply-model" class="primary-button">Charger</button></div>'+
'<label class="upload-button" for="model-file">'+icon("upload")+'Importer un fichier .onnx<input id="model-file" type="file" accept=".onnx" hidden></label><p class="field-note">Import local, jusqu’à 256 Mo. Le fichier reste sur ce PC.</p>'+
select("detection.format","Format de sortie",formats,true)+
row("Inférence sur CPU",toggle("detection.cpu","Utiliser le CPU"))+
'<p class="field-note">Désactivé : accélération GPU DirectML.</p>',"tune")+
card("Filtres et stabilité","Affinez ce qui apparaît à l’écran",
range("detection.confidence","Confiance minimale",.01,1,.01)+range("detection.iou","Seuil NMS",0,1,.01)+
select("detection.classFilter","Filtre de classe",classes,true)+range("detection.holdMs","Anti-clignotement",0,200,10," ms")+
row("Étirement de l’image",toggle("detection.stretch","Étirement de l’image"))+
'<p class="field-note">À utiliser seulement si le modèle a été entraîné ainsi. Sinon, les proportions sont conservées.</p>',"tune");
$("#system-controls").innerHTML=
card("Source d’images","Écran verrouillé ou fichier enregistré",
'<label for="monitor">Écran de capture</label><select id="monitor" data-setting="capture.monitor" data-number></select>'+
'<p class="field-note">La capture ne suit pas la souris. Placez cet onglet sur l’autre écran pour garder votre vidéo visible.</p>'+
'<button id="screen-source" class="primary-button wide">Utiliser cet écran</button>'+
'<label for="media-path">Image ou vidéo locale</label><div class="input-action"><input id="media-path" type="text" placeholder="C:\\Videos\\exemple.mp4" spellcheck="false"><button id="apply-media" class="secondary-button">Ouvrir</button></div>'+
'<label class="upload-button" for="media-file">'+icon("upload")+'Importer une image ou une vidéo<input id="media-file" type="file" accept=".png,.jpg,.jpeg,.bmp,.mp4,.mkv,.avi,.wmv,.mov" hidden></label>',"screen")+
'<section class="card"><div class="card-heading"><span class="card-icon violet-icon">'+icon("screen")+'</span><div><h2>État du moteur</h2><p>Mesures de l’application, en temps réel</p></div></div><dl class="diagnostics"><div><dt>Moteur</dt><dd id="engine-name">—</dd></div><div><dt>ONNX Runtime</dt><dd id="ort-version">—</dd></div><div><dt>Source active</dt><dd id="source-name">—</dd></div><div><dt>Images traitées</dt><dd id="inferred-count">—</dd></div><div><dt>Trames remplacées</dt><dd id="dropped-count">—</dd></div></dl><div class="system-actions"><button id="reload" class="secondary-button">Recharger le moteur</button><button id="quit" class="danger-button">Fermer NoLimit</button></div></section>';

$("#visual-controls").innerHTML+=card("FOV visuel","Cercle centré sur l’écran de l’overlay",
range("fov.radius","Rayon",10,2000,5," px")+color("fov.color","Couleur")+range("fov.width","Épaisseur",1,6,.5," px")+range("fov.opacity","Opacité",0,1,.01,"",true)+
'<p class="field-note">L’interrupteur contrôle l’affichage du cercle. Son rayon sert également à limiter la sélection lorsque le module Aim est activé.</p>',"box","fov.enabled");
$("#detection-controls").innerHTML+=card("Résolution et zone analysée","Préserver les détails des petits personnages",
select("detection.captureSize","Zone centrale analysée",[[0,"Écran entier"],[320,"320 × 320 pixels"],[640,"640 × 640 pixels"],[960,"960 × 960 pixels"],[1280,"1280 × 1280 pixels"]],true)+
select("detection.inputSize","Résolution d’entrée des modèles dynamiques",[[320,"320 × 320"],[640,"640 × 640"],[960,"960 × 960"],[1280,"1280 × 1280"]],true)+
'<p class="field-note">La zone est centrée sur l’image et limitée à ses dimensions. Aucun objet extérieur à cette zone n’est analysé. Un modèle ONNX à entrée fixe conserve sa résolution imposée ; la seconde option agit seulement sur les dimensions dynamiques. Le moteur est rechargé à chaque changement.</p><p class="field-note" id="resolution-active"></p>');
$("#detection-controls").innerHTML+=card("Suivi et fraîcheur","Compensation courte du mouvement mesuré",
row("Prédiction visuelle",toggle("detection.tracking","Activer la prédiction"))+range("detection.predictionMs","Horizon maximal",0,80,5," ms")+range("detection.staleMs","Expiration des boxes",50,500,10," ms")+
'<p class="field-note">Aucune position n’est lissée. La prédiction est bornée ; désactivez-la si la caméra change brutalement.</p>',"tune");
$("#system-controls").innerHTML+=card("Profil du pipeline","Mesures CPU et capture → soumission du rendu",
'<dl class="diagnostics">'+[["Prétraitement","preprocess-ms"],["ONNX Runtime","run-ms"],["Post-traitement","postprocess-ms"],["File d’attente","queue-ms"],["Latence P50","latency-p50"],["Latence P95","latency-p95"],["CPU du processus","cpu-percent"],["RAM du processus","ram-mb"],["VRAM du processus · adaptateur 0","vram-mb"]].map(([n,k])=>'<div><dt>'+n+'</dt><dd id="'+k+'">—</dd></div>').join("")+'</dl><p class="field-note">La latence physique de l’écran n’est pas mesurée. Les valeurs VRAM incluent les allocations du processus ; ce n’est pas le taux d’occupation du GPU.</p>',"screen");
$("#workshop-controls").innerHTML='<section class="card"><div class="card-heading"><span class="card-icon violet-icon">'+icon("box")+'</span><div><h2>Model Workshop</h2><p>Chaque sélection est confirmée par le moteur natif.</p></div></div><div id="model-list" class="model-list"></div></section>'+card("Modèle réellement utilisé","Identité et contrat vérifiés à l’ouverture de la session ONNX",
'<dl class="diagnostics">'+[["État de la sélection","model-state"],["Fichier actif","active-model"],["Entrée du modèle","model-input"],["Format détecté","effective-format"],["Classes","model-classes"],["Empreinte SHA256","model-hash"],["Génération de session","model-generation"]].map(([n,k])=>'<div><dt>'+n+'</dt><dd id="'+k+'">—</dd></div>').join("")+'</dl><p id="model-error" class="field-note"></p>',"tune");
$("#detection-controls").innerHTML+='<section class="card compact-card"><div class="card-content"><button id="balanced-defaults" class="secondary-button">Appliquer le profil équilibré</button><p class="field-note">Confiance 0,50 · maintien 40 ms · prédiction 40 ms. Les préférences existantes sont conservées tant que vous ne choisissez pas ce profil.</p></div></section>';
$("#balanced-defaults").addEventListener("click",()=>{queue({detection:{confidence:.5,iou:.45,holdMs:40,tracking:true,predictionMs:40,staleMs:150}});renderControls();});
// === Aim Assist - KUSH Control Panel ===
const keybindField = (setting, label) => '<div class="kush-keybind"><input type="text" class="keybind-display" aria-label="'+label+'" data-setting="'+setting+'" readonly placeholder="Non assigné"><button type="button" class="keybind-capture" data-target="'+setting+'">Définir</button><button type="button" class="keybind-clear" data-target="'+setting+'" aria-label="Effacer '+label+'">Effacer</button><select class="keybind-mouse-choice" data-target="'+setting+'" aria-label="Bouton souris pour '+label+'"><option value="">Bouton souris…</option><option value="MouseLeft">Clic gauche</option><option value="MouseRight">Clic droit</option><option value="MouseMiddle">Molette (clic)</option><option value="MouseBack">Bouton souris 4</option><option value="MouseForward">Bouton souris 5</option></select></div>';
const kushToggle = (setting, label) => '<div class="kush-toggle-row"><label>'+label+'</label>'+toggle(setting, label)+'</div>';
const kushSlider = (setting, label, min, max, step, unit) => '<div class="kush-slider-block">'+range(setting, label, min, max, step, unit)+'</div>';
const kushSelect = (setting, label, items) => '<div class="kush-select-row"><label>'+label+'</label><select aria-label="'+label+'" data-setting="'+setting+'" data-number>'+
    items.map(([v,t]) => '<option value="'+v+'">'+t+'</option>').join('')+'</select></div>';
const kushSection = (title, content) => '<section class="kush-card"><div class="kush-card-header"><span class="tiger-section-icon">'+icon("tune")+'</span><h2>'+title+'</h2></div><div class="kush-card-body">'+content+'</div></section>';
const kushActionBtn = (label, id) => '<button id="'+id+'" class="kush-action-btn">'+label+'</button>';

const tigerStatusBar = '<div class="tiger-status-bar"><div class="tiger-status-item"><span class="stat-label">Statut</span><span class="status-row"><span class="status-indicator" id="tiger-status-dot"></span><span id="tiger-status-text">Inactif</span></span></div><div class="tiger-status-item"><span class="stat-label">Phase</span><span id="tiger-phase">—</span></div><div class="tiger-status-item"><span class="stat-label">Clics demandés</span><span id="tiger-shots">0</span></div><div class="tiger-status-item"><span class="stat-label">Sortie MAKCU</span><span id="tiger-acc">—</span></div></div>';

$("#tiger-controls").innerHTML = tigerStatusBar +
  // === Core & Sticky Aim ===
  kushSection('Activation et suivi' +
    '<span class="kush-sub">Activation du module et options de suivi.</span>',
    kushToggle('tiger.enabled', 'Activer Aim Assist') +
    kushToggle('tiger.stickyAim', 'Sticky Aim') +
    kushSlider('tiger.stickyThreshold', 'Rayon d’association Sticky Aim', 0, 100, 1, ' px') +
    kushSlider('tiger.stickyGrace', 'Maintien après une détection manquée', 0, 300, 5, ' ms') +
    '<p class="kush-hint">Sticky Aim privilégie une détection proche de la précédente et conserve brièvement sa dernière position. Tous les mouvements utilisent le même profil. Un raccourci maintenu reste nécessaire.</p>'
  ) +
  // === Mouse & Trajectory ===
  kushSection('Souris et trajectoire' +
    '<span class="kush-sub">Méthode de sortie et réglages du mouvement.</span>',
    kushSelect('tiger.mouseMethod', 'Méthode de sortie', [['1', 'MAKCU USB série (recommandé)']]) +
    '<div class="kush-select-row"><label>Trajectoire</label><span>Profil automatique</span></div><p class="kush-hint">En mode FOV, un système de snapping dédié ferme l’écart en une image, et le gain caméra puis suit la cible avec une avance de vitesse. Le gain se recalibre automatiquement sur les mouvements observés. Force et lissage du snapping règlent l’agressivité ; le gain caméra convertit les crans souris en pixels écran. Les autres modes conservent leur profil automatique.</p>' +
    '<div class=kush-makcu-section>' +
    '<select id="makcu-port" aria-label="Port MAKCU"><option value="COM3">COM3 · port par défaut</option></select>' +
    '<div class="makcu-actions"><button id="makcu-refresh" class="secondary-button" type="button">Actualiser</button><button id="makcu-self-test" class="primary-button" type="button">Tester MAKCU · 3 mouvements</button></div>' +
 '<p id="makcu-status" class="kush-hint" role="status">Le test envoie trois déplacements sans clic. Aim est mis en pause pendant le test puis reprend avec vos réglages.</p></div>' +
    kushSlider('tiger.mouseSensitivity', 'Réactivité du mouvement', 0, 2, 0.05, '') +
    '<p class="kush-hint">Ajuste la durée et la fréquence des corrections dans la limite de vitesse du profil. Zéro suspend les mouvements. En mode FOV, la réactivité du snapping est réglée par « Force du snapping FOV ».</p>' +
    kushSlider('tiger.tremorStrength', 'Force du tremblement', 0, 100, 1, ' %') +
    '<p id="fov-stability-hint" class="kush-hint">En mode FOV, les tremblements ajoutés sont suspendus pour stabiliser le point visé.</p>' +
    kushSlider('tiger.flickSpeed', 'Vitesse du flick', 0, 100, 1, ' %') + 
    kushSlider('tiger.aimTolerance', 'Lissage cible corps', 0, 50, 1, ' px') +
    kushSlider('tiger.aimToleranceHead', 'Lissage cible tete', 0, 50, 1, ' px') +
    kushSlider('tiger.smoothing', 'Lissage (hors FOV)', 0, 100, 1, ' %') +
    kushSlider('tiger.snapStrength', 'Force du snapping FOV', 0, 100, 1, ' %') +
    kushSlider('tiger.snapSmoothing', 'Lissage du snapping FOV', 0, 100, 1, ' %') +
    kushSlider('tiger.cameraGain', 'Gain caméra (px par cran)', 0.5, 4, 0.05, ' px') +
    kushSlider('tiger.reactionTime', 'Delai de reaction minimal', 0, 350, 10, ' ms')
  ) +
  // === Targeting & Keybinds ===
  kushSection('Raccourcis et sélection' +
    '<span class="kush-sub">Deux raccourcis indépendants, un seul suffit.</span>',
    '<div class="kush-keybind-row"><label>Raccourci principal</label>'+keybindField('tiger.aimKeybind', 'Raccourci principal')+'</div>' +
    '<div class="kush-keybind-row"><label>Raccourci secondaire</label>'+keybindField('tiger.secondAimKeybind', 'Raccourci secondaire')+'</div>' +
    '<p class="kush-hint">Cliquez sur le champ ou Définir, puis appuyez sur une touche ou un bouton souris. La liste permet aussi de choisir directement un bouton souris. Échap annule. Une seule touche maintenue parmi les deux suffit. Effacer retire une affectation.</p>' +
    kushToggle('tiger.targetHead', 'Cibler la tête de préférence') +
    '<p class="kush-hint">Tête prioritaire lorsqu’elle est détectée. Sans tête : viseur libre à l’intérieur du corps, recentrage doux au bord ou à l’extérieur. Une tête associée qui réapparaît reprend immédiatement la priorité. Sans classe tête connue dans ESP, la sélection habituelle est conservée.</p>' +
    kushSelect('tiger.detectionArea', 'Critère de sélection', [['1', 'FOV — plus proche du centre'], ['0', 'Plus proche de la souris'], ['2', 'Confiance la plus élevée'], ['3', 'Désactivé']]) +
    '<p class="kush-hint">Seuls les points visés à l’intérieur du cercle centré sur l’écran sont retenus. Le rayon se règle dans ESP → FOV. Les classes marquées « joueur local » dans le modèle sont exclues par le moteur.</p>' +
    kushSelect('tiger.aimBoundary', 'Position corps dans la box', [['0', 'Haut'], ['1', 'Centre'], ['2', 'Bas']]) +
    kushSelect('tiger.headAimBoundary', 'Position tete dans la box', [['0', 'Haut'], ['1', 'Centre'], ['2', 'Bas']])

  ) +
  // === Position dans la box ===
  kushSection('Position dans la box' +
    '<span class="kush-sub">Ajustement horizontal et vertical du point choisi.</span>',
    kushToggle('tiger.xOffsetPctEnabled', 'Position horizontale en pourcentage') +
    kushToggle('tiger.yOffsetPctEnabled', 'Position verticale en pourcentage') +
    kushSlider('tiger.xOffset', 'Décalage horizontal', -100, 100, 1, ' px') +
    kushSlider('tiger.yOffset', 'Décalage vertical', -100, 100, 1, ' px') +
    '<div class="kush-axis-percent">' +
    kushSlider('tiger.xOffsetPct', 'Position horizontale', 0, 100, 1, ' %') +
    kushSlider('tiger.yOffsetPct', 'Position verticale', 0, 100, 1, ' %') +
    '</div>'
  );
// Presentation columns keep related cards together without changing controls.
const tigerCards=[...$("#tiger-controls").querySelectorAll(".kush-card")];
const tigerColumns=document.createElement("div");tigerColumns.className="tiger-columns";
const tigerLeft=document.createElement("div"),tigerRight=document.createElement("div");
tigerLeft.className=tigerRight.className="tiger-column";
tigerCards.forEach((element,index)=>element.classList.add(["tiger-core","tiger-mouse","tiger-bindings","tiger-offsets"][index]));
tigerLeft.append(tigerCards[0],tigerCards[1]);tigerRight.append(tigerCards[2],tigerCards[3]);
tigerColumns.append(tigerLeft,tigerRight);$("#tiger-controls").append(tigerColumns);
// Controls with no engine implementation must not pretend to work.






const keybindCapture=NoLimitKeybinds.install({root:document,available:()=>connected,
 save:(path,value)=>{const patch={};put(patch,path,value);queue(patch);renderControls();}});
let makcuState={connected:false,port:""},makcuTesting=false;
let catalogEntries=[],catalogTime=0,catalogError="",workshopKey="",makcuTime=0;
let settings=null,token="",connected=false,pending={},saving=false,savePromise=null,saveTimer=0,toastTimer=0,knownMonitors="",knownInstance="",latestTelemetry={},revision=0,appliedRevision=0;
const history=[];
function get(obj,path){return path.split(".").reduce((o,k)=>o?.[k],obj);}
function put(obj,path,value){const parts=path.split(".");let o=obj;for(const p of parts.slice(0,-1))o=o[p]??=( {} );o[parts.at(-1)]=value;}
function merge(target,patch){for(const [key,value] of Object.entries(patch)){if(value&&typeof value==="object"&&!Array.isArray(value))merge(target[key]??=( {} ),value);else target[key]=value;}return target;}
function toast(message,error=false){const el=$("#toast");el.textContent=message;el.classList.toggle("error",error);el.hidden=false;clearTimeout(toastTimer);toastTimer=setTimeout(()=>el.hidden=true,4200);}
function connection(ok){
 if(connected!==ok)workshopKey="";
 connected=ok;$("#connection").classList.toggle("online",ok);$("#connection").classList.toggle("offline",!ok);
 $("#connection span").textContent=ok?"Overlay connecté":"Overlay déconnecté";$("#side-dot").classList.toggle("online",ok);
 $("#side-connection").textContent=ok?"Moteur connecté":"Moteur arrêté";
 $$("[data-setting], [data-preset], [data-color], .keybind-capture, .keybind-clear, .keybind-mouse-choice, #makcu-self-test, #makcu-refresh, #makcu-port, #apply-model, #apply-media, #screen-source, #reload, #quit, #model-file, #media-file, #balanced-defaults").forEach(el=>el.disabled=!ok||el.hasAttribute("data-unavailable")||(el.id==="makcu-self-test"&&makcuTesting));
 if(!ok){$$(".model-entry button").forEach(el=>el.disabled=true);keybindCapture.cancel();$("#save-status").textContent="Application hors ligne";}
}
async function session(){const r=await fetch("/api/session",{cache:"no-store",signal:AbortSignal.timeout(10000)});if(!r.ok)throw Error("Connexion locale indisponible");token=(await r.json()).token;}
async function request(path,{method="GET",body,upload=false,retry=true}={}){
 if(method!=="GET"&&!token)await session();
 const headers=method==="GET"?{}:{"X-NoLimit-Token":token,...(!upload?{"Content-Type":"application/json"}:{})};
 const r=await fetch(path,{method,headers,body:body===undefined?undefined:upload?body:JSON.stringify(body),cache:"no-store",signal:AbortSignal.timeout(upload?120000:10000)});
 if(r.status===403&&method!=="GET"&&retry){await session();return request(path,{method,body,upload,retry:false});}
 let value={};try{value=await r.json();}catch{}
 if(!r.ok)throw Error(value.error||"Erreur HTTP "+r.status);
 return value;
}
function updateLabels(){
 if(!settings)return;
 $$("[data-hex]").forEach(el=>el.textContent=String(get(settings,el.dataset.hex)).toUpperCase());
 $$("[data-value]").forEach(el=>{let v=get(settings,el.dataset.value);el.textContent=el.hasAttribute("data-percent")?Math.round(v*100)+" %":Number(v).toLocaleString("fr-FR",{maximumFractionDigits:2})+(el.dataset.unit||"");});
 $$('input[type="range"][data-setting]').forEach(el=>{const v=Number(get(settings,el.dataset.setting));el.style.setProperty("--progress",((v-Number(el.min))/(Number(el.max)-Number(el.min))*100)+"%");});
 for(const axis of ["x","y"]) {
  const slider=$('[data-setting="tiger.'+axis+'OffsetPct"]');
  slider.disabled=!connected||!settings.tiger[axis+"OffsetPctEnabled"];
 }
 $('[data-setting="tiger.tremorStrength"]').disabled=!connected||settings.tiger.detectionArea===1;
 $$('[data-setting="tiger.snapStrength"], [data-setting="tiger.snapSmoothing"], [data-setting="tiger.cameraGain"]').forEach(el=>el.disabled=!connected||settings.tiger.detectionArea!==1);
 $("#fov-stability-hint").hidden=settings.tiger.detectionArea!==1;
 $("#style-caption").textContent=settings.boxes.style==="corners"?"Coins uniquement":"Cadres complets";
 $("#style-width").textContent=settings.boxes.width+" px";
 $("#makcu-self-test").disabled=!connected||makcuTesting;
}
function renderControls(){
 if(!settings)return;
 $$("[data-setting]").forEach(el=>{const value=get(settings,el.dataset.setting);if(el.type==="checkbox")el.checked=!!value;else if(el.classList.contains("keybind-display"))el.value=NoLimitKeybinds.label(value);else if(document.activeElement!==el)el.value=value;});
 if(document.activeElement!==$("#model-path"))$("#model-path").value=settings.model.path;
 if(document.activeElement!==$("#media-path"))$("#media-path").value=settings.capture.path;
 updateLabels();preview(performance.now());
}
function queue(patch){
 if(!connected||!settings)return;
 merge(settings,patch);merge(pending,patch);updateLabels();preview(performance.now());
 $("#save-status").textContent="Application…";if(!saveTimer)saveTimer=setTimeout(()=>{saveTimer=0;flush().catch(()=>{});},80);
}
async function flush(){
 if(savePromise)return savePromise;
 if(!Object.keys(pending).length)return;
 saving=true;
 savePromise=(async()=>{
  try{
   while(Object.keys(pending).length){const patch=pending;pending={};const result=await request("/api/settings",{method:"PATCH",body:patch});revision=Math.max(revision,result.revision);}
  }catch(e){pending={};toast(e.message,true);throw e;}
  finally{saving=false;savePromise=null;}
 })();
 try{return await savePromise;}catch(e){await poll();throw e;}
}
$$("[data-setting]").forEach(el=>el.addEventListener(el.tagName==="SELECT"?"change":"input",()=>{
 const value=el.type==="checkbox"?el.checked:el.type==="range"||el.hasAttribute("data-number")?Number(el.value):el.value;
 const patch={};put(patch,el.dataset.setting,value);queue(patch);
}));
$$("[data-color]").forEach(el=>el.addEventListener("click",()=>queue({boxes:{color:el.dataset.color,rainbow:false}})));
$$("[data-preset]").forEach(el=>el.addEventListener("click",()=>{
 const presets={
 clean:{boxes:{enabled:true,color:"#00ff00",opacity:1,width:1,style:"full",rainbow:false,filled:false},heads:{color:"#ff4d8c",rainbow:false}},
 neon:{boxes:{enabled:true,color:"#a78bfa",opacity:1,width:1.5,style:"corners",rainbow:false,filled:true,fillOpacity:.06},heads:{color:"#38bdf8",rainbow:false}},
 rainbow:{boxes:{enabled:true,opacity:1,width:1.5,style:"full",rainbow:true,speed:.15,filled:false},heads:{rainbow:false}}
 };queue(presets[el.dataset.preset]);renderControls();
}));
const pages={
 esp:["ESP","Le détail fait la différence","Couleurs, contours et effets. Un style qui vous ressemble."],
 detection:["Détection","L’essentiel, bien détecté","Choisissez votre modèle et ajustez les filtres en direct."],
 workshop:["Model Workshop","Le bon modèle, confirmé","Sélectionnez un modèle et vérifiez la session réellement exécutée."],
 tiger:["Aim","Paramètres Aim","Configuration et état du module."],
 system:["Système","Votre moteur, sous contrôle","Source d’images, écran de capture et état du pipeline natif."]
};
$$("[data-tab]").forEach(el=>el.addEventListener("click",()=>{
 const name=el.dataset.tab;if(!pages[name])return;$$("[data-tab]").forEach(b=>b.classList.toggle("active",b===el));$$("[data-panel]").forEach(p=>p.hidden=p.dataset.panel!==name);
 window.scrollTo(0,0);$("#breadcrumb").textContent=pages[name][0];$("#page-title").textContent=pages[name][1];const dot=document.createElement("span");dot.textContent=".";$("#page-title").append(dot);$("#page-description").textContent=pages[name][2];
}));
$("#apply-model").addEventListener("click",()=>queue({model:{path:$("#model-path").value.trim()}}));
$("#apply-media").addEventListener("click",()=>{const path=$("#media-path").value.trim();if(!path)return toast("Choisissez un fichier local.",true);queue({capture:{mode:"file",path}});});
$("#screen-source").addEventListener("click",()=>queue({capture:{mode:"screen"}}));
$("#reload").addEventListener("click",async()=>{try{await flush();await request("/api/action",{method:"POST",body:{action:"reload"}});toast("Rechargement demandé.");}catch(e){toast(e.message,true);}});
$("#quit").addEventListener("click",async()=>{try{await request("/api/action",{method:"POST",body:{action:"quit"}});toast("Fermeture de l’overlay.");}catch(e){toast(e.message,true);}});
async function uploadFile(input,model){
 const file=input.files[0];if(!file)return;
 if(file.size>256*1024*1024){input.value="";return toast("Le fichier dépasse 256 Mo.",true);}
 toast(model?"Import local du modèle…":"Import local du média…");
 try{
  const extension="."+file.name.split(".").at(-1).toLowerCase();
  await request(model?"/api/model":"/api/media?extension="+encodeURIComponent(extension),{method:"POST",body:file,upload:true});
  toast("Fichier importé. Chargement dans le moteur…");await poll();
 }catch(e){toast(e.message,true);}finally{input.value="";}
}
$("#model-file").addEventListener("change",e=>uploadFile(e.target,true));
$("#media-file").addEventListener("change",e=>uploadFile(e.target,false));
function stat(selector,value){$(selector).textContent=value;}
function renderWorkshop(t){
 const labels={unloaded:"Non chargé",loading:"Chargement…",loaded:"Chargé · attente de la première inférence",active:"Actif · inférences confirmées",error:"Erreur de chargement ou d’exécution"};
 stat("#model-state",labels[t.modelState]||"—");stat("#active-model",(t.activeModel||"").split(/[\\/]/).at(-1)||"Aucun");$("#active-model").title=t.activeModel||"";stat("#model-input",t.inputWidth?t.inputWidth+" × "+t.inputHeight:"—");
 stat("#effective-format",t.activeModel?({0:"YOLOv8 / YOLO11",1:"YOLOv5",2:"xyxy"}[t.effectiveFormat]||"—"):"—");stat("#model-classes",t.classCount||"—");
 stat("#model-hash",t.modelFingerprint?t.modelFingerprint.slice(0,16)+"…":"—");stat("#model-generation",t.modelGeneration||"—");
 stat("#model-error",t.modelError?(t.activeModel?"La sélection a échoué. La session précédente reste utilisée : ":"")+t.modelError:"");
 const key=JSON.stringify([catalogEntries,t.activeModel,t.modelState,settings?.model.path,connected]);if(key===workshopKey)return;workshopKey=key;
 const list=$("#model-list");list.replaceChildren();
 const matches=(a,b)=>{a=(a||"").replaceAll("\\","/");return a===b||a.endsWith("/"+b);};
 for(const entry of catalogEntries){
  const active=matches(t.activeModel,entry.path),selected=matches(settings?.model.path,entry.path),loading=selected&&t.modelState==="loading";
  const card=document.createElement("article");card.className="model-entry"+(active?" is-active":"");
  const top=document.createElement("div"),name=document.createElement("h3"),badge=document.createElement("span");top.className="model-title";name.textContent=entry.name;
  badge.className="model-badge";badge.textContent=loading?"CHARGEMENT":selected&&t.modelState==="error"?"ERREUR":active?(t.modelState==="loaded"?"CHARGÉ":"ACTIF"):entry.available?"DISPONIBLE":"ABSENT";top.append(name,badge);
  const version=document.createElement("small");version.textContent=entry.version+(entry.experimental?" · Expérimental":"");
  const description=document.createElement("p");description.textContent=entry.description;
  const button=document.createElement("button");button.className=active?"secondary-button":"primary-button";button.textContent=active?"Recharger ce modèle":"Utiliser ce modèle";button.disabled=!connected||!entry.available||loading;
  button.onclick=async()=>{button.disabled=true;try{await flush();await request("/api/models/select",{method:"POST",body:{id:entry.id}});if(active)await request("/api/action",{method:"POST",body:{action:"reload"}});await poll();}catch(e){toast(e.message,true);}finally{workshopKey="";renderWorkshop(latestTelemetry);}};
  card.append(top,version,description,button);list.append(card);
 }
}

function metrics(t){
 latestTelemetry=t;renderWorkshop(t);
 const resource=(v,u)=>Number.isFinite(v)&&v>=0?v.toFixed(1)+u:"Indisponible";
 for(const [name,key] of [["preprocess-ms","preprocessMs"],["run-ms","runMs"],["postprocess-ms","postprocessMs"],["queue-ms","queueMs"],["latency-p50","latencyP50Ms"],["latency-p95","latencyP95Ms"]])stat("#"+name,resource(t[key]," ms"));
 stat("#cpu-percent",resource(t.cpuPercent," %"));stat("#ram-mb",resource(t.ramMb," Mo"));stat("#vram-mb",resource(t.vramMb," Mo"));
 const number=(v,d=1)=>Number.isFinite(v)?v.toFixed(d):"—";
 stat("#render-fps",number(t.renderFps));stat("#inference-fps",number(t.inferenceFps));stat("#inference-ms",number(t.inferenceMs)+" ms");
 stat("#resolution-active",`Entrée réellement utilisée : ${t.inputWidth||"—"} × ${t.inputHeight||"—"} pixels`);stat("#preview-fps",number(t.renderFps));stat("#raw-count",t.detections??"—");stat("#shown-count",t.displayed??"—");
 stat("#best-score",number(t.bestScore,3));
 // Aim telemetry
 const phases=["—","Réaction","Flick","Correction","Tracking","Verrouillé"];
 const dot=$("#tiger-status-dot");
 if(makcuTesting||t.aimPaused){dot.className="status-indicator";$("#tiger-status-text").textContent="Pause · test MAKCU";}
 else if(!settings?.tiger.enabled){dot.className="status-indicator";$("#tiger-status-text").textContent="Désactivé";}
 else if(settings.tiger.mouseMethod===1&&!makcuState.connected){dot.className="status-indicator";$("#tiger-status-text").textContent="Connectez le MAKCU avec le test";}
 else if(settings.tiger.detectionArea===3){dot.className="status-indicator";$("#tiger-status-text").textContent="Sélection désactivée";}
 else if(!settings.tiger.aimKeybind&&!settings.tiger.secondAimKeybind){dot.className="status-indicator";$("#tiger-status-text").textContent="Affectez un raccourci";}
 else if(t.tigerActive){dot.className="status-indicator active";$("#tiger-status-text").textContent="Actif — Cible suivie";}
 else if(t.tigerTargetX>=0){dot.className="status-indicator tracking";$("#tiger-status-text").textContent="Cible détectée";}
 else{dot.className="status-indicator";$("#tiger-status-text").textContent="En attente d’une touche";}
 $("#tiger-phase").textContent=phases[t.tigerAimPhase]||phases[0];
 $("#tiger-shots").textContent=t.tigerShotsFired||0;
 $("#tiger-acc").textContent=makcuState.connected?"Connectée":"Déconnectée";stat("#capture-ms",number(t.captureMs,2)+" ms");stat("#frame-age",number(t.frameAgeMs,1)+" ms");
 stat("#engine-name",t.model||"Chargement…");stat("#ort-version",t.ort||"—");stat("#source-name",t.source||"—");
 stat("#inferred-count",(t.inferred??0).toLocaleString("fr-FR"));stat("#dropped-count",(t.dropped??0).toLocaleString("fr-FR"));
 if(Number.isFinite(t.renderFps)){history.push(t.renderFps);if(history.length>40)history.shift();const max=Math.max(60,...history);$("#fps-line").setAttribute("points",history.map((v,i)=>(i/39*130).toFixed(1)+","+(28-v/max*24).toFixed(1)).join(" "));}
}
let polling=false;
async function poll(){
 if(polling)return;polling=true;
 let stateReached=false;
 try{
  const data=await request("/api/state");stateReached=true;
  if(data.instanceId&&knownInstance!==data.instanceId){knownInstance=data.instanceId;revision=0;token="";catalogTime=0;workshopKey="";}
  if(!token)await session();connection(true);
  const key=JSON.stringify(data.monitors);
  if(key!==knownMonitors){knownMonitors=key;$("#monitor").replaceChildren(...data.monitors.map((name,index)=>{const option=document.createElement("option");option.value=index;option.textContent=name;return option;}));}
  const fresh=data.revision>=revision;revision=Math.max(revision,data.revision);appliedRevision=data.appliedRevision;
  if(fresh&&!saving&&!Object.keys(pending).length){settings=data.settings;renderControls();}
  if(Date.now()-catalogTime>2000){catalogTime=Date.now();try{const c=await request("/api/models");catalogEntries=c.models;catalogError="";}catch(e){catalogError="Catalogue des modèles : "+e.message;}}
  if(Date.now()-makcuTime>2000){makcuTime=Date.now();await refreshMakcuUI();}
  metrics(data.telemetry);
  const error=data.telemetry.error||data.warning||catalogError||"";
  $("#error-banner").hidden=!error;$("#error-banner").textContent=error;
  $("#save-status").textContent=error?"Vérifier le moteur":saving||Object.keys(pending).length||revision!==appliedRevision?"Application…":"Réglages sauvegardés";
 }catch(e){if(!stateReached){connection(false);token="";$("#save-status").textContent="Lancez NoLimit.exe pour vous reconnecter";}else console.error("poll: erreur de rendu locale",e);}
 finally{polling=false;}
}
function hueColor(style,ms){return style.rainbow?"hsl("+((ms/1000*style.speed*360)%360)+" 100% 50%)":style.color;}
function preview(ms){
 if(!settings)return;
 const f=settings.fov,fc=$("#preview-fov");fc.style.display=f.enabled?"":"none";fc.setAttribute("r",f.radius/1080*330);fc.setAttribute("stroke",f.color);fc.setAttribute("stroke-width",f.width);fc.style.opacity=f.opacity;
 const b=settings.boxes,h=settings.heads;
 const bc=hueColor(b,ms),hc=hueColor(h,ms);
 $("#preview-body").style.display=b.enabled?"":"none";
 $("#preview-body").style.opacity=b.opacity;
 $("#preview-full").style.display=b.style==="full"?"":"none";$("#preview-corners").style.display=b.style==="corners"?"":"none";
 for(const el of [$("#preview-full"),$("#preview-corners")]){el.setAttribute("stroke",bc);el.setAttribute("stroke-width",b.width);}
 $("#preview-fill").setAttribute("fill",bc);$("#preview-fill").style.opacity=b.filled?b.fillOpacity:0;
 $("#preview-head").style.display=h.enabled&&h.classId>=0?"":"none";$("#preview-head").setAttribute("stroke",hc);$("#preview-head").setAttribute("stroke-width",h.width);$("#preview-head").style.opacity=h.opacity;$("#preview-head").setAttribute("stroke-dasharray",h.style==="corners"?"13 28 26 29 26 28 26 29 13":"");$("#preview-head").setAttribute("fill",h.filled?hc:"none");$("#preview-head").setAttribute("fill-opacity",h.fillOpacity);
 $("#preview-fps").style.color=settings.hud.color;$("#preview-fps").style.display=settings.hud.fps?"":"none";
}
function animate(ms){if(settings&&(settings.boxes.rainbow||settings.heads.rainbow))preview(ms);requestAnimationFrame(animate);}
connection(false);poll();setInterval(poll,400);requestAnimationFrame(animate);

async function refreshMakcuUI(){
 try{
  const data=await request("/api/makcu");makcuState=data;
  const selected=$("#makcu-port").value;
  const options=[new Option("COM3 · port par défaut","COM3")];
  for(const port of data.ports)if(port.port!=="COM3")options.push(new Option(port.port+" · "+(port.label||"Port série"),port.port));
  if(document.activeElement!==$("#makcu-port")){
   $("#makcu-port").replaceChildren(...options);
   $("#makcu-port").value=options.some(o=>o.value===selected)?selected:"COM3";
  }
  $("#makcu-status").textContent=data.connected?"MAKCU connecté sur "+data.port+" · "+data.baud.toLocaleString("fr-FR")+" bauds":"Non connecté. COM3 est présélectionné. Branchez l’USB de commande ; choisissez un autre port si nécessaire.";
 }catch(e){$("#makcu-status").textContent=e.message;}
}
$("#makcu-refresh").addEventListener("click",refreshMakcuUI);
$("#makcu-self-test").addEventListener("click",async()=>{
 if(makcuTesting||!connected)return;
 makcuTesting=true;$("#makcu-self-test").disabled=true;
 $("#makcu-status").textContent="Pause d’Aim, identification du MAKCU, puis trois petits déplacements…";
 try{
  const result=await request("/api/makcu/test",{method:"POST",body:{port:$("#makcu-port").value}});
  makcuState=result;$("#makcu-status").textContent="Test envoyé : "+result.movements+" mouvements sur "+result.port+". Aucun clic envoyé.";
  toast("MAKCU : trois commandes de déplacement envoyées.");
 }catch(e){$("#makcu-status").textContent=e.message;toast(e.message,true);}
 finally{makcuTesting=false;$("#makcu-self-test").disabled=!connected;}
});
refreshMakcuUI();
