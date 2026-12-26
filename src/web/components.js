"use strict";

const NoLimitComponents = (() => {
 const id=p=>p.replaceAll(".","-");
 const icon=n=>'<svg aria-hidden="true"><use href="#'+n+'"/></svg>';
 const toggle=(p,label)=>'<label class="switch"><input type="checkbox" role="switch" data-setting="'+p+'" aria-label="'+label+'"><span></span></label>';
 const row=(label,content,note="")=>'<div class="control-row"><div><label>'+label+'</label>'+(note?'<p>'+note+'</p>':"")+'</div>'+content+'</div>';
 const range=(p,label,min,max,step,unit="",percent=false)=>'<div class="control-label"><label for="'+id(p)+'">'+label+'</label><output data-value="'+p+'" data-unit="'+unit+'" '+(percent?"data-percent":"")+'></output></div><input id="'+id(p)+'" type="range" min="'+min+'" max="'+max+'" step="'+step+'" data-setting="'+p+'">';
 const color=(p,label)=>row(label,'<div class="color-field"><input id="'+id(p)+'" aria-label="'+label+'" type="color" data-setting="'+p+'"><span data-hex="'+p+'"></span></div>');
 const select=(p,label,items,number=false)=>row(label,'<select aria-label="'+label+'" data-setting="'+p+'" '+(number?"data-number":"")+'>'+items.map(([v,t])=>'<option value="'+v+'">'+t+'</option>').join("")+'</select>');
 const card=(title,subtitle,content,symbol="box",switchPath="")=>'<section class="card"><div class="card-heading"><span class="card-icon '+(title==="Head boxes"?"rose-icon":"violet-icon")+'">'+icon(symbol)+'</span><div><h2>'+title+'</h2><p>'+subtitle+'</p></div>'+(switchPath?toggle(switchPath,title):"")+'</div><div class="card-content">'+content+'</div></section>';
 const tile=(parts,wide=false)=>'<div class="setting-tile'+(wide?' setting-tile-wide':'')+'">'+parts+'</div>';
 const tiles=(...items)=>'<div class="setting-grid">'+items.join("")+'</div>';
 const keybindField = (setting, label) => '<div class="kush-keybind"><input type="text" class="keybind-display" aria-label="'+label+'" data-setting="'+setting+'" readonly placeholder="Unassigned"><button type="button" class="keybind-capture" data-target="'+setting+'">Set</button><button type="button" class="keybind-add" data-target="'+setting+'" aria-label="Add key to '+label+'">Add</button><button type="button" class="keybind-clear" data-target="'+setting+'" aria-label="Clear '+label+'">Clear</button><select class="keybind-mouse-choice" data-target="'+setting+'" aria-label="Mouse button for '+label+'"><option value="">Mouse button…</option><option value="MouseLeft">Left click</option><option value="MouseRight">Right click</option><option value="MouseMiddle">Middle click</option><option value="MouseBack">Mouse button 4</option><option value="MouseForward">Mouse button 5</option></select></div>';
 const kushToggle = (setting, label) => '<div class="kush-toggle-row"><label>'+label+'</label>'+toggle(setting, label)+'</div>';
 const kushSlider = (setting, label, min, max, step, unit) => '<div class="kush-slider-block setting-tile">'+range(setting, label, min, max, step, unit)+'</div>';
 const kushSelect = (setting, label, items) => '<div class="kush-select-row"><label>'+label+'</label><select aria-label="'+label+'" data-setting="'+setting+'" data-number>'+
     items.map(([v,t]) => '<option value="'+v+'">'+t+'</option>').join('')+'</select></div>';
 const kushSection = (title, content) => '<section class="kush-card"><div class="kush-card-header"><span class="tiger-section-icon">'+icon("tune")+'</span><h2>'+title+'</h2></div><div class="kush-card-body">'+content+'</div></section>';

 return Object.freeze({id, icon, toggle, row, range, color, select, card, tile, tiles, keybindField, kushToggle, kushSlider, kushSelect, kushSection});
})();
