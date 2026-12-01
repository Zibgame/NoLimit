# Based on AimBuddy

Source: https://github.com/1337Xcode/AimBuddy
Pinned commit: 9a5987ea4a6e7b0f437b4323f2172d77d234cc1e
Original directory: app/src/main/cpp/core
License: AimBuddy Community Free Use License v1.0; see LICENSE.

The 16 initial files plus global_motion.h/.cpp are based on the pinned sources.
The downstream extensions are documented in UPSTREAM.json:
- optional deferred motion recording (recordMotion, default true);
- optional stateless acquisition speed envelope (null by default), supplied by NoLimit;
- optional body/head reference fractions (anatomical defaults preserved);
- optional near-acquisition displacement budget based on observation age,
  camera delay and calibration confidence (guardNearLanding, default false).

NoLimit enables the guard only through its adapter. It limits unobserved travel
rather than smoothing detections. Acquisitions starting far away retain the
upstream response throughout; unknown camera gain can still cause overshoot.
NoLimit's adapter is src/native/Aiming/AimController.cpp. Other adaptations:
- map timestamped NoLimit detections and known head class into the native tracker;
- map settings to native AimSettings, use a strict visual FOV boundary;
- translate virtual touch displacements into relative MAKCU counts, preserving fractions;
- do not translate touch down/up into mouse clicks;
- enforce no output on stale/invalid input, release and device failure;
- feed original GlobalMotionEstimator from a tiny centered BGRA-to-RGBA sample,
  exclude detected moving objects and learn actual camera gain/delay from quality-checked measurements;
- defer motion recording until a relative packet was successfully sent, recording
  actual integer counts and send time, rather than planned Android touch travel.

No Android, JNI, evdev, NCNN, detector or rendering code is imported.
PlayerInput remains unknown (0). Low-quality camera measurements use the original
model-only fallback; measured gain/delay are exposed through local telemetry.
This does not certify performance for every game sensitivity.

Derivative distribution must remain free under this same license, retain notices,
link the repository and display "Based on AimBuddy". Commercial use is prohibited.
