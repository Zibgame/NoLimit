"""Native screen-capture model-switch regression; isolated preferences."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import time
import urllib.request

root=Path(__file__).resolve().parents[2]
folder=root/'out/qa-screen-switch'
folder.mkdir(exist_ok=True)
shutil.copy2(root/'NoLimit.exe',folder/'NoLimit.exe')
shutil.copytree(root/'runtime',folder/'runtime',dirs_exist_ok=True)
(folder/'models').mkdir(exist_ok=True)
catalog=json.loads((root/'models/catalog.json').read_text(encoding='utf8'))
for entry in catalog['models']:entry['path']=(root/entry['path']).as_posix()
(folder/'models/catalog.json').write_text(json.dumps(catalog),encoding='utf8')
process=subprocess.Popen([str(folder/'NoLimit.exe'),'--screen','--windowed','--no-browser',
    '--model',str(root/'models/fortnite.onnx'),'--format','yolov5','--web-port','9880'],cwd=folder)
base='http://127.0.0.1:9880'
token=''
def request(path,body=None):
    data=None if body is None else json.dumps(body).encode()
    headers={} if data is None else {'Content-Type':'application/json','X-NoLimit-Token':token}
    with urllib.request.urlopen(urllib.request.Request(base+path,data=data,headers=headers),timeout=4) as response:
        return json.load(response)
def wait(predicate):
    deadline=time.monotonic()+30
    while time.monotonic()<deadline:
        try:
            state=request('/api/state')
            if predicate(state):return state
        except OSError:pass
        time.sleep(.05)
    raise AssertionError('Screen model switch timed out')
checks=[]
try:
    state=wait(lambda s:s['telemetry']['modelState']=='active')
    token=request('/api/session')['token']
    generation=state['telemetry']['modelGeneration']
    for model_id,filename in [('robrun-v1','robrun.onnx'),('fortnite','fortnite.onnx'),('robrun-v1','robrun.onnx')]:
        captured=state['telemetry']['captured']
        request('/api/models/select',{'id':model_id})
        state=wait(lambda s:s['telemetry']['modelState']=='active' and
            s['telemetry']['activeModel'].endswith('/'+filename) and
            s['telemetry']['modelGeneration']>generation and s['revision']==s['appliedRevision'])
        t=state['telemetry']
        assert t['captured']>=captured, 'Capture restarted during detector handoff'
        assert t['modelFingerprint']==hashlib.sha256((root/'models'/filename).read_bytes()).hexdigest()
        generation=t['modelGeneration']
        checks.append({'model':filename,'generation':generation,'captured':t['captured'],'inferred':t['inferred']})
    report={'passed':True,'screen':True,'checks':checks}
    (root/'out/benchmarks/screen-switch-integration.json').write_text(json.dumps(report,indent=2))
    print(json.dumps(report,indent=2))
finally:
    try:request('/api/action',{'action':'quit'})
    except OSError:pass
    try:process.wait(timeout=10)
    except subprocess.TimeoutExpired:process.terminate()
