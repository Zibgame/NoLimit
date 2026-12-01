#include <NoLimit/Aiming/AimController.hpp>
#if !defined(WITHOUT_SCENE)
#include <NoLimit/App/SceneMotion.hpp>
#endif
#include <iostream>
#include <cstdlib>
#include <string_view>
#include <cmath>
#include <deque>
#include <vector>
#include <algorithm>
using namespace nolimit;
using namespace nolimit::aiming;
struct Metrics {
    double overshoot, path, arrival, tail, final_error;
    int crossings;
};
Metrics simulate(double actual_gain, double actual_delay, float strength, double initial,
                 double velocity, bool humanized = false, bool all_effects = false) {
    AimController c(42);
    AimSettings s;
    s.enabled = true;
    s.humanization_enabled = humanized;
    s.bezier_enabled = s.tremor_enabled = s.motion_smoothing_enabled = s.transitions_enabled =
        all_effects;
    s.aim_boundary = 1;
    s.camera_gain = .5F;
    s.mouse_sensitivity = strength;
    s.flick_speed = 100;
    s.fov_radius = 120;
#if !defined(WITHOUT_SCENE)
    app::SceneMotion scene;
#endif
    struct Move {
        double due;
        int dx, dy;
    };
    std::deque<Move> moves;
    std::deque<DetectionBatch> frames;
    DetectionBatch observed;
    double target = initial, target_y = 128, camera_shift = 0, camera_shift_y = 0, lastcap = -1000;
    int frameid = 0, crossings = 0, lastsign = 1;
    double path = 0, overshoot = 0, maxerror = 0, settled = -1;
    std::vector<double> errors;
    std::vector<unsigned char> texture(256 * 256);
    unsigned state = 42;
    for (auto& t : texture) {
        state = state * 1664525u + 1013904223u;
        t = static_cast<unsigned char>(state >> 24);
    }
    for (int i = 0; i < 1200; ++i) {
        double now = 1000 + i * 1000. / 240;
        if (i)
            target += velocity * 1000. / 240 / 1000.;
        while (!moves.empty() && moves.front().due <= now) {
            double delta = -actual_gain * moves.front().dx;
            target += delta;
            camera_shift += delta;
            const double dy = -actual_gain * moves.front().dy;
            target_y += dy;
            camera_shift_y += dy;
            path += std::abs(delta);
            moves.pop_front();
        }
        if (now - lastcap >= 1000. / 30 - 1e-6) {
            lastcap = now;
            ++frameid;
            DetectionBatch b;
            b.sequence = frameid;
            b.count = 1;
            b.captured = Clock::time_point(std::chrono::duration_cast<Clock::duration>(
                std::chrono::duration<double, std::milli>(now)));
            float jitter = frameid % 7 == 0 ? 4.F : 0.F;
            b.detections[0] = {
                {float(target) - 10 + jitter, float(target_y) - 25, 20, 50}, .95F, 0};
#if !defined(WITHOUT_SCENE)
            Frame f;
            f.width = f.height = 256;
            f.captured = b.captured;
            f.bgra.resize(256 * 256 * 4);
            int shift = int(std::round(camera_shift));
            int shift_y = int(std::round(camera_shift_y));
            for (int y = 0; y < 256; ++y)
                for (int x = 0; x < 256; ++x) {
                    auto grey =
                        texture[((y - shift_y + 65536) % 256) * 256 + ((x - shift + 65536) % 256)];
                    auto* p = f.bgra.data() + (y * 256 + x) * 4;
                    p[0] = p[1] = p[2] = grey;
                    p[3] = 255;
                }
            scene.measure(f, b);
#endif
            frames.push_back(b);
        }
        while (!frames.empty() &&
               milliseconds(frames.front().captured.time_since_epoch()) <= now - 30) {
            observed = frames.front();
            frames.pop_front();
        }
        auto out = c.step(observed, s, 128, 128, 256, 256, -1, now);
#if !defined(WITHOUT_SCENE)
        if (out.dx || out.dy)
            c.record_applied(out.dx, out.dy, now);
#endif
        if (out.dx || out.dy)
            moves.push_back({now + actual_delay, out.dx, out.dy});
        double error = target - 128;
        overshoot = std::max(overshoot, -error);
        int sign = error > 3 ? 1 : error < -3 ? -1 : 0;
        if (sign && sign != lastsign) {
            ++crossings;
            lastsign = sign;
        }
        maxerror = std::max(maxerror, std::abs(error));
        if (std::abs(error) <= 5 && settled < 0)
            settled = now - 1000;
        if (now > 2000)
            errors.push_back(std::hypot(error, target_y - 128));
    }
    std::sort(errors.begin(), errors.end());
    std::cout << "{\"gainUsed\":" << c.diagnostics().gain_x
              << ",\"delayUsedMs\":" << c.diagnostics().delay_ms
              << ",\"confidence\":" << c.diagnostics().confidence << ",\"crossings\":" << crossings
              << ",\"overshootPx\":" << overshoot << ",\"pathPx\":" << path
              << ",\"maxError\":" << maxerror << ",\"firstArrivalMs\":" << settled
              << ",\"tailP95Px\":" << errors[size_t((errors.size() - 1) * .95)]
              << ",\"finalError\":" << target - 128 << "}\n";
    return {overshoot,    path,     settled, errors[size_t((errors.size() - 1) * .95)],
            target - 128, crossings};
}

int main(int argc, char** argv) {
    if (argc > 1 && std::string_view(argv[1]) == "--verify") {
        // Fixed seed, 30 Hz detections delayed 30 ms, 240 Hz control,
        // actual camera gain 2 px/count with 80 ms actuation delay.
        const bool all_effects = argc > 2 && std::string_view(argv[2]) == "--effects";
        const bool humanized =
            all_effects || argc > 2 && std::string_view(argv[2]) == "--humanized";
        const auto near = simulate(2, 80, 2, 139, 0, humanized, all_effects);
        const auto high_gain = simulate(4, 80, 2, 139, 0, humanized, all_effects);
        const auto far = simulate(2, 80, 2, 206, 0, humanized, all_effects);
        const auto moving = simulate(2, 80, 2, 139, 150, humanized, all_effects);
        const bool passed = near.overshoot <= 2 && near.crossings == 0 && near.arrival > 0 &&
                            near.arrival <= 220 && near.tail <= 2 && high_gain.overshoot <= 10 &&
                            far.arrival > 0 && far.arrival <= 300 && far.tail <= 3 &&
                            moving.arrival > 0 && moving.arrival <= 220 && moving.tail <= 8;
        if (!passed)
            std::cerr << "Landing simulation regression\n";
        return passed ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    simulate(argc > 1 ? std::atof(argv[1]) : 2., argc > 2 ? std::atof(argv[2]) : 80.,
             argc > 3 ? float(std::atof(argv[3])) : 2.F, argc > 4 ? std::atof(argv[4]) : 139.,
             argc > 5 ? std::atof(argv[5]) : 0.);
}
