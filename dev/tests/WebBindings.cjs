const assert=require('node:assert/strict');
const fs=require('node:fs/promises');
const path=require('node:path');
const {spawn}=require('node:child_process');
const {chromium}=require('../../out/browser-check/node_modules/playwright-core');
const root=path.resolve(__dirname,'../..');
const folder=path.join(root,'out/qa-bindings');
const base='http://127.0.0.1:9885';
let processHandle,browser;
async function state(){return(await fetch(base+'/api/state')).json();}
async function wait(predicate){
 const end=Date.now()+10000;
 while(Date.now()<end){try{const s=await state();if(predicate(s))return s;}catch{}await new Promise(r=>setTimeout(r,50));}
 throw Error('Native settings deadline exceeded');
}
async function start(first){
 processHandle=spawn(path.join(folder,'NoLimit.exe'),[...(first?['--demo','--windowed']:[]),'--no-browser','--web-port','9885'],{cwd:folder,windowsHide:true});
 await wait(()=>true);
}
async function stop(){
 if(!processHandle)return;
 const exited=new Promise(resolve=>processHandle.once('exit',resolve));
 const {token}=await(await fetch(base+'/api/session')).json();
 await fetch(base+'/api/action',{method:'POST',headers:{'Content-Type':'application/json','X-NoLimit-Token':token},body:'{"action":"quit"}'});
 let timer;
 try{await Promise.race([exited,new Promise((_,reject)=>{timer=setTimeout(()=>reject(Error('Shutdown timeout')),10000);})]);}
 finally{clearTimeout(timer);}
 processHandle=null;
}
(async()=>{
 await fs.mkdir(folder,{recursive:true});
 await fs.copyFile(path.join(root,'NoLimit.exe'),path.join(folder,'NoLimit.exe'));
 await fs.cp(path.join(root,'runtime'),path.join(folder,'runtime'),{recursive:true,force:true});
 // Only this isolated test folder's previous preferences are removed.
 await fs.rm(path.join(folder,'data/nolimit.settings.json'),{force:true});
 try {
  await start(true);
  browser=await chromium.launch({executablePath:process.env.NOLIMIT_CHROME||'C:/Program Files/Google/Chrome/Application/chrome.exe',headless:true});
  const page=await browser.newPage({viewport:{width:1440,height:1200}});page.setDefaultTimeout(10000);
  const errors=[];page.on('pageerror',e=>errors.push(e.message));
  await page.route('**/api/state',async route=>{const response=await route.fetch();const body=await response.json();body.settings.tiger.enabled=true;await route.fulfill({json:body});});
  await page.goto(base);await page.locator('#connection.online').waitFor();
  await page.locator('[data-tab="tiger"]').click();
  assert.equal((await page.locator('[data-tab="tiger"] span').textContent()).startsWith('Aim'),true);
  assert.equal((await page.locator('#page-title').textContent()).includes('Aim'),true);
  assert.equal(await page.locator('#tiger-controls').getByText('Indisponibles',{exact:true}).count(),0);
  assert.equal(await page.locator('[data-setting="tiger.stickyAim"]').isEnabled(),true);
  assert.equal(await page.locator('[data-setting="tiger.movementPath"]').count(),0,'Unused trajectory selector must not advertise a false choice');
  const initial=(await state()).settings.tiger;
  for(const key of ['enabled','autoFire','targetHead','trackTarget','stickyAim','predictionEnabled','adsMode','xOffsetPctEnabled','yOffsetPctEnabled'])assert.equal(initial[key],false,key);
  assert.equal(initial.detectionArea,1);assert.equal(initial.aimKeybind,'');assert.equal(initial.secondAimKeybind,'MouseRight');
  // Advertise enabled Aim only to the browser; the isolated native engine
  // remains disabled and the hardware endpoint is mocked (no mouse movement).
  await page.route('**/api/makcu/test',route=>route.fulfill({json:{connected:true,port:'COM8',baud:4000000,movements:3}}));
  await page.waitForFunction(()=>document.querySelector('[data-setting="tiger.enabled"]').checked);
  assert.equal(await page.locator('#makcu-self-test').isEnabled(),true);
  await page.locator('#makcu-self-test').click();
  await page.locator('#makcu-status').filter({hasText:'3 movements'}).waitFor();
  assert.equal((await state()).settings.tiger.enabled,false,'The test must not rewrite the activation setting');
  await page.unroute('**/api/state');await page.unroute('**/api/makcu/test');
  await page.reload();await page.locator('#connection.online').waitFor();
  await page.locator('[data-tab="tiger"]').click();
  await page.waitForFunction(()=>!document.querySelector('[data-setting="tiger.enabled"]').checked);
  const capture=key=>page.locator(`.keybind-capture[data-target="tiger.${key}"]`);
  await page.locator('.keybind-display[data-setting="tiger.aimKeybind"]').click();await page.keyboard.press('ControlRight');
  await wait(s=>s.settings.tiger.aimKeybind==='ControlRight');
  await capture('secondAimKeybind').click();
  await page.locator('.page-heading').click({button:'right'});
  await wait(s=>s.settings.tiger.secondAimKeybind==='MouseRight');
  assert.equal((await state()).settings.tiger.aimKeybind,'ControlRight');
  // Side buttons follow the same PointerEvent path as a physical mouse.
  await capture('secondAimKeybind').click();
  await page.dispatchEvent('body','pointerdown',{button:3,bubbles:true});
  await wait(s=>s.settings.tiger.secondAimKeybind==='MouseBack');
  await capture('aimKeybind').click();await page.keyboard.press('Escape');
  assert.equal((await state()).settings.tiger.aimKeybind,'ControlRight');
  await page.locator('.keybind-mouse-choice[data-target="tiger.aimKeybind"]').selectOption('MouseForward');
  await wait(s=>s.settings.tiger.aimKeybind==='MouseForward');
  assert.equal((await state()).settings.tiger.secondAimKeybind,'MouseBack');
  await capture('aimKeybind').click();
  await page.locator('label.switch').filter({has:page.locator('[data-setting="tiger.enabled"]')}).click();
  await wait(s=>s.settings.tiger.aimKeybind==='MouseLeft');
  assert.equal((await state()).settings.tiger.enabled,false,'Capturing a mouse click must not toggle the underlying control');
  await page.locator('.keybind-clear[data-target="tiger.aimKeybind"]').click();
  await wait(s=>s.settings.tiger.aimKeybind==='');
  // Switching the active capture must not assign one key to both fields.
  await capture('aimKeybind').click();await capture('secondAimKeybind').click();await page.keyboard.press('k');
  await wait(s=>s.settings.tiger.secondAimKeybind==='KeyK');
  assert.equal((await state()).settings.tiger.aimKeybind,'');
  await page.locator('.keybind-add[data-target="tiger.secondAimKeybind"]').click();
  await page.keyboard.press('p');
  await wait(s=>s.settings.tiger.secondAimKeybind==='KeyK|KeyP');
  assert.equal(await page.locator('.keybind-display[data-setting="tiger.secondAimKeybind"]').inputValue(),'K / P');
  await capture('secondAimKeybind').click();await page.keyboard.press('k');
  await wait(s=>s.settings.tiger.secondAimKeybind==='KeyK');
  await page.locator('[data-aim-subtab="click"]').click();
  assert.equal(await page.locator('#aim-click').isVisible(),true);
  assert.equal(await page.locator('[data-setting="tiger.clickManagementEnabled"]').isChecked(),false);
  assert.equal(await page.locator('[data-setting="tiger.clickTapOnEntry"]').isChecked(),false);
  assert.equal(await page.locator('[data-setting="tiger.clickAimAssist"]').isChecked(),false);
  assert.equal(await page.locator('[data-setting="tiger.clickActivation"],[data-setting="tiger.clickHoldMs"]').count(),0);
  assert.deepEqual(await page.locator('[data-setting="tiger.clickTarget"] option').allTextContents(),['Head or body','Body only','Head only']);
  await page.locator('[data-aim-subtab="general"]').click();
  await page.route('**/api/state',async route=>{
   const response=await route.fetch();
   const body=await response.json();
   Object.assign(body.telemetry,{classCount:5,classNames:['none','ct_body','ct_head','t_body','t_head'],headClasses:[2,4]});
   await route.fulfill({json:body});
  });
  const aimClass=page.locator('[data-setting="tiger.aimClassFilter"]');
  await aimClass.locator('option[value="-2"]').waitFor({state:'attached'});
  assert.deepEqual(await aimClass.locator('option').allTextContents(),[
   'All classes','Counter-Terrorists','Terrorists','1 · ct_body','2 · ct_head','3 · t_body','4 · t_head'
  ]);
  await aimClass.selectOption('4');
  await wait(s=>s.settings.tiger.aimClassFilter===4);
  await page.unroute('**/api/state');
  for(const value of ['0','1','2','3']){
   await page.locator('[data-setting="tiger.detectionArea"]').selectOption(value);
   await wait(s=>s.settings.tiger.detectionArea===Number(value));
  }
  await page.locator('[data-setting="tiger.aimBoundary"]').selectOption('0');
  await wait(s=>s.settings.tiger.aimBoundary===0);
  await page.locator('label.switch').filter({has:page.locator('[data-setting="tiger.stickyAim"]')}).click();
  await wait(s=>s.settings.tiger.stickyAim===true);
  await page.locator('[data-setting="tiger.stickyGrace"]').evaluate(e=>{e.value='200';e.dispatchEvent(new Event('input',{bubbles:true}));});
  await wait(s=>s.settings.tiger.stickyGrace===200);
  await page.locator('label.switch').filter({has:page.locator('[data-setting="tiger.yOffsetPctEnabled"]')}).click();
  await wait(s=>s.settings.tiger.yOffsetPctEnabled);
  await page.locator('[data-setting="tiger.yOffsetPct"]').evaluate(e=>{e.value='18';e.dispatchEvent(new Event('input',{bubbles:true}));});
  await wait(s=>s.settings.tiger.yOffsetPct===18);
  assert.equal(await page.locator('[data-setting="tiger.aimBoundary"]').isDisabled(),true);
  await page.locator('label.switch').filter({has:page.locator('[data-setting="tiger.targetHead"]')}).click();
  await wait(s=>s.settings.tiger.targetHead);
  await page.locator('[data-setting="tiger.headHeightPct"]').evaluate(e=>{e.value='40';e.dispatchEvent(new Event('input',{bubbles:true}));});
  await wait(s=>s.settings.tiger.headHeightPct===40);
  const duplicates=await page.locator('[id]').evaluateAll(nodes=>{const ids=nodes.map(n=>n.id);return ids.filter((id,i)=>ids.indexOf(id)!==i);});
  assert.deepEqual(duplicates,[],'Each control must have a unique ID');
  await page.screenshot({path:path.join(root,'out/benchmarks/aim-desktop.png'),fullPage:true});
  await page.setViewportSize({width:390,height:844});
  assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true,'Aim must fit a narrow viewport');
  await page.screenshot({path:path.join(root,'out/benchmarks/aim-mobile.png'),fullPage:true});
  await page.locator('[data-aim-subtab="humanization"]').click();
  for(const key of ['humanizationEnabled','bezierEnabled','motionSmoothingEnabled','transitionsEnabled'])assert.equal((await state()).settings.tiger[key],true,key);
  assert.equal((await state()).settings.tiger.tremorEnabled,false);
  await page.locator('label.switch').filter({has:page.locator('[data-setting="tiger.humanizationEnabled"]')}).click();
  await wait(s=>!s.settings.tiger.humanizationEnabled);
  await page.locator('label.switch').filter({has:page.locator('[data-setting="tiger.humanizationEnabled"]')}).click();
  await wait(s=>s.settings.tiger.humanizationEnabled);
  await page.locator('[data-setting="tiger.humanizationRampMs"]').evaluate(e=>{e.value='80';e.dispatchEvent(new Event('input',{bubbles:true}));});
  await wait(s=>s.settings.tiger.humanizationRampMs===80);
  for(const key of ['bezierEnabled','tremorEnabled','motionSmoothingEnabled','transitionsEnabled']){
   if((await state()).settings.tiger[key]){
    await page.locator('label.switch').filter({has:page.locator('[data-setting="tiger.'+key+'"]')}).click();
    await wait(s=>!s.settings.tiger[key]);
   }
   await page.locator('label.switch').filter({has:page.locator('[data-setting="tiger.'+key+'"]')}).click();
   await wait(s=>s.settings.tiger[key]);
  }
  await page.locator('[data-setting="tiger.tremorAmplitudePx"]').evaluate(e=>{e.value='.6';e.dispatchEvent(new Event('input',{bubbles:true}));});
  await wait(s=>Math.abs(s.settings.tiger.tremorAmplitudePx-.6)<1e-5);
  assert.equal(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),true);
  await page.locator('[data-aim-subtab="general"]').click();
  const saved=(await state()).settings.tiger;
  assert.equal(saved.enabled,false);assert.equal(saved.secondAimKeybind,'KeyK');
  assert.deepEqual(errors,[]);
  await new Promise((resolve,reject)=>{
   const check=spawn(process.execPath,[path.join(__dirname,'WebNavigation.cjs')],{cwd:root,env:{...process.env,NOLIMIT_WEB_URL:base},stdio:'inherit',windowsHide:true});
   check.once('error',reject);check.once('exit',code=>code===0?resolve():reject(Error('Navigation failed')));
  });
  await page.close();await stop();await start(false);
  assert.deepEqual((await state()).settings.tiger,saved);
  await fs.writeFile(path.join(root,'out/benchmarks/bindings-integration.json'),JSON.stringify({passed:true,keyboard:true,rightMouse:true,sideMouse:true,cancel:true,clear:true,independentBindings:true,selectionModes:true,aimBuddySettings:true,persistenceAcrossRestart:true,aimAssistEnabled:false},null,2));
  console.log('Native bindings, mouse capture, cancel/clear, selection modes, AimBuddy settings and restart persistence: passed.');
 }finally{if(browser)await browser.close();await stop();}
})().catch(e=>{console.error(e);process.exitCode=1;});
