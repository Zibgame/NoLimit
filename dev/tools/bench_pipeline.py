"""Development-only paired benchmark using the native loopback telemetry API."""
import json
import pathlib
import subprocess
import time
import urllib.request

root = pathlib.Path(__file__).resolve().parents[2]
folder = root / 'out/benchmarks'
for name, binary in [('before', root/'out/benchmarks/baseline/NoLimit.exe'), ('after', root/'NoLimit.exe')]:
    report = folder/f'pipeline-{name}-smoke.json'
    command = [str(binary), '--windowed', '--source', 'D:/NoLimit-training/robrun/keyframes/0584.jpg',
               '--model', str(root/'models/robrun.onnx'), '--format', 'yolov8', '--confidence', '.35',
               '--smoke-test', '--frames', '2400', '--web-port', '9877', '--report', str(report)]
    process = subprocess.Popen(command, cwd=binary.parent)
    samples = []
    deadline = time.monotonic()+40
    while process.poll() is None and time.monotonic() < deadline:
        try:
            with urllib.request.urlopen('http://127.0.0.1:9877/api/state', timeout=.5) as response:
                state = json.load(response)['telemetry']
            if state['inferred'] > 10 and len(samples) < 120:
                samples.append(state)
        except (OSError, ValueError):
            pass
        time.sleep(.05)
    code = process.wait(timeout=10)
    (folder/f'pipeline-{name}-samples.json').write_text(json.dumps(samples, indent=2))
    print(name, code, len(samples), flush=True)
