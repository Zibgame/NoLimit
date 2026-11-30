const fs = require('fs');
const path = 'src/native/Aiming/AimController.cpp';
let s = fs.readFileSync(path, 'utf8');
const crlf = s.includes('\r\n');
const L = (t) => (crlf ? t.replace(/\n/g, '\r\n') : t);
const before = L(`    // FOV tracking always compensates the observation age: the detection is
    // already stale when it arrives, so aiming at its raw position would lag a
    // moving target by one capture interval. The optional prediction ticks add
    // speculative lead on top; the base latency compensation is not optional.
    const bool predict_here = s.detection_area == 1 ? true : (s.prediction_enabled && !retained);`);
const after = L(`    // FOV tracking must keep gliding when a detection is briefly retained,
    // so extrapolate there even without the optional prediction toggle. A
    // moving target is led only when the user enables prediction: the measured
    // screen velocity includes camera motion, so unconditional extrapolation
    // would overshoot while the snap is still moving the camera.
    const bool predict_here =
        s.detection_area == 1 ? (s.prediction_enabled || retained)
                              : (s.prediction_enabled && !retained);`);
if (!s.includes(before)) { console.error('predict block not found'); process.exit(1); }
s = s.replace(before, after);
fs.writeFileSync(path, s);
console.log('reverted predict, crlf=' + crlf);
