// The launcher opens one fresh panel. Other NoLimit panels on this origin
// release their polling and close when Chrome allows it.
window.startNoLimitPanel = function (activate) {
 const url = new URL(location.href);
 const replace = url.searchParams.get("panel") === "replace";
 if(replace) {
  url.searchParams.delete("panel");
  window.history.replaceState(window.history.state,"",url);
 }
 if(!navigator.locks || window.top!==window) {
  activate();
  return;
 }
 let retired=false;
 function retire() {
  if(retired)return;
  retired=true;
  document.querySelector(".shell").hidden=true;
  document.querySelector("#matrix").hidden=true;
  document.querySelector(".skip").hidden=true;
  document.querySelector("#panel-closed").hidden=false;
  window.close();
 }
 function acquire(replaceExisting) {
  let deactivate=()=>{};
  let release;
  const end=()=>{deactivate();release?.();};
  navigator.locks.request("nolimit-control-panel",replaceExisting?{steal:true}:{ifAvailable:true},lock=>{
   if(!lock){retire();return;}
   deactivate=activate();
   return new Promise(resolve=>{
    release=resolve;
    window.addEventListener("pagehide",end,{once:true});
   });
  }).catch(error=>{
   end();
   if(error.name==="AbortError")retire();
   else activate();
  }).finally(()=>window.removeEventListener("pagehide",end));
 }
 window.addEventListener("pageshow",event=>{
  if(event.persisted && !retired)acquire(false);
 });
 acquire(replace);
};
