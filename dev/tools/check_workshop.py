"""Isolated native integration test; never edits the user's root preferences."""
import hashlib
import json
import pathlib
import shutil
import subprocess
import time
import urllib.request

root=pathlib.Path(__file__).resolve().parents[2]
folder=root/'out/qa-integration'
folder.mkdir(exist_ok=True)
shutil.copy2(root/'NoLimit.exe',folder/'NoLimit.exe')
shutil.copytree(root/'runtime',folder/'runtime',dirs_exist_ok=True)
(folder/'models').mkdir(exist_ok=True)
catalog=json.loads((root/'models/catalog.json').read_text(encoding='utf8'))
for entry in catalog['models']:
    entry['path']=(root/entry['path']).as_posix()
(folder/'models/catalog.json').write_text(json.dumps(catalog),encoding='utf8')
process=subprocess.Popen([str(folder/'NoLimit.exe'),'--windowed','--no-browser','--web-port','9879',
    '--model',str(root/'models/robrun.onnx'),'--format','yolov5','--source',
    'D:/NoLimit-training/robrun/keyframes/0584.jpg'],cwd=folder)
url='http://127.0.0.1:9879'
token=''
events=[]
def request(path,body=None,method='GET'):
    data=None if body is None else json.dumps(body).encode()
    headers={} if data is None else {'Content-Type':'application/json','X-NoLimit-Token':token}
    with urllib.request.urlopen(urllib.request.Request(url+path,data=data,headers=headers,method=method),timeout=4) as response:
        return json.load(response)
def wait_for(predicate,timeout=20):
    deadline=time.monotonic()+timeout
    while time.monotonic()<deadline:
        try:
            state=request('/api/state')
            if predicate(state):return state
        except OSError:pass
        time.sleep(.05)
    raise AssertionError('Native engine state deadline exceeded')
def record(name,state):
    t=state['telemetry'];events.append({'check':name,'state':t['modelState'],'active':t['activeModel'],
        'generation':t['modelGeneration'],'format':t['effectiveFormat'],'detections':t['detections'],
        'bestScore':t['bestScore'],'revision':state['revision'],'applied':state['appliedRevision']})
try:
    state=wait_for(lambda s:s['telemetry']['modelState']=='active')
    token=request('/api/session')['token']
    assert state['telemetry']['effectiveFormat']==0 and state['telemetry']['detections']>=2
    assert state['telemetry']['modelFingerprint']==hashlib.sha256((root/'models/robrun.onnx').read_bytes()).hexdigest()
    record('v8_auto_detection_despite_v5_setting',state)
    request('/api/settings',{'fov':{'enabled':True,'radius':123,'color':'#0088ff','opacity':.4}},'PATCH')
    state=wait_for(lambda s:s['revision']==s['appliedRevision'])
    assert state['settings']['fov']['radius']==123
    record('fov_applied',state)
    generation=state['telemetry']['modelGeneration']
    request('/api/settings',{'detection':{'captureSize':960,'inputSize':1280}},'PATCH')
    state=wait_for(lambda s:s['telemetry']['modelState']=='active' and s['telemetry']['modelGeneration']>generation and s['revision']==s['appliedRevision'])
    assert state['telemetry']['inputWidth']==960 and state['telemetry']['inputHeight']==960
    assert state['settings']['detection']['captureSize']==960 and state['settings']['detection']['inputSize']==1280
    record('center_roi_applied_fixed_input_preserved',state)
    generation=state['telemetry']['modelGeneration']
    request('/api/settings',{'detection':{'captureSize':0,'inputSize':640}},'PATCH')
    state=wait_for(lambda s:s['telemetry']['modelState']=='active' and s['telemetry']['modelGeneration']>generation and s['revision']==s['appliedRevision'])

    request('/api/models/select',{'id':'fortnite'},'POST')
    state=wait_for(lambda s:s['telemetry']['modelState']=='active' and s['telemetry']['activeModel'].endswith('/fortnite.onnx'))
    assert state['telemetry']['effectiveFormat']==1
    old_hash=state['telemetry']['modelFingerprint'];record('fortnite_session_confirmed',state)
    request('/api/settings',{'model':{'path':'models/missing.onnx'}},'PATCH')
    state=wait_for(lambda s:s['telemetry']['modelState']=='error')
    assert state['telemetry']['modelFingerprint']==old_hash and state['telemetry']['activeModel'].endswith('/fortnite.onnx')
    record('missing_file_keeps_previous_session',state)
    request('/api/settings',{'boxes':{'width':2}},'PATCH')
    time.sleep(.2)
    assert request('/api/state')['telemetry']['modelState']=='error'
    request('/api/models/select',{'id':'robrun-v1'},'POST')
    state=wait_for(lambda s:s['telemetry']['modelState']=='active' and s['telemetry']['activeModel'].endswith('/robrun.onnx') and s['revision']==s['appliedRevision'])
    assert state['settings']['heads']['classId']==1 and state['settings']['detection']['format']==0
    assert state['telemetry']['detections']>=2
    record('recovery_and_correct_head_mapping',state)
    old_hash=state['telemetry']['modelFingerprint']
    request('/api/settings',{'capture':{'mode':'file','path':'missing-video.mp4'}},'PATCH')
    state=wait_for(lambda s:s['telemetry']['modelState']=='error')
    assert state['telemetry']['modelFingerprint']==old_hash
    record('missing_source_keeps_previous_session',state)
    request('/api/settings',{'capture':{'mode':'file','path':'D:/NoLimit-training/robrun/keyframes/0584.jpg'}},'PATCH')
    state=wait_for(lambda s:s['telemetry']['modelState']=='active' and s['revision']==s['appliedRevision'])
    record('source_recovery',state)
    if any(e['id']=='robrun-v1' for e in catalog['models']):
        request('/api/models/select',{'id':'robrun-v1'},'POST')
        state=wait_for(lambda s:s['telemetry']['modelState']=='active' and s['telemetry']['activeModel'].endswith('/robrun.onnx'))
        assert state['telemetry']['effectiveFormat']==0 and state['settings']['heads']['classId']==1
        record('v1_native_session_confirmed',state)
    (root/'out/benchmarks/workshop-integration.json').write_text(json.dumps({'passed':True,'checks':events},indent=2))
    print(json.dumps({'passed':True,'checks':events},indent=2))
finally:
    try:request('/api/action',{'action':'quit'},'POST')
    except OSError:pass
    try:process.wait(timeout=10)
    except subprocess.TimeoutExpired:process.terminate()
