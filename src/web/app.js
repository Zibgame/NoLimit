"use strict";
const $=s=>document.querySelector(s),$$=s=>[...document.querySelectorAll(s)];
const {id, icon, toggle, row, range, color, select, card, tile, tiles, keybindField, kushToggle, kushSlider, kushSelect, kushSection}=NoLimitComponents;
const formats=[["1","Raw YOLOv5"],["0","Raw YOLOv8 / YOLO11"],["2","Final xyxy"]];
const styles=[["full","Full rectangle"],["corners","Corner box"]];
const classes=[["-1","All classes"],["0","Class 0"],["1","Class 1"]];
const swatches='<div class="swatches">'+["#00ff00","#a78bfa","#38bdf8","#fb7185","#fbbf24"].map((c,i)=>'<button class="swatch '+["lime","purple","blue","rose","amber"][i]+'" data-color="'+c+'" aria-label="Color '+c+'"></button>').join("")+'</div>';
$("#visual-controls").innerHTML=
card("Boxes","Style detection outlines",
tiles(
 tile(color("boxes.color","Primary color")+swatches),
 tile(range("boxes.width","Thickness",1,6,.5," px")),
 tile(range("boxes.opacity","Opacity",0,1,.01,"",true)),
 tile(select("boxes.style","Box style",styles)),
 tile(select("boxes.classId","Box class",[["-1","All non-head classes"]],true))
)+
'<div class="effect-panel">'+row('Rainbow effect <span class="mini-badge">ANIMATED</span>',toggle("boxes.rainbow","Enable rainbow"),"Cycles through the color spectrum.")+'<div class="rainbow-strip"></div>'+range("boxes.speed","Animation speed",.02,2,.01," Hz")+'</div>'+
tile(row("Box fill",toggle("boxes.filled","Fill boxes"),"Adds a translucent fill inside each box.")+
range("boxes.fillOpacity","Fill opacity",0,.5,.01,"",true),true),"box","boxes.enabled")+
card("Head boxes","Separate style for the assigned class",
select("heads.classId","Model head class",[["-2","Auto (model labels)"],["-1","Unassigned"],["0","Class 0"],["1","Class 1"]],true)+
'<p class="field-note">Auto uses every head label in the loaded model. A manual selection overrides it.</p>'+
tiles(
 tile(color("heads.color","Head box color")),
 tile(range("heads.width","Thickness",1,6,.5," px")),
 tile(range("heads.opacity","Opacity",0,1,.01,"",true)),
 tile(select("heads.style","Shape",styles))
)+
row("Head box rainbow",toggle("heads.rainbow","Head box rainbow"))+
range("heads.speed","Rainbow speed",.02,2,.01," Hz")+row("Head box fill",toggle("heads.filled","Fill head boxes"))+range("heads.fillOpacity","Fill opacity",0,.5,.01,"",true),"box","heads.enabled")+
'<section class="card compact-card">'+row("<h2>FPS counter</h2>",'<input class="small-color" type="color" aria-label="FPS counter color" data-setting="hud.color">'+toggle("hud.fps","Show FPS"),"Overlay render FPS")+'</section>';
$("#detection-controls").innerHTML=
card("ONNX model","Native inference on this computer",
'<label for="model-path">Model file</label><div class="input-action"><input id="model-path" type="text" placeholder="models/fortnite.onnx" spellcheck="false"><button id="apply-model" class="primary-button">Load</button></div>'+
'<label class="upload-button" for="model-file">'+icon("upload")+'Import an ONNX file<input id="model-file" type="file" accept=".onnx" class="file-picker"></label><p class="field-note">Local import up to 256 MB.</p>'+
select("detection.format","Output format",formats,true)+
row("CPU inference",toggle("detection.cpu","Use CPU"))+
'<p class="field-note">Turn off to use DirectML GPU acceleration.</p>',"tune")+
card("Filters and stability","Control which detections appear",
tiles(
 tile(range("detection.confidence","Minimum confidence",.01,1,.01)),
 tile(range("detection.iou","NMS threshold",0,1,.01)),
 tile(select("detection.classFilter","Class filter",classes,true)),
 tile(range("detection.holdMs","Box hold time",0,200,10," ms"))
)+
row("Stretch image",toggle("detection.stretch","Stretch image"))+
'<p class="field-note">Use only with models trained on stretched images. The default preserves aspect ratio.</p>',"tune");
$("#system-controls").innerHTML=
card("Capture source","Select a display or saved media",
'<label for="monitor">Capture display</label><select id="monitor" data-setting="capture.monitor" data-number></select>'+
'<p class="field-note">Capture stays on the selected display. MBve this tab to another display to keep your video visible.</p>'+
'<button id="screen-source" class="primary-button wide">Use this display</button>'+
'<label for="media-path">Local image or video</label><div class="input-action"><input id="media-path" type="text" placeholder="C:\\Videos\\example.mp4" spellcheck="false"><button id="apply-media" class="secondary-button">Open</button></div>'+
'<label class="upload-button" for="media-file">'+icon("upload")+'Import image or video<input id="media-file" type="file" accept=".png,.jpg,.jpeg,.bmp,.mp4,.mkv,.avi,.wmv,.mov" class="file-picker"></label>',"screen")+
'<section class="card compact-card"><div class="card-content">'+row("Always on top",toggle("overlay.alwaysOnTop","Keep the overlay above other windows"),"Keeps the borderless overlay above other applications, including after Alt+Tab. Clicks still pass through and the overlay never takes keyboard focus.")+'</div></section>'+
card("Stream visibility","Choose who sees the overlay",
row("Show overlay in screen sharing",toggle("overlay.shareInCapture","Show overlay in screen sharing"),
"Turn on when sharing your display from OBS or Discord. Turn off to exclude the overlay from compatible Windows captures. Check the preview for the capture source you selected.")+
'<p class="field-note" id="stream-visibility-status" role="status">Waiting for Windows…</p>',"screen")+
'<section class="card"><div class="card-heading"><span class="card-icon violet-icon">'+icon("screen")+'</span><div><h2>Engine status</h2><p>Live engine measurements</p></div></div><dl class="diagnostics"><div><dt>Engine</dt><dd id="engine-name">—</dd></div><div><dt>ONNX Runtime</dt><dd id="ort-version">—</dd></div><div><dt>Active source</dt><dd id="source-name">—</dd></div><div><dt>Frames processed</dt><dd id="inferred-count">—</dd></div><div><dt>Frames dropped</dt><dd id="dropped-count">—</dd></div></dl><div class="system-actions"><button id="reload" class="secondary-button">Reload engine</button><button id="quit" class="danger-button">Close NoLimit</button></div></section>';

$("#visual-controls").innerHTML+=card("Field of view","Circle centered on the overlay",
tiles(
 tile(range("fov.radius","Radius",10,2000,5," px")),
 tile(color("fov.color","Color")),
 tile(range("fov.width","Thickness",1,6,.5," px")),
 tile(range("fov.opacity","Opacity",0,1,.01,"",true))
)+
'<p class="field-note">The switch shows or hides the circle. Its radius also limits selection when Aim is active.</p>',"box","fov.enabled");
$("#detection-controls").innerHTML+=card("Resolution and capture area","Preserve detail in small detections",
select("detection.captureSize","Center crop",[[0,"Full display"],[320,"320 × 320 pixels"],[640,"640 × 640 pixels"],[960,"960 × 960 pixels"],[1280,"1280 × 1280 pixels"]],true)+
select("detection.inputSize","Dynamic model input size",[[320,"320 × 320"],[640,"640 × 640"],[960,"960 × 960"],[1280,"1280 × 1280"]],true)+
'<p class="field-note">The crop stays centered and within the source dimensions. Fixed-size models keep their input size. Changes reload the engine.</p><p class="field-note" id="resolution-active"></p>');
$("#detection-controls").innerHTML+=card("Tracking and freshness","Short prediction from measured motion",
row("Visual prediction",toggle("detection.tracking","Enable prediction"))+range("detection.predictionMs","Maximum prediction window",0,80,5," ms")+range("detection.staleMs","Box expiration",50,500,10," ms")+
'<p class="field-note">Prediction is bounded. Turn it off when the camera moves abruptly.</p>',"tune");
$("#system-controls").innerHTML+=card("Pipeline profile","Process metrics and capture-to-render timings",
'<dl class="diagnostics">'+[["Preprocessing","preprocess-ms"],["ONNX Runtime","run-ms"],["Postprocessing","postprocess-ms"],["Queue","queue-ms"],["Latency P50","latency-p50"],["Latency P95","latency-p95"],["Process CPU","cpu-percent"],["Process RAM","ram-mb"],["Process VRAM · adapter 0","vram-mb"]].map(([n,k])=>'<div><dt>'+n+'</dt><dd id="'+k+'">—</dd></div>').join("")+'</dl><p class="field-note">Latency ends at render submission. VRAM reports process allocations.</p>',"screen");
$("#workshop-controls").innerHTML='<section class="card"><div class="card-heading"><span class="card-icon violet-icon">'+icon("box")+'</span><div><h2>Model Workshop</h2><p>The native engine confirms each model selection.</p></div></div><div id="model-list" class="model-list"></div></section>'+card("Active model","Model identity and input details verified when the ONNX session opens",
'<dl class="diagnostics">'+[["Selection status","model-state"],["Active file","active-model"],["Model input","model-input"],["Detected format","effective-format"],["Classes","model-classes"],["SHA-256 fingerprint","model-hash"],["Session generation","model-generation"]].map(([n,k])=>'<div><dt>'+n+'</dt><dd id="'+k+'">—</dd></div>').join("")+'</dl><p id="model-error" class="field-note"></p>',"tune");
$("#detection-controls").innerHTML+='<section class="card compact-card"><div class="card-content"><button id="balanced-defaults" class="secondary-button">Apply balanced preset</button><p class="field-note">Confidence 0.50 · hold 40 ms · prediction 40 ms.</p></div></section>';
$("#balanced-defaults").addEventListener("click",()=>{queue({detection:{confidence:.5,iou:.45,holdMs:40,tracking:true,predictionMs:40,staleMs:150}});renderControls();});
// === Aim Assist - KUSH Control Panel ===
const tigerStatusBar = '<div class="tiger-status-bar"><div class="tiger-status-item"><span class="stat-label">Status</span><span class="status-row"><span class="status-indicator" id="tiger-status-dot"></span><span id="tiger-status-text">Inactive</span></span></div><div class="tiger-status-item"><span class="stat-label">Phase</span><span id="tiger-phase">—</span></div><div class="tiger-status-item"><span class="stat-label">Engine</span><span id="tiger-shots">AimBuddy</span></div><div class="tiger-status-item"><span class="stat-label">MAKCU output</span><span id="tiger-acc">—</span></div></div>';

$("#tiger-controls").innerHTML=tigerStatusBar+
 kushSection('Tracking &amp; tuning',
  '<div class="tracking-groups">'+
  '<section class="tracking-group"><h3>Response</h3>'+
  kushToggle('tiger.enabled','Enable Aim Assist')+
  kushToggle('tiger.autoBodyInFov','Auto aim at body in FOV')+
  kushSlider('tiger.mouseSensitivity','Assist strength',0,2,.05,'')+
  kushSlider('tiger.flickSpeed','Acquisition speed',0,100,1,' %')+
  kushSlider('tiger.cameraGain','Initial camera gain',.1,8,.05,' px / count')+
  '<p class="kush-hint">Initial gain estimates how many screen pixels one mouse count moves before automatic calibration.</p>'+
  '</section><section class="tracking-group"><h3>Movement compensation</h3>'+
  kushToggle('tiger.strafeCompensation','Strafe Compensation')+
  '<p class="kush-hint">A/Q or D indicates direction. Compensation requires visible background motion, so a held key against a wall is not enough.</p>'+
  kushSlider('tiger.strafeIntensity','Strafe intensity',0,1,.05,'')+
  kushToggle('tiger.strafeInverted','Invert strafe direction')+
  kushToggle('tiger.innerBoxEnabled','Enable Inner Box')+
  kushSlider('tiger.innerBoxWidthPct','Inner Box Width',10,100,1,' %')+
  kushToggle('tiger.innerBoxDebug','Show inner box in Debug')+
  '<p class="kush-hint">When enabled and below 100%, the inner zone leaves the reticle free. In a side margin, the correction lands slightly inside the edge to account for mouse rounding. Debug: green detection, blue inner box, orange margins.</p>'+
  '<p class="kush-hint">Turn both options off to use standard AimBuddy movement. Your settings are saved for next time.</p>'+
  '</section><section class="tracking-group"><h3>Target stability</h3>'+
  kushToggle('tiger.stickyAim','Sticky aim')+
  '<p class="kush-hint">Keeps the acquired target while visible. After a brief miss, resumes on the same track when it returns.</p>'+
  kushToggle('tiger.preciseLock','Precise lock')+
  '<p class="kush-hint">Keeps the selected target and follows its configured head or body point. Applies Bézier when enabled. Uses mouse resolution instead of box tolerance.</p>'+
  kushToggle('tiger.preferReticleTarget','Prefer box under reticle')+
  '<p class="kush-hint">Picks the nearest target in the FOV. In Cursor mode, moving onto a different box can transfer the lock.</p>'+
  kushToggle('tiger.fastHandoff','Fast target handoff')+
  '<p class="kush-hint">With Sticky aim, fast handoff starts after the reticle reaches the box. During approach, the recovery delay protects the current target.</p>'+
  kushToggle('tiger.finishBriefAcquisition','Continue on brief detection loss')+
  '<p class="kush-hint">Experimental. Uses the last observation for up to 75 ms during an acquisition while the binding stays held.</p>'+
  kushSlider('tiger.stickyGrace','Target loss grace period',50,300,5,' ms')+
  kushSlider('tiger.aimTolerance','Minimum body tolerance',0,50,1,' px')+
  kushSlider('tiger.aimToleranceHead','Head-priority tolerance',0,50,1,' px')+
  '<p class="kush-hint">Tolerance sets the minimum correction distance. 0 keeps the native 2 px minimum.</p>'+
  '</section></div><details class="speed-lab"><summary>Developer controls <span>Speed &amp; response</span></summary><div class="tracking-groups">'+
  '<div>'+kushSlider('tiger.speedCeiling','Speed ceiling',800,12800,100,' px/s')+
  '<p class="kush-hint">Maximum at 100% acquisition speed. Strength still applies.</p></div>'+
  '<div>'+kushSlider('tiger.responsePct','Response',25,250,5,' %')+
  '<p class="kush-hint">Reaction to position error and camera feedback.</p></div>'+
  '<div>'+kushSlider('tiger.travelPct','Pending travel limit',25,250,5,' %')+
  '<p class="kush-hint">Maximum unconfirmed movement. Higher values can overshoot.</p></div>'+
  '<div>'+kushSlider('tiger.pacingPct','Distance pacing',25,300,5,' %')+
  '<p class="kush-hint">How fast the travel budget is spent far from the target.</p></div>'+
  '<div>'+kushSlider('tiger.rampExponent','Ramp exponent',25,300,5,' %')+
  '<p class="kush-hint">Below 100% accelerates earlier. Enable minimum jerk in Humanization.</p></div>'+
  '</div></details>')+
 kushSection('MAKCU device',
  '<select id="makcu-port" aria-label="MAKCU port"><option value="Auto">Auto · Toolkit virtual port</option></select>'+
  '<div class="makcu-actions"><button id="makcu-refresh" class="secondary-button" type="button">Refresh</button><button id="makcu-self-test" class="primary-button" type="button">Test MAKCU · 3 movements</button></div>'+
  '<p id="makcu-status" class="kush-hint" role="status">Connect MAKCU to the selected serial port.</p>')+
 kushSection('Bindings and selection',
  '<div class="kush-keybind-row"><label>Primary binding</label>'+keybindField('tiger.aimKeybind','Primary binding')+'</div>'+
  '<div class="kush-keybind-row"><label>Secondary binding</label>'+keybindField('tiger.secondAimKeybind','Secondary binding')+'</div>'+
  kushToggle('tiger.secondaryFovEnabled','Use ADS FOV while holding the secondary binding')+
  kushSlider('tiger.secondaryFovRadius','ADS FOV radius',10,2000,5,' px')+
  '<p class="kush-hint">Hold the assigned secondary binding to switch FOV. Release to restore the default radius.</p>'+
  kushToggle('tiger.targetHead','Prioritize head box')+
  '<p class="kush-hint">Assign the head class in ESP. AimBuddy estimates an upper-body point when no head class is assigned.</p>'+
  kushSelect('tiger.detectionArea','Selection',[['1','FOV center'],['0','Cursor'],['2','Confidence'],['3','Disabled']])+
  kushSelect('tiger.aimClassFilter','Aim target class',[[-1,'All classes']])+
  kushSelect('tiger.aimBoundary','Automatic target point',[['0','Chest'],['1','Center']])+
  kushToggle('tiger.yOffsetPctEnabled','Custom body height')+
  kushSlider('tiger.yOffsetPct','Body box height',0,100,1,' %')+
  kushSlider('tiger.headHeightPct','Head box height',0,100,1,' %')+
  '<p class="kush-hint">0% is the top, 50% the middle, and 100% the bottom. A measured head box takes priority when enabled.</p>');
const [tigerTuning,tigerDevice,tigerBindings]=$("#tiger-controls").querySelectorAll(".kush-card");
const tigerColumns=document.createElement("div");tigerColumns.className="tiger-columns";
tigerTuning.classList.add("tiger-tuning");
tigerDevice.classList.add("tiger-mouse");
tigerBindings.classList.add("tiger-bindings");
tigerColumns.append(tigerTuning,tigerBindings,tigerDevice);
$("#tiger-controls").append(tigerColumns);
const humanPane=document.createElement("div");humanPane.id="aim-humanization";humanPane.className="tiger-columns";humanPane.style.display="none";
humanPane.innerHTML='<div class="tiger-column"><p class="kush-hint">These independent effects yield during close acquisitions and fast tracking. Higher settings can reduce responsiveness.</p>'+
 kushSection('Progressive acquisition',kushToggle('tiger.humanizationEnabled','Enable minimum jerk')+kushSlider('tiger.humanizationRampMs','Speed ramp duration',0,120,5,' ms')+'<p class="kush-hint">Gradually increases the speed limit at acquisition.</p>')+
 kushSection('Bézier curve',kushToggle('tiger.bezierEnabled','Enable Bézier shaping')+kushSlider('tiger.bezierCurvature','Lateral curvature',0,.2,.01,'')+kushSlider('tiger.bezierDurationMs','Curve duration',20,300,10,' ms')+'<p class="kush-hint">Adds a slight curve at acquisition that fades near the reference point.</p>')+
 kushSection('Micro-variation',kushToggle('tiger.tremorEnabled','Enable micro-variation')+kushSlider('tiger.tremorAmplitudePx','Amplitude',0,1.5,.05,' px')+kushSlider('tiger.tremorFrequencyHz','Average rate',1,20,.5,' Hz')+'<p class="kush-hint">Smooth, irregular variation fades near the reference point and stops at rest. Sub-count amplitudes may not be visible.</p>')+'</div><div class="tiger-column">'+
 kushSection('Smoothing',kushToggle('tiger.motionSmoothingEnabled','Enable smoothing')+kushSlider('tiger.motionSmoothingMs','Time constant',0,12,1,' ms')+'<p class="kush-hint">Smooths velocity. Higher values reduce responsiveness.</p>')+
 kushSection('Smooth transitions',kushToggle('tiger.transitionsEnabled','Enable transitions')+kushSlider('tiger.transitionMs','Transition duration',10,120,5,' ms')+'<p class="kush-hint">Softens early direction changes using the shared smoothing filter.</p>')+'</div>';
const recoilPane=document.createElement("div");recoilPane.id="aim-recoil";recoilPane.className="tiger-columns";recoilPane.style.display="none";
recoilPane.innerHTML='<div class="tiger-column">'+kushSection('Recoil Dynamics',kushToggle('tiger.recoilEnabled','Enable recoil compensation')+'<p class="kush-hint">Runs while left click is held and stops on release. Active AimBuddy tracking takes priority.</p>'+kushSlider('tiger.recoilVerticalSpeed','Vertical speed',0,500,1,' counts/s')+kushSlider('tiger.recoilLeftLimit','Left excursion limit',0,100,1,' counts')+kushSlider('tiger.recoilRightLimit','Right excursion limit',0,100,1,' counts')+kushSlider('tiger.recoilLateralHz','Average lateral rate',.2,12,.2,' Hz')+'<p class="kush-hint">Vertical speed sets the average downward rate. Lateral limits are measured in device counts from the start of each press. Set both to zero to disable lateral movement.</p>')+'</div><div class="tiger-column">'+kushSection('Motion profile',kushSlider('tiger.recoilSmoothingMs','Smoothing',0,50,1,' ms')+kushSlider('tiger.recoilHumanization','Variation intensity',0,5,.05,'')+kushSlider('tiger.recoilAccelerationMs','Acceleration ramp',0,500,5,' ms')+kushSlider('tiger.recoilDelayMs','Activation delay',0,1000,5,' ms')+'<p class="kush-hint">Smoothing softens speed changes. Variation ranges from steady descent at 0 to stronger changes at 5. Ramp and delay apply after each press.</p>')+'</div>';
const clickPane=document.createElement("div");clickPane.id="aim-click";clickPane.className="tiger-columns";clickPane.style.display="none";
clickPane.innerHTML='<div class="tiger-column">'+kushSection('Click Management',
 kushToggle('tiger.clickManagementEnabled','Enable click management')+
 '<p class="kush-hint">Triggers when the exact center of the overlay enters a matching detection. Hold mode releases when the center leaves or the detection is lost.</p>'+
 kushSelect('tiger.clickTarget','Detection target',[[0,'Head or body'],[1,'Body only'],[2,'Head only']])+
 kushToggle('tiger.clickCenterOnly','Center zone only')+
 kushSlider('tiger.clickCenterPercent','Center zone size',10,100,1,' %')+
 '<p class="kush-hint">At 50%, only the middle half of the box width and height can trigger a click.</p>'+
 kushSelect('tiger.clickButton','Output button',[[0,'Left mouse'],[1,'Right mouse'],[2,'Middle mouse'],[3,'Mouse 4'],[4,'Mouse 5']])+
 kushToggle('tiger.clickTapOnEntry','Single click on entry')+
 '<p class="kush-hint">For single-shot actions, sends one short click and frees the button for manual input while the reticle stays inside.</p>'+
 kushToggle('tiger.clickAimAssist','Use Aim Assist during automatic clicks')+
 '<p class="kush-hint">While the automatic button is held, uses your Aim Assist settings, including Sticky Aim if enabled.</p>'+
 kushSlider('tiger.clickDelayMs','Delay',0,5000,10,' ms')+
 kushSlider('tiger.clickDelayVariationMs','Random delay variation',0,1000,5,' ms')+
 '<p class="kush-hint">Variation adds or subtracts up to the selected time for each activation. A delay can never be below zero.</p>')+
 '<p id="click-status" class="kush-hint" role="status">Disabled</p></div>';
const aimSubmenu=document.createElement("nav");aimSubmenu.setAttribute("aria-label","Aim settings");aimSubmenu.style.cssText="display:flex;gap:12px;margin:0 0 20px;flex-wrap:wrap";
aimSubmenu.innerHTML='<button type="button" class="primary-button" data-aim-subtab="general" aria-pressed="true">Aim settings</button><button type="button" class="secondary-button" data-aim-subtab="humanization" aria-pressed="false">Humanization</button><button type="button" class="secondary-button" data-aim-subtab="recoil" aria-pressed="false">Recoil Dynamics</button><button type="button" class="secondary-button" data-aim-subtab="click" aria-pressed="false">Click Management</button>';
aimSubmenu.querySelectorAll('button').forEach(button=>button.onclick=()=>{const selected=button.dataset.aimSubtab;for(const [id,pane] of [['general',tigerColumns],['humanization',humanPane],['recoil',recoilPane],['click',clickPane]])pane.style.display=selected===id?'':'none';aimSubmenu.querySelectorAll('button').forEach(b=>{const active=b===button;b.setAttribute('aria-pressed',String(active));b.className=active?'primary-button':'secondary-button';});});
$("#tiger-controls").prepend(aimSubmenu);$("#tiger-controls").append(humanPane,recoilPane,clickPane);
// Controls with no engine implementation must not pretend to work.






function disclosure(togglePath, nodes, description=""){
 const input=$('[data-setting="'+togglePath+'"]');
 const controls=nodes.filter(Boolean);
 if(!input||!controls.length)return;
 const container=document.createElement("div");
 container.className="dependent";container.id=id(togglePath)+"-options";
 controls[0].before(container);container.append(...controls);
 input.setAttribute("aria-controls",container.id);
 if(description)input.closest(".switch").title=description;
 disclosures.push([input,container]);
}
const disclosures=[];
for(const card of $$(".card")){
 const input=card.querySelector(".card-heading .switch input");
 const body=card.querySelector(".card-content");
 if(input&&body){
  body.id=id(input.dataset.setting)+"-options";body.classList.add("dependent");
  input.setAttribute("aria-controls",body.id);disclosures.push([input,body]);
 }
}
function field(path){
 const input=$('[data-setting="'+path+'"]');
 return input?.closest(".kush-slider-block,.kush-toggle-row,.control-row")||input;
}
function sliderParts(path){
 const input=field(path);
 return input?.matches('input[type="range"]')?[input.previousElementSibling,input]:[input];
}
for(const [master,children] of [
 ["boxes.rainbow",["boxes.speed"]],["boxes.filled",["boxes.fillOpacity"]],
 ["heads.rainbow",["heads.speed"]],["heads.filled",["heads.fillOpacity"]],
 ["detection.tracking",["detection.predictionMs"]],
 ["tiger.secondaryFovEnabled",["tiger.secondaryFovRadius"]],
 ["tiger.strafeCompensation",["tiger.strafeIntensity","tiger.strafeInverted"]],
 ["tiger.innerBoxEnabled",["tiger.innerBoxWidthPct","tiger.innerBoxDebug"]],
 ["tiger.yOffsetPctEnabled",["tiger.yOffsetPct"]],
 ["tiger.targetHead",["tiger.headHeightPct"]],
]){
 const nodes=children.flatMap(sliderParts);
 if(master==="boxes.rainbow")nodes.unshift($(".rainbow-strip"));
 disclosure(master,nodes);
}
for(const section of $$("#aim-humanization .kush-card,#aim-recoil .kush-card,#aim-click .kush-card")){
 const master=section.querySelector(".kush-toggle-row");
 if(!master)continue;
 const heading=section.querySelector(".kush-card-header");
 const body=section.querySelector(".kush-card-body");
 const input=master.querySelector("input");
 const label=master.querySelector(".switch");
 const description=body.querySelector(".kush-hint");
 if(description){
  const title=heading.querySelector("h2");
  const content=document.createElement("div");
  title.before(content);content.append(title,description);
 }
 heading.append(label);master.remove();
 if(section.closest("#aim-recoil")){
  const panels=[body,section.closest("#aim-recoil").querySelectorAll(".kush-card-body")[1]];
  panels.forEach((panel,index)=>{panel.id="recoil-options-"+index;panel.classList.add("dependent");disclosures.push([input,panel]);});
  input.setAttribute("aria-controls",panels.map(panel=>panel.id).join(" "));
 }else{
  body.id=id(input.dataset.setting)+"-options";body.classList.add("dependent");
  input.setAttribute("aria-controls",body.id);disclosures.push([input,body]);
 }
}
function syncDisclosures(){
 for(const [input,body] of disclosures){
  const headSelection=input.dataset.setting==="tiger.targetHead"&&autoHeadClasses.includes(settings?.tiger.aimClassFilter);
  body.hidden=!get(settings,input.dataset.setting)&&!headSelection;
 }
}
const keybindCapture=NoLimitKeybinds.install({root:document,available:()=>connected,
 save:(path,value,append)=>{
  if(append){
   const keys=(get(settings,path)||'').split('|').filter(Boolean);
   if(keys.includes(value))return;
   if(keys.length===4){toast('Each binding supports up to four keys.',true);return;}
   value=[...keys,value].join('|');
  }
  const patch={};put(patch,path,value);queue(patch);renderControls();
 }});
let makcuState={connected:false,port:""},makcuTesting=false;
let catalogEntries=[],catalogTime=0,catalogError="",workshopKey="",makcuTime=0;
let settings=null,token="",connected=false,pending={},saving=false,savePromise=null,saveTimer=0,toastTimer=0,knownMonitors="",knownInstance="",latestTelemetry={},revision=0,appliedRevision=0;
const history=[];
function get(obj,path){return path.split(".").reduce((o,k)=>o?.[k],obj);}
function put(obj,path,value){const parts=path.split(".");let o=obj;for(const p of parts.slice(0,-1))o=o[p]??=( {} );o[parts.at(-1)]=value;}
function merge(target,patch){for(const [key,value] of Object.entries(patch)){if(value&&typeof value==="object"&&!Array.isArray(value))merge(target[key]??=( {} ),value);else target[key]=value;}return target;}
function toast(message,error=false){const el=$("#toast");el.textContent=message;el.classList.toggle("error",error);el.hidden=false;clearTimeout(toastTimer);toastTimer=setTimeout(()=>el.hidden=true,4200);}
let connectionInitialized=false;
function connection(ok){
 if(connectionInitialized&&connected===ok)return;
 connectionInitialized=true;
 workshopKey="";
 connected=ok;$("#connection").classList.toggle("online",ok);$("#connection").classList.toggle("offline",!ok);
 $("#connection span").textContent=ok?"Overlay connected":"Overlay disconnected";$("#side-dot").classList.toggle("online",ok);
 $("#side-connection").textContent=ok?"Engine online":"Engine offline";
 $$("[data-setting], [data-preset], [data-color], .keybind-capture, .keybind-add, .keybind-clear, .keybind-mouse-choice, #makcu-self-test, #makcu-refresh, #makcu-port, #apply-model, #apply-media, #screen-source, #reload, #quit, #model-file, #media-file, #balanced-defaults").forEach(el=>el.disabled=!ok||el.hasAttribute("data-unavailable")||(el.id==="makcu-self-test"&&makcuTesting));
 if(!ok){$$(".model-entry button").forEach(el=>el.disabled=true);keybindCapture.cancel();$("#save-status").textContent="Application offline";}
 updateLabels(); // Preserve setting-specific disabled states after each connection poll.
}
async function session(){const r=await fetch("/api/session",{cache:"no-store",signal:AbortSignal.timeout(10000)});if(!r.ok)throw Error("Local connection unavailable");token=(await r.json()).token;}
async function request(path,{method="GET",body,upload=false,retry=true}={}){
 if(method!=="GET"&&!token)await session();
 const headers=method==="GET"?{}:{"X-NoLimit-Token":token,...(!upload?{"Content-Type":"application/json"}:{})};
 const r=await fetch(path,{method,headers,body:body===undefined?undefined:upload?body:JSON.stringify(body),cache:"no-store",signal:AbortSignal.timeout(upload?120000:10000)});
 if(r.status===403&&method!=="GET"&&retry){await session();return request(path,{method,body,upload,retry:false});}
 let value={};try{value=await r.json();}catch{}
 if(!r.ok){
  const messages={400:"Check the values and try again.",403:"The local session expired. Try again.",404:"The requested item was not found.",413:"The file exceeds the upload limit.",503:"The engine or device is unavailable. Check System diagnostics."};
  throw Error(messages[r.status]||"Request failed (HTTP "+r.status+").");
 }
 return value;
}
function updateLabels(){
 if(!settings)return;
 syncDisclosures();
 $$("[data-color]").forEach(el=>el.setAttribute("aria-pressed",String(!settings.boxes.rainbow&&el.dataset.color.toLowerCase()===settings.boxes.color.toLowerCase())));
 $$("[data-hex]").forEach(el=>el.textContent=String(get(settings,el.dataset.hex)).toUpperCase());
 $$("[data-value]").forEach(el=>{let v=get(settings,el.dataset.value);el.textContent=el.hasAttribute("data-percent")?Math.round(v*100)+" %":Number(v).toLocaleString("en-US",{maximumFractionDigits:2})+(el.dataset.unit||"");});
 $$('input[type="range"][data-setting]').forEach(el=>{const v=Number(get(settings,el.dataset.setting));el.style.setProperty("--progress",((v-Number(el.min))/(Number(el.max)-Number(el.min))*100)+"%");});
 $('[data-setting="tiger.yOffsetPct"]').disabled=!connected||!settings.tiger.yOffsetPctEnabled;
 $('[data-setting="tiger.aimBoundary"]').disabled=!connected||settings.tiger.yOffsetPctEnabled;
 $('[data-setting="tiger.headHeightPct"]').disabled=!connected||!(settings.tiger.targetHead||autoHeadClasses.includes(settings.tiger.aimClassFilter));
 $('[data-setting="tiger.humanizationRampMs"]').disabled=!connected||!settings.tiger.humanizationEnabled;
 $('[data-setting="tiger.rampExponent"]').disabled=!connected||!settings.tiger.humanizationEnabled||!settings.tiger.humanizationRampMs;
 for(const [toggle,values] of [['bezierEnabled',['bezierCurvature','bezierDurationMs']],['tremorEnabled',['tremorAmplitudePx','tremorFrequencyHz']],['motionSmoothingEnabled',['motionSmoothingMs']],['transitionsEnabled',['transitionMs']]])for(const key of values)$('[data-setting="tiger.'+key+'"]').disabled=!connected||!settings.tiger[toggle];
 $('[data-setting="tiger.secondaryFovRadius"]').disabled=!connected||!settings.tiger.secondaryFovEnabled;
 for(const key of ['recoilVerticalSpeed','recoilLeftLimit','recoilRightLimit','recoilLateralHz','recoilSmoothingMs','recoilHumanization','recoilAccelerationMs','recoilDelayMs'])$('[data-setting="tiger.'+key+'"]').disabled=!connected||!settings.tiger.recoilEnabled;
 for(const key of ['clickTarget','clickButton','clickTapOnEntry','clickAimAssist','clickCenterOnly','clickDelayMs','clickDelayVariationMs'])$('[data-setting="tiger.'+key+'"]').disabled=!connected||!settings.tiger.clickManagementEnabled;
 $('[data-setting="tiger.clickCenterPercent"]').disabled=!connected||!settings.tiger.clickManagementEnabled||!settings.tiger.clickCenterOnly;
 for(const key of ['aimTolerance','aimToleranceHead','innerBoxEnabled','innerBoxWidthPct','innerBoxDebug'])$('[data-setting="tiger.'+key+'"]').disabled=!connected||settings.tiger.preciseLock;
 $("#style-caption").textContent=settings.boxes.style==="corners"?"Corner box":"Full rectangle";
 $("#style-width").textContent=settings.boxes.width+" px";
 $("#makcu-self-test").disabled=!connected||makcuTesting;
}
function renderControls(){
 if(!settings)return;
 $$("[data-setting]").forEach(el=>{const value=get(settings,el.dataset.setting);if(el.type==="checkbox")el.checked=!!value;else if(el.classList.contains("keybind-display"))el.value=NoLimitKeybinds.label(value);else if(document.activeElement!==el)el.value=value;});
 if(document.activeElement!==$("#model-path"))$("#model-path").value=settings.model.path;
 if(document.activeElement!==$("#media-path"))$("#media-path").value=settings.capture.path;
 updateLabels();preview(performance.now());syncPreviewAnimation();
}
function queue(patch){
 if(!connected||!settings)return;
 merge(settings,patch);merge(pending,patch);updateLabels();preview(performance.now());syncPreviewAnimation();
 $("#save-status").textContent="Applying…";if(!saveTimer)saveTimer=setTimeout(()=>{saveTimer=0;flush().catch(()=>{});},80);
}
async function flush(){
 if(savePromise)return savePromise;
 if(!Object.keys(pending).length)return;
 saving=true;
 savePromise=(async()=>{
  try{
   while(Object.keys(pending).length){const patch=pending;pending={};const result=await request("/api/settings",{method:"PATCH",body:patch});revision=Math.max(revision,result.revision);}
  }catch(e){pending={};renderedRevision=-1;toast(e.message,true);throw e;}
  finally{saving=false;savePromise=null;}
 })();
 try{return await savePromise;}catch(e){await poll();throw e;}
}
$$("[data-setting]").forEach(el=>el.addEventListener(el.tagName==="SELECT"?"change":"input",()=>{
 const value=el.type==="checkbox"?el.checked:el.type==="range"||el.hasAttribute("data-number")?Number(el.value):el.value;
 const patch={};put(patch,el.dataset.setting,value);queue(patch);
}));
$$("[data-color]").forEach(el=>el.addEventListener("click",()=>{
 queue({boxes:{color:el.dataset.color,rainbow:false}});renderControls();
}));
$$("[data-preset]").forEach(el=>el.addEventListener("click",()=>{
 const presets={
 clean:{boxes:{enabled:true,color:"#00ff00",opacity:1,width:1,style:"full",rainbow:false,filled:false},heads:{color:"#ff4d8c",rainbow:false}},
 neon:{boxes:{enabled:true,color:"#a78bfa",opacity:1,width:1.5,style:"corners",rainbow:false,filled:true,fillOpacity:.06},heads:{color:"#38bdf8",rainbow:false}},
 rainbow:{boxes:{enabled:true,opacity:1,width:1.5,style:"full",rainbow:true,speed:.15,filled:false},heads:{rainbow:false}}
 };queue(presets[el.dataset.preset]);renderControls();
}));
const pages={
 esp:["ESP","Overlay styling","Adjust detection boxes, field of view, and visual effects."],
 detection:["Detection","Detection settings","Choose a model and adjust filters."],
 workshop:["Model Workshop","Model Workshop","Select a model and verify the active session."],
 tiger:["Aim","Aim settings","Configure Aim and check its status."],
 system:["System","System diagnostics","Manage capture sources and inspect the native pipeline."]
};
$$("[data-tab]").forEach(el=>el.addEventListener("click",()=>{
 const name=el.dataset.tab;if(!pages[name])return;$$("[data-tab]").forEach(b=>b.classList.toggle("active",b===el));$$("[data-panel]").forEach(p=>p.hidden=p.dataset.panel!==name);
 window.scrollTo(0,0);$("#breadcrumb").textContent=pages[name][0];$("#page-title").textContent=pages[name][1];const dot=document.createElement("span");dot.textContent=".";$("#page-title").append(dot);$("#page-description").textContent=pages[name][2];
}));
$("#apply-model").addEventListener("click",()=>queue({model:{path:$("#model-path").value.trim()}}));
$("#apply-media").addEventListener("click",()=>{const path=$("#media-path").value.trim();if(!path)return toast("Choose a local file.",true);queue({capture:{mode:"file",path}});});
$("#screen-source").addEventListener("click",()=>queue({capture:{mode:"screen"}}));
$("#open-training-studio")?.addEventListener("click",async event=>{
 const button=event.currentTarget;button.disabled=true;
 try{await request("/api/studio/open",{method:"POST",body:{}});toast("Opening Training Studio…");}
 catch(e){toast(e.message,true);}
 finally{button.disabled=false;}
});
$("#reload").addEventListener("click",async()=>{try{await flush();await request("/api/action",{method:"POST",body:{action:"reload"}});toast("Reload requested.");}catch(e){toast(e.message,true);}});
$("#quit").addEventListener("click",async()=>{try{await request("/api/action",{method:"POST",body:{action:"quit"}});toast("Closing the overlay.");}catch(e){toast(e.message,true);}});
async function uploadFile(input,model){
 const file=input.files[0];if(!file)return;
 if(file.size>256*1024*1024){input.value="";return toast("The file exceeds 256 MB.",true);}
 toast(model?"Importing model…":"Importing media…");
 try{
  const extension="."+file.name.split(".").at(-1).toLowerCase();
  await request(model?"/api/model":"/api/media?extension="+encodeURIComponent(extension),{method:"POST",body:file,upload:true});
  toast("File imported. Loading into the engine…");await poll();
 }catch(e){toast(e.message,true);}finally{input.value="";}
}
$("#model-file").addEventListener("change",e=>uploadFile(e.target,true));
$("#media-file").addEventListener("change",e=>uploadFile(e.target,false));
function stat(selector,value){const node=$(selector);const next=String(value);if(node.textContent!==next)node.textContent=next;}
function catalogText(value){
 return String(value??"").replace(/Fourni par l[’']utilisateur/gi,"User supplied")
  .replace(/Import local/gi,"Local import").replace(/\bclasses?\b/gi,m=>m.endsWith("s")?"classes":"class")
  .replace(/entraine sur votre video/gi,"trained on your video");
}
function renderWorkshop(t){
 const labels={unloaded:"Unloaded",loading:"Loading…",loaded:"Loaded · awaiting first inference",active:"Active · inference confirmed",error:"Model load or execution error"};
 stat("#model-state",labels[t.modelState]||"—");stat("#active-model",(t.activeModel||"").split(/[\\/]/).at(-1)||"None");$("#active-model").title=t.activeModel||"";stat("#model-input",t.inputWidth?t.inputWidth+" × "+t.inputHeight:"—");
 stat("#effective-format",t.activeModel?({0:"YOLOv8 / YOLO11",1:"YOLOv5",2:"xyxy"}[t.effectiveFormat]||"—"):"—");stat("#model-classes",t.classCount||"—");
 stat("#model-hash",t.modelFingerprint?t.modelFingerprint.slice(0,16)+"…":"—");stat("#model-generation",t.modelGeneration||"—");
 stat("#model-error",t.modelError?(t.activeModel?"Selection failed. Previous session retained. ":"")+"Check the local engine log for details.":"");
 const key=JSON.stringify([catalogEntries,t.activeModel,t.modelState,settings?.model.path,connected]);if(key===workshopKey)return;workshopKey=key;
 const list=$("#model-list");list.replaceChildren();
 const matches=(a,b)=>{a=(a||"").replaceAll("\\","/");return a===b||a.endsWith("/"+b);};
 for(const entry of catalogEntries){
  const active=matches(t.activeModel,entry.path),selected=matches(settings?.model.path,entry.path),loading=selected&&t.modelState==="loading";
  const card=document.createElement("article");card.className="model-entry"+(active?" is-active":"");
  const top=document.createElement("div"),name=document.createElement("h3"),badge=document.createElement("span");top.className="model-title";name.textContent=entry.name;
  badge.className="model-badge";badge.textContent=loading?"LOADING":selected&&t.modelState==="error"?"ERROR":active?(t.modelState==="loaded"?"LOADED":"ACTIVE"):entry.available?"AVAILABLE":"MISSING";top.append(name,badge);
  const version=document.createElement("small");version.textContent=catalogText(entry.version)+(entry.experimental?" · Experimental":"");
  const description=document.createElement("p");description.textContent=catalogText(entry.description);
  const button=document.createElement("button");button.className=active?"secondary-button":"primary-button";button.textContent=active?"Reload model":"Use model";button.disabled=!connected||!entry.available||loading;
  button.onclick=async()=>{button.disabled=true;try{await flush();await request("/api/models/select",{method:"POST",body:{id:entry.id}});if(active)await request("/api/action",{method:"POST",body:{action:"reload"}});await poll();}catch(e){toast(e.message,true);}finally{workshopKey="";renderWorkshop(latestTelemetry);}};
  card.append(top,version,description,button);list.append(card);
 }
}

function metrics(t){
 latestTelemetry=t;renderWorkshop(t);
 const resource=(v,u)=>Number.isFinite(v)&&v>=0?v.toFixed(1)+u:"Unavailable";
 for(const [name,key] of [["preprocess-ms","preprocessMs"],["run-ms","runMs"],["postprocess-ms","postprocessMs"],["queue-ms","queueMs"],["latency-p50","latencyP50Ms"],["latency-p95","latencyP95Ms"]])stat("#"+name,resource(t[key]," ms"));
 stat("#preview-latency",resource(t.latencyP95Ms," ms"));
 stat("#preview-cpu",resource(t.cpuPercent,"%"));
 stat("#preview-memory",resource(t.ramMb," MB")+" / "+resource(t.vramMb," MB"));
 stat("#preview-gpu",resource(t.gpuPercent,"%"));
 stat("#cpu-percent",resource(t.cpuPercent," %"));stat("#ram-mb",resource(t.ramMb," MB"));stat("#vram-mb",resource(t.vramMb," MB"));
 const number=(v,d=1)=>Number.isFinite(v)?v.toFixed(d):"—";
 stat("#render-fps",number(t.renderFps));stat("#inference-fps",number(t.inferenceFps));stat("#inference-ms",number(t.inferenceMs)+" ms");
 stat("#resolution-active",`Active input ${t.inputWidth||"—"} × ${t.inputHeight||"—"} pixels`);stat("#preview-fps",number(t.renderFps));stat("#raw-count",t.detections??"—");stat("#shown-count",t.displayed??"—");
 stat("#best-score",number(t.bestScore,3));
 // Aim telemetry
 const phases=["—","Reaction","Flick","Correction","Tracking","Locked"];
 const dot=$("#tiger-status-dot");
 const clickMessages={idle:'Waiting for the overlay to be active',disabled:'Disabled','display-inactive':'Focus an app on the captured display','output-held':'Release the physical output button','device-disconnected':'Waiting for MAKCU','write-failed':'MAKCU write failed','release-pending':'Waiting to release the button','no-head-class':'The active model has no selected head class','waiting-detection':'Waiting for a fresh detection','outside-box':'Reticle outside the selected box',delay:'Waiting for the configured delay',pressed:'Button held','waiting-reentry':'Button available for manual clicks'};
 stat("#click-status",`${(t.clickStatus==='outside-center'?'Reticle outside the center zone':clickMessages[t.clickStatus])||'Waiting for engine'} · ${t.tigerShotsFired??0} presses sent`);
 if(makcuTesting||t.aimPaused){dot.className="status-indicator";$("#tiger-status-text").textContent="Paused · MAKCU test";}
 else if(!settings?.tiger.enabled){dot.className="status-indicator";$("#tiger-status-text").textContent="Disabled";}
 else if(settings.tiger.mouseMethod===1&&!makcuState.connected){dot.className="status-indicator";$("#tiger-status-text").textContent="Waiting for MAKCU connection";}
 else if(settings.tiger.detectionArea===3){dot.className="status-indicator";$("#tiger-status-text").textContent="Selection disabled";}
 else if(!settings.tiger.aimKeybind&&!settings.tiger.secondAimKeybind){dot.className="status-indicator";$("#tiger-status-text").textContent="Assign a keybind";}
 else if(t.tigerActive){dot.className="status-indicator active";$("#tiger-status-text").textContent="Active · tracking target";}
 else if(t.tigerTargetX>=0){dot.className="status-indicator tracking";$("#tiger-status-text").textContent="Target detected";}
 else if(t.aimStatus&&t.aimStatus!=="waiting-keybind"){
  dot.className="status-indicator";
  $("#tiger-status-text").textContent=({"device-disconnected":"Waiting for MAKCU connection","write-failed":"MAKCU write failed",
   "waiting-detection":"Keybind held · no detections","stale-detection":"Keybind held · detections too old",
   "waiting-target":"Keybind held · waiting for a confirmed target in the FOV"})[t.aimStatus]||"Waiting for target";
 }
 else{dot.className="status-indicator";$("#tiger-status-text").textContent="Waiting for keybind";}
 $("#tiger-phase").textContent=phases[t.tigerAimPhase]||phases[0];
 $("#tiger-shots").textContent="AimBuddy";
 $("#tiger-acc").textContent=makcuState.connected?"Connected":"Disconnected";stat("#capture-ms",number(t.captureMs,2)+" ms");stat("#frame-age",number(t.frameAgeMs,1)+" ms");
 stat("#engine-name",t.model?.startsWith("Chargement")?"Loading…":t.model||"Loading…");stat("#ort-version",t.ort||"—");stat("#source-name",(t.source||"—").replace(/^Écran /,"Display ").replace(/^Ecran /,"Display "));
 stat("#inferred-count",(t.inferred??0).toLocaleString("en-US"));stat("#dropped-count",(t.dropped??0).toLocaleString("en-US"));
 if(Number.isFinite(t.renderFps)){history.push(t.renderFps);if(history.length>40)history.shift();const max=Math.max(60,...history);$("#fps-line").setAttribute("points",history.map((v,i)=>(i/39*130).toFixed(1)+","+(28-v/max*24).toFixed(1)).join(" "));}
}
let polling=false, renderedRevision=-1, knownClasses="", autoHeadClasses=[];
function renderClassOptions(telemetry){
 const names=telemetry.classNames??[],count=telemetry.classCount||0;
 autoHeadClasses=telemetry.headClasses??[];
 const key=JSON.stringify([count,names,autoHeadClasses]);
 if(key===knownClasses)return false;
 knownClasses=key;
 const entries=Array.from({length:count||2},(_,i)=>[i,names[i]?`${i} · ${names[i]}`:`Class ${i}`]);
 const automatic=autoHeadClasses.length?`Auto (${autoHeadClasses.map(i=>names[i]||i).join(", ")})`:"Auto (model labels)";
 const aimOptions=[[-1,"All classes"]];
 if(names.some(name=>name.startsWith("ct_")))aimOptions.push([-2,"Counter-Terrorists"]);
 if(names.some(name=>name.startsWith("t_")))aimOptions.push([-3,"Terrorists"]);
 for(const [path,defaults] of [["heads.classId",[[-2,automatic],[-1,"Unassigned"]]],["boxes.classId",[[-1,"All non-head classes"]]],["detection.classFilter",[[-1,"All classes"]]],["tiger.aimClassFilter",aimOptions]]){
  const available=path==="tiger.aimClassFilter"?entries.filter(([i])=>names[i]?.toLowerCase()!=="none"):entries;
  $(`select[data-setting="${path}"]`).replaceChildren(...[...defaults,...available].map(([value,label])=>{
   const option=document.createElement("option");option.value=value;option.textContent=label;return option;
  }));
 }
 return true;
}
async function poll(){
 if(polling)return;polling=true;
 let stateReached=false;
 try{
  const data=await request("/api/state");stateReached=true;
  if(data.instanceId&&knownInstance!==data.instanceId){knownInstance=data.instanceId;revision=0;renderedRevision=-1;token="";catalogTime=0;workshopKey="";}
  if(!token)await session();connection(true);
  const key=JSON.stringify(data.monitors);
  if(key!==knownMonitors){knownMonitors=key;$("#monitor").replaceChildren(...data.monitors.map((name,index)=>{const option=document.createElement("option");option.value=index;option.textContent=name.replace(/^Écran /,"Display ").replace(/^Ecran /,"Display ");return option;}));}
  const fresh=data.revision>=revision;revision=Math.max(revision,data.revision);appliedRevision=data.appliedRevision;
  const classesChanged=renderClassOptions(data.telemetry);
  if(fresh&&!saving&&!Object.keys(pending).length&&(renderedRevision!==data.revision||classesChanged)){settings=data.settings;renderedRevision=data.revision;renderControls();}
  if(Date.now()-catalogTime>2000){catalogTime=Date.now();try{const c=await request("/api/models");catalogEntries=c.models;catalogError="";}catch(e){catalogError="Model catalog error. "+e.message;}}
  if(Date.now()-makcuTime>2000&&!makcuTesting){makcuTime=Date.now();await refreshMakcuUI();}
  metrics(data.telemetry);
  const visibility=$("#stream-visibility-status");
  const visibilityMessage={
   private:"Private mode active in Windows.",
   shared:"Sharing enabled. Display capture can include the overlay and its graphics.",
   hidden:"Windows could not enable private mode. The overlay is hidden from the display.",
   share_error:"Windows could not enable sharing. Check your capture preview.",
   pending:"Waiting for Windows…"
  }[data.telemetry.streamVisibility]||"Waiting for Windows…";
  if(visibility&&visibility.textContent!==visibilityMessage)visibility.textContent=visibilityMessage;
  const error=data.telemetry.captureWarning||(data.telemetry.error?"The engine reported an error. Check the local log for details.":data.warning?"Some saved settings could not be loaded. Check the local log.":catalogError);
  $("#error-banner").hidden=!error;$("#error-banner").textContent=error;
  $("#save-status").textContent=error?"Check engine":saving||Object.keys(pending).length||revision!==appliedRevision?"Applying…":"Settings saved";
 }catch(e){if(!stateReached){connection(false);token="";$("#save-status").textContent="Start NoLimit.exe to reconnect";}else console.error("poll: local render error",e);}
 finally{polling=false;}
}
function hueColor(style,ms){return style.rainbow?"hsl("+((ms/1000*style.speed*360)%360)+" 100% 50%)":style.color;}
function preview(ms){
 if(!settings)return;
 const f=settings.fov,fc=$("#preview-fov");
 const allowAds=settings.tiger.secondaryFovEnabled&&previewLayer!=="boxes";
 adsButton.hidden=!allowAds;
 const compare=allowAds&&adsButton.getAttribute("aria-pressed")==="true";
 fc.style.display=previewLayer!=="boxes"&&(f.enabled||compare||previewLayer==="fov")?"":"none";
 const reference=$("#preview-fov-reference");
 reference.style.display=compare?"inline":"none";
 reference.setAttribute("r",Math.min(f.radius,2000)/2000*150);
 $("#preview-context").textContent=compare?"Default "+f.radius+" px / ADS "+settings.tiger.secondaryFovRadius+" px":
  previewLayer==="fov"?"Default FOV · "+f.radius+" px":previewLayer==="boxes"?"Box styling":"Standalone simulation";
 const radius=compare?settings.tiger.secondaryFovRadius:f.radius;
 fc.setAttribute("r",Math.min(radius,2000)/2000*150);
 adsButton.textContent=compare?"ADS · "+radius+" px":"Compare ADS";fc.setAttribute("stroke",f.color);fc.setAttribute("stroke-width",f.width);fc.style.opacity=f.opacity;
 const b=settings.boxes,h=settings.heads;
 const bc=hueColor(b,ms),hc=hueColor(h,ms);
 $("#preview-body").style.display=b.enabled&&previewLayer!=="fov"?"":"none";
 $("#preview-body").style.opacity=b.opacity;
 $("#preview-full").style.display=b.style==="full"?"":"none";$("#preview-corners").style.display=b.style==="corners"?"":"none";
 for(const el of [$("#preview-full"),$("#preview-corners")]){el.setAttribute("stroke",bc);el.setAttribute("stroke-width",b.width);}
 $("#preview-fill").setAttribute("fill",bc);$("#preview-fill").style.opacity=b.filled?b.fillOpacity:0;
 $("#preview-head").style.display=h.enabled&&(h.classId>=0||(h.classId===-2&&autoHeadClasses.length))&&previewLayer!=="fov"?"":"none";$("#preview-head").setAttribute("stroke",hc);$("#preview-head").setAttribute("stroke-width",h.width);$("#preview-head").style.opacity=h.opacity;$("#preview-head").setAttribute("stroke-dasharray",h.style==="corners"?"13 28 26 29 26 28 26 29 13":"");$("#preview-head").setAttribute("fill",h.filled?hc:"none");$("#preview-head").setAttribute("fill-opacity",h.fillOpacity);
 $("#preview-fps").style.color=settings.hud.color;$("#preview-fps").style.display=settings.hud.fps?"":"none";
}
const previewScene=$(".preview-scene"), adsButton=$("#preview-ads");
let previewLayer="all";
function selectPreview(layer){
 previewLayer=layer;
 previewScene.dataset.layer=layer;
 $$("[data-preview-layer]").forEach(button=>button.setAttribute("aria-pressed",String(button.dataset.previewLayer===layer)));
 if(layer==="boxes")adsButton.setAttribute("aria-pressed","false");
 preview(performance.now());
 syncPreviewAnimation();
}
$$("[data-preview-layer]").forEach(button=>button.addEventListener("click",()=>selectPreview(button.dataset.previewLayer)));
let previewVisible=true, previewFrame=0, lastPreviewFrame=0;
function syncPreviewAnimation(){
 const b=settings?.boxes,h=settings?.heads;
 const animated=(b?.enabled&&b.rainbow)||(h?.enabled&&(h.classId>=0||(h.classId===-2&&autoHeadClasses.length))&&h.rainbow);
 const run=previewVisible&&!document.hidden&&document.documentElement.dataset.effects!=="off"&&previewLayer!=="fov"&&animated;
 if(run&&!previewFrame)previewFrame=requestAnimationFrame(animate);
 if(!run&&previewFrame){cancelAnimationFrame(previewFrame);previewFrame=0;}
}
function animate(ms){
 previewFrame=0;
 if(ms-lastPreviewFrame>=1000/30){preview(ms);lastPreviewFrame=ms;}
 syncPreviewAnimation();
}
new IntersectionObserver(([entry])=>{previewVisible=entry.isIntersecting;syncPreviewAnimation();}).observe(previewScene);
document.addEventListener("visibilitychange",syncPreviewAnimation);
$("#effects-mode").addEventListener("change",syncPreviewAnimation);
new MutationObserver(syncPreviewAnimation).observe(document.documentElement,{attributes:true,attributeFilter:["data-effects"]});
adsButton.onclick=()=>{adsButton.setAttribute("aria-pressed",String(adsButton.getAttribute("aria-pressed")!=="true"));preview(performance.now());};
const navCollapse=$("#nav-collapse");
navCollapse.onclick=()=>{
 const compact=$(".shell").classList.toggle("nav-compact");
 navCollapse.setAttribute("aria-expanded",String(!compact));
 navCollapse.setAttribute("aria-label",compact?"Expand navigation":"Collapse navigation");
};
$$("[data-tab]").forEach(button=>{
 button.setAttribute("aria-label",pages[button.dataset.tab][0]);
 button.addEventListener("click",()=>{
  $$("[data-tab]").forEach(item=>item.removeAttribute("aria-current"));
  button.setAttribute("aria-current","page");
  previewScene.dataset.focus=button.dataset.tab==="tiger"?"fov":"";
  adsButton.setAttribute("aria-pressed","false");
  selectPreview("all");
 });
});
$('[data-tab="esp"]').setAttribute("aria-current","page");
document.addEventListener("focusin",event=>{
 const area=event.target.dataset.setting?.split(".")[0];
 if(["boxes","heads","fov","hud"].includes(area))previewScene.dataset.focus=area;
});
const visualSections=["boxes","heads","fov"].map(name=>$("#"+name+"-enabled-options").closest(".card"));
$$("[data-visual-section]").forEach((button,index)=>button.addEventListener("click",()=>{
 const heading=visualSections[index].querySelector(".card-heading");
 const reduced=matchMedia("(prefers-reduced-motion: reduce)").matches||document.documentElement.dataset.effects==="off";
 heading.scrollIntoView({behavior:reduced?"instant":"smooth",block:"start"});
 heading.tabIndex=-1;heading.focus({preventScroll:true});
 selectPreview(index===2?"fov":"boxes");
}));
connection(false);
window.startNoLimitPanel(()=>{
 const refresh=()=>{if(!document.hidden)poll();};
 poll();
 const timer=setInterval(refresh,400);
 document.addEventListener("visibilitychange",refresh);
 return ()=>{clearInterval(timer);document.removeEventListener("visibilitychange",refresh);};
});

async function refreshMakcuUI(){
 try{
  const data=await request("/api/makcu");makcuState=data;
  const selected=settings?.tiger.makcuPort||$("#makcu-port").value;
  const options=[new Option("Auto · Toolkit virtual port","Auto")];
  for(const port of data.ports)options.push(new Option(port.port+" · "+(port.toolkitForwarding?"Toolkit virtual port":port.label||"Serial port"),port.port));
  if(!options.some(o=>o.value===selected))options.push(new Option(selected+" · saved",selected));
  if(document.activeElement!==$("#makcu-port")){
   $("#makcu-port").replaceChildren(...options);
   $("#makcu-port").value=options.some(o=>o.value===selected)?selected:"Auto";
  }
  $("#makcu-status").textContent=data.connected?"MAKCU connected on "+data.port+" · "+data.baud.toLocaleString("en-US")+" baud":selected==="Auto"?"Waiting for a single Toolkit virtual port. For direct USB, select the port manually.":"Waiting for the selected serial port.";
 }catch(e){$("#makcu-status").textContent=e.message;}
}
$("#makcu-port").addEventListener("change",()=>queue({tiger:{makcuPort:$("#makcu-port").value}}));
$("#makcu-refresh").addEventListener("click",refreshMakcuUI);
$("#makcu-self-test").addEventListener("click",async()=>{
 if(makcuTesting||!connected)return;
 makcuTesting=true;$("#makcu-self-test").disabled=true;
 $("#makcu-status").textContent="Pausing Aim and checking MAKCU before three test movements…";
 try{
  const result=await request("/api/makcu/test",{method:"POST",body:{port:$("#makcu-port").value}});
  makcuState=result;$("#makcu-status").textContent="Test sent. "+result.movements+" movements on "+result.port+". No clicks sent.";
  toast("Three MAKCU movement commands sent.");
 }catch(e){$("#makcu-status").textContent=e.message;toast(e.message,true);}
 finally{makcuTesting=false;$("#makcu-self-test").disabled=!connected;}
});
