"use strict";
// A single capture can be active. Values use names understood by the native
// input mapper; labels are presentation only.
window.NoLimitKeybinds={
 label(value){
  const names={MouseLeft:"Souris gauche",MouseRight:"Souris droite",MouseMiddle:"Molette",MouseBack:"Souris 4",MouseForward:"Souris 5",Right:"Souris droite",Left:"Souris gauche",LMenu:"Alt gauche",RMenu:"Alt droite",ControlLeft:"Ctrl gauche",ControlRight:"Ctrl droite",ShiftLeft:"Maj gauche",ShiftRight:"Maj droite",AltLeft:"Alt gauche",AltRight:"Alt droite",Space:"Espace",ArrowLeft:"Flèche gauche",ArrowRight:"Flèche droite",ArrowUp:"Flèche haut",ArrowDown:"Flèche bas"};
  if(!value)return "";
  return names[value]||value.replace(/^Key|^Digit/,"").replace(/^Numpad/,"Pavé num. ");
 },
 install({root,save,available}){
  let current=null,timer=0,capturedClickTarget=null;
  const finish=value=>{
   if(!current)return;
   const button=current;current=null;clearTimeout(timer);
   button.textContent="Définir";button.removeAttribute("aria-pressed");
   root.removeEventListener("keydown",keyboard,true);
   root.removeEventListener("pointerdown",pointer,true);
   window.removeEventListener("blur",cancel);
   if(value!==undefined)save(button.dataset.target,value);
  };
  const cancel=()=>finish();
  const keyboard=event=>{
   event.preventDefault();event.stopImmediatePropagation();
   if(event.repeat)return;
   if(event.key==="Escape"){cancel();return;}
   let key=/^[a-z]$/i.test(event.key)?"Key"+event.key.toUpperCase():event.code;
   if(key==="NumpadEnter")key="Enter";
   const supported=/^(Key[A-Z]|Digit[0-9]|F([1-9]|1[0-9]|2[0-4])|Numpad([0-9]|Add|Subtract|Multiply|Divide|Decimal)|Shift(Left|Right)|Control(Left|Right)|Alt(Left|Right)|Meta(Left|Right)|Space|Enter|Tab|Backspace|Delete|Insert|Home|End|PageUp|PageDown|Arrow(Left|Right|Up|Down)|CapsLock|NumLock|ScrollLock|Pause|PrintScreen|ContextMenu|Semicolon|Equal|Comma|Minus|Period|Slash|Backquote|BracketLeft|Backslash|BracketRight|Quote|IntlBackslash)$/;
   if(supported.test(key))finish(key);
  };
  const pointer=event=>{
   if(event.target.closest(".keybind-mouse-choice")){cancel();return;}
   if(event.target.closest(".keybind-capture,.keybind-clear,.keybind-display"))return;
   if(event.target.closest("[data-tab]")){cancel();return;}
   event.preventDefault();event.stopImmediatePropagation();
   const key=["MouseLeft","MouseMiddle","MouseRight","MouseBack","MouseForward"][event.button];
   if(key){capturedClickTarget=event.target;finish(key);}
  };
  // Block the browser context/back/forward actions for the mouse release
  // following a capture, without consuming unrelated later input.
  let suppressMouseUntil=0;
  const suppress=event=>{if(performance.now()<suppressMouseUntil){event.preventDefault();event.stopImmediatePropagation();}};
  root.addEventListener("contextmenu",suppress,true);root.addEventListener("auxclick",suppress,true);
  root.addEventListener("click",event=>{
   if(capturedClickTarget && performance.now()<suppressMouseUntil &&
      (capturedClickTarget===event.target || capturedClickTarget.contains(event.target))) {
    event.preventDefault();event.stopImmediatePropagation();capturedClickTarget=null;
   }
  },true);
  root.addEventListener("pointerdown",()=>{if(current)suppressMouseUntil=performance.now()+1000;},true);
  root.addEventListener("change",event=>{
   if(!event.target.matches(".keybind-mouse-choice") || !available() || !event.target.value)return;
   cancel();save(event.target.dataset.target,event.target.value);event.target.value="";
  });
  root.addEventListener("click",event=>{
   const clear=event.target.closest(".keybind-clear");
   if(clear && available()){cancel();save(clear.dataset.target,"");return;}
   const field=event.target.closest(".keybind-display");
   const button=event.target.closest(".keybind-capture")||
    (field && root.querySelector('.keybind-capture[data-target="'+field.dataset.setting+'"]'));
   if(!button || !available())return;
   if(current===button){cancel();return;}
   cancel();current=button;button.textContent="Appuyez… (Échap : annuler)";button.setAttribute("aria-pressed","true");
   root.addEventListener("keydown",keyboard,true);root.addEventListener("pointerdown",pointer,true);
   window.addEventListener("blur",cancel);timer=setTimeout(cancel,15000);
  });
  return {cancel};
 }
};
