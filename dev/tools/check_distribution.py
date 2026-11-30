"""Check relocation, argument forwarding and deployed preference persistence."""
import json
from pathlib import Path
import shutil
import subprocess
import time
import urllib.request

root = Path(__file__).resolve().parents[2]
folder = root / 'out/qa portable distribution'
folder.mkdir(exist_ok=True)
shutil.copy2(root/'NoLimit.exe', folder/'NoLimit.exe')
shutil.copytree(root/'runtime', folder/'runtime', dirs_exist_ok=True)
(folder/'data').mkdir(exist_ok=True)
preferences = folder/'data/nolimit.settings.json'
preferences.write_text(json.dumps({'boxes': {'color': '#123456'}, 'capture': {'mode': 'demo'}}))
process = subprocess.Popen([str(folder/'NoLimit.exe'), '--no-browser', '--web-port', '9881'], cwd='C:/Windows')
base = 'http://127.0.0.1:9881'
token = ''

def request(path, value=None, method='GET'):
    data = None if value is None else json.dumps(value).encode()
    headers = {'Content-Type': 'application/json', 'X-NoLimit-Token': token}
    with urllib.request.urlopen(urllib.request.Request(base+path, data=data, headers=headers, method=method), timeout=3) as response:
        return json.load(response)

try:
    deadline = time.monotonic()+15
    while True:
        try:
            state = request('/api/state')
            break
        except OSError:
            if time.monotonic() >= deadline:
                raise
            time.sleep(.05)
    assert state['settings']['boxes']['color'] == '#123456'
    token = request('/api/session')['token']
    request('/api/settings', {'boxes': {'color': '#654321'}}, 'PATCH')
    assert json.loads(preferences.read_text())['boxes']['color'] == '#654321'
    with urllib.request.urlopen(base, timeout=3) as response:
        assert b'NoLimit' in response.read()
finally:
    try:
        request('/api/action', {'action': 'quit'}, 'POST')
    except OSError:
        pass
    process.wait(timeout=10)
assert process.returncode == 0
assert (folder/'data/logs/NoLimit.log').is_file()
assert not (folder/'nolimit.settings.json').exists()
assert not (folder/'NoLimit.log').exists()
assert not list(folder.glob('*.dll'))
report = folder/'data/reports/rapport été avec espaces.json'
result = subprocess.run([str(folder/'NoLimit.exe'), '--demo', '--windowed', '--smoke-test',
                         '--frames', '20', '--web-port', '0', '--report', str(report)], cwd='C:/Windows', timeout=20)
assert result.returncode == 0 and report.is_file()
assert json.loads(report.read_text())['passed']
failure = subprocess.run([str(folder/'NoLimit.exe'), '--smoke-test', '--unknown-option'], cwd='C:/Windows', timeout=10)
assert failure.returncode == 1
summary = {'passed': True, 'relocated': True, 'foreignWorkingDirectory': True,
           'unicodeArguments': True, 'quotedReportPath': True, 'exitCodes': [0, 1],
           'preferencesLoadedAndSaved': True, 'webAssetsServed': True, 'rootDllCount': 0}
(root/'out/benchmarks/distribution-integration.json').write_text(json.dumps(summary, indent=2))
print(json.dumps(summary, indent=2))
