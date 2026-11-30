"""Modify app.js to add Tiger Bot UI and metrics."""
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\web\app.js', 'r', encoding='utf-8') as f:
    js = f.read()

# 1. Add Tiger Bot UI insertion at the end of the initial controls rendering
# Find the FOV card insertion and add tiger controls after it
fov_line = '$("#visual-controls").innerHTML+=card("FOV visuel"'

# Find where detection controls end and insert tiger panel
# Look for '#detection-con' to find the end of detection section
marker = '$("#detection-con'
pos = js.find(marker)
if pos < 0:
    # Try to find end of all control injections - look for the metrics function
    metrics_pos = js.find('function metrics')
    if metrics_pos > 0:
        # Find the last line before metrics function
        insert_pos = metrics_pos
        # Go backwards to find the last complete statement
        while insert_pos > 0 and js[insert_pos] != ';' and js[insert_pos] != '\n':
            insert_pos -= 1
        if insert_pos > 0:
            insert_pos += 1
    else:
        insert_pos = len(js)
else:
    # Find the end of this block - look for next function or end
    insert_pos = js.find('\n', pos)
    while insert_pos > 0 and insert_pos < len(js):
        if js[insert_pos:insert_pos+4] == 'func' or js[insert_pos:insert_pos+4] == 'let ' or js[insert_pos:insert_pos+4] == 'con ':
            break
        next_newline = js.find('\n', insert_pos + 1)
        if next_newline < 0:
            insert_pos = len(js)
            break
        # Check if we've reached the metrics function or connection function
        if 'function metrics' in js[insert_pos:next_newline] or 'function connection' in js[insert_pos:next_newline]:
            break
        insert_pos = next_newline

# Tiger Bot UI HTML template
tiger_ui = '''
// === Tiger Bot — Aim assist humanisé ===
const tigerModes=[["0","Toujours"],["1","Sur touche"],["2","ADS uniquement"]];
const skillLevels=[["0.0","Novice"],["0.25","Intermédiaire"],["0.5","Avancé"],["0.75","Expert"],["1.0","Professionnel"]];
$("#tiger-controls").innerHTML=
card("Tiger Bot","Aim assist humanisé — mouvements basés sur modèles biomécaniques",
'<div class="tiger-status"><div class="status-indicator" id="tiger-status-dot"></div><span id="tiger-status-text">Inactif</span></div>'+
'<div class="tiger-stats"><div><span class="stat-label">Phase</span><span id="tiger-phase">—</span></div><div><span class="stat-label">Tirs</span><span id="tiger-shots">0</span></div><div><span class="stat-label">Précision</span><span id="tiger-acc">—</span></div></div>'+
range("tiger.skillLevel","Niveau de compétence",0,1,.05,"",true)+
row("Prioriser la tête",toggle("tiger.targetHead","Visée tête prioritaire"))+
row("Suivi actif",toggle("tiger.trackTarget","Tracking cible mobile"))+
row("Tir automatique",toggle("tiger.autoFire","Tirer quand sur cible"))+
select("tiger.aimKey","Déclencheur",tigerModes,true)+
range("tiger.reactionTime","Temps de réaction",50,350,5," ms")+
range("tiger.hipfireFov","FOV hipfire",5,90,1,"°")+
range("tiger.adsFov","FOV ADS",3,45,1,"°")+
row("Mode ADS",toggle("tiger.adsMode","ADS actif"))+
range("tiger.predictionTicks","Prédiction",0,10,1," ticks")+
row("Prédiction",toggle("tiger.predictionEnabled","Prédiction activée"))+
range("tiger.hitboxPadding","Padding hitbox",-10,10,1," px")+
range("tiger.smoothing","Lissage",0,100,1,"%",true),"tune","tiger.enabled");
$("#tiger-controls").innerHTML+=card("Statistiques avancées","Trajectoires et modèles",
'<div class="sci-models"><dl>'+
'<dt>Minimum Jerk (Flash & Hogan 1985)</dt><dd id="tiger-mj">•</dd>'+
'<dt>Sigma-Lognormal (Plamondon 1995)</dt><dd id="tiger-sl">•</dd>'+
'<dt>Fitts Law (1954)</dt><dd id="tiger-fl">•</dd>'+
'<dt>Signal-Dependent Noise (Harris & Wolpert 1998)</dt><dd id="tiger-sdn">•</dd>'+
'<dt>Intermittent Control (Gawthrop & Loram 2011)</dt><dd id="tiger-ic">•</dd>'+
'</dl></div>','analytics");
'''

# Insert before metrics function
metrics_func = js.find('\nfunction metrics(')
if metrics_func > 0:
    js = js[:metrics_func] + tiger_ui + js[metrics_func:]
    print(f"Inserted Tiger UI at position {metrics_func}")
else:
    print("Could not find metrics function - appending at end")
    js += tiger_ui

# 2. Update the metrics function to handle Tiger Bot telemetry
old_metrics = ''' stat("#best-score",number(t.bestScore,3));'''
new_metrics = ''' stat("#best-score",number(t.bestScore,3));
 // Tiger Bot telemetry
 const phases=["—","Réaction","Flick","Correction","Tracking","Verrouillé"];
 const dot=$("#tiger-status-dot");
 if(t.tigerActive){dot.className="status-indicator active";$("#tiger-status-text").textContent="Actif — Cible suivie";}
 else if(t.tigerTargetX>=0){dot.className="status-indicator tracking";$("#tiger-status-text").textContent="Cible détectée";}
 else{dot.className="status-indicator";$("#tiger-status-text").textContent="Inactif";}
 $("#tiger-phase").textContent=phases[t.tigerAimPhase]||phases[0];
 $("#tiger-shots").textContent=t.tigerShotsFired||0;
 const acc=t.tigerShotsHit>0?(t.tigerShotsHit/t.tigerShotsFired*100).toFixed(1)+"%":"—";
 $("#tiger-acc").textContent=acc;'''

if old_metrics in js:
    js = js.replace(old_metrics, new_metrics)
    print("Updated Tiger Bot metrics telemetry")
else:
    print(f"WARN: Could not find metrics insertion point - searching for 'bestScore'")
    if 'bestScore' in js:
        print("bestScore found in file")

with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\web\app.js', 'w', encoding='utf-8') as f:
    f.write(js)

print(f"Done - file size: {len(js)} chars")