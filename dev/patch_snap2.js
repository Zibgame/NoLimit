const fs = require('fs');
const path = 'src/native/Aiming/AimController.cpp';
let s = fs.readFileSync(path, 'utf8');
const crlf = s.includes('\r\n');
const L = (t) => (crlf ? t.replace(/\n/g, '\r\n') : t);
const before = L(`            const double camera_vx = motion_dt_ms_ > 1e-9 ? last_delta_px_x_ / motion_dt_ms_ : 0.0;
            const double camera_vy = motion_dt_ms_ > 1e-9 ? last_delta_px_y_ / motion_dt_ms_ : 0.0;
            const auto px = snap_.update(dx - pending_px, dy - pending_py, motion_dt_ms_,
                                         s.snap_strength / 100.0,
                                         movement_profile(s).max_speed_px_per_ms,
                                         vx_ + camera_vx, vy_ + camera_vy);`);
const after = L(`            const double camera_vx = motion_dt_ms_ > 1e-9 ? last_delta_px_x_ / motion_dt_ms_ : 0.0;
            const double camera_vy = motion_dt_ms_ > 1e-9 ? last_delta_px_y_ / motion_dt_ms_ : 0.0;
            // Feed-forward only once the reticle is on the target: during a
            // long flick the arrival clamp already saturates the move, and a
            // stale velocity would only add noise. In tracking the world
            // velocity keeps the reticle glued to a moving target.
            const bool tracking = distance < 30.0;
            const auto px = snap_.update(dx - pending_px, dy - pending_py, motion_dt_ms_,
                                         s.snap_strength / 100.0,
                                         movement_profile(s).max_speed_px_per_ms,
                                         tracking ? vx_ + camera_vx : 0.0,
                                         tracking ? vy_ + camera_vy : 0.0);`);
if (!s.includes(before)) { console.error('feed-forward block not found'); process.exit(1); }
s = s.replace(before, after);
fs.writeFileSync(path, s);
console.log('patched tracking gate, crlf=' + crlf);
