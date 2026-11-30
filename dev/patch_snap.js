const fs = require('fs');
const path = 'src/native/Aiming/AimController.cpp';
let s = fs.readFileSync(path, 'utf8');
const crlf = s.includes('\r\n');
const L = (t) => (crlf ? t.replace(/\n/g, '\r\n') : t);

// 1) Always predict in FOV: compensate the observation age for moving targets.
const pBefore = L(`    // FOV tracking must keep gliding when a detection is briefly retained,
    // so extrapolate there even without the optional prediction toggle. A
    // moving target is led only when the user enables prediction: the measured
    // screen velocity includes camera motion, so unconditional extrapolation
    // would overshoot while the snap is still moving the camera.
    const bool predict_here =
        s.detection_area == 1 ? (s.prediction_enabled || retained)
                              : (s.prediction_enabled && !retained);`);
const pAfter = L(`    // FOV tracking always compensates the observation age: the detection is
    // already stale when it arrives, so aiming at its raw position would lag a
    // moving target by one capture interval. The optional prediction ticks add
    // speculative lead on top; the base latency compensation is not optional.
    const bool predict_here = s.detection_area == 1 ? true : (s.prediction_enabled && !retained);`);
if (!s.includes(pBefore)) { console.error('predict block not found'); process.exit(1); }
s = s.replace(pBefore, pAfter);

// 2) Feed the snap the WORLD velocity (screen velocity + camera velocity).
const start = s.indexOf('            // No velocity feed-forward here');
const endMarker = '            delta = {px.first / last_gain_, px.second / last_gain_};';
const end = s.indexOf(endMarker, start);
if (start < 0 || end < 0) { console.error('feed-forward span not found'); process.exit(1); }
const fAfter = L(`            // The measured target velocity is a screen velocity (world motion
            // minus camera motion). Add back the camera's own velocity, recovered
            // from the previous snap output, to get the WORLD velocity. Feeding
            // the screen velocity directly would be positive feedback and would
            // oppose the snap; the world velocity leads a moving target correctly.
            const double camera_vx = motion_dt_ms_ > 1e-9 ? last_delta_px_x_ / motion_dt_ms_ : 0.0;
            const double camera_vy = motion_dt_ms_ > 1e-9 ? last_delta_px_y_ / motion_dt_ms_ : 0.0;
            const auto px = snap_.update(dx - pending_px, dy - pending_py, motion_dt_ms_,
                                         s.snap_strength / 100.0,
                                         movement_profile(s).max_speed_px_per_ms,
                                         vx_ + camera_vx, vy_ + camera_vy);
            last_delta_px_x_ = px.first;
            last_delta_px_y_ = px.second;
            delta = {px.first / last_gain_, px.second / last_gain_};`);
s = s.slice(0, start) + fAfter + s.slice(end + endMarker.length);

fs.writeFileSync(path, s);
console.log('patched snap controller, crlf=' + crlf);
