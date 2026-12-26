#pragma once
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimit {
using Clock = std::chrono::steady_clock;
struct Rect { float x{}, y{}, width{}, height{}; };
struct Color { float r{}, g{}, b{}, a{1.0F}; };
struct Rectangle {
    Rect bounds;Color color;float thickness{2.0F};
    bool corners{},filled{};float fill_opacity{.08F};
};
struct Frame {
    std::uint64_t sequence{},pointer_updates_skipped{};
    Clock::time_point captured{};
    std::chrono::nanoseconds media_time{};
    double capture_ms{};
    std::uint32_t width{}, height{};
    bool desktop{},unchanged{},black{},protected_content_masked{};
    int desktop_left{}, desktop_top{};
    std::vector<std::uint8_t> bgra; // top-down, tightly packed, B8G8R8A8
};
struct Detection { Rect bounds; float confidence{}; int class_id{}; };
struct SceneShift { float x{},y{}; bool valid{}; };
inline constexpr std::size_t max_detections = 256;
struct DetectionBatch {
    std::uint64_t sequence{},pointer_updates_skipped{};
    Clock::time_point captured{}, completed{};
    Clock::time_point motion_from{},motion_to{};
    float scene_dx{},scene_dy{},scene_quality{};
    double scene_motion_ms{};
    std::uint32_t width{}, height{};
    bool desktop{},black{},protected_content_masked{};
    int desktop_left{}, desktop_top{};
    std::array<Detection, max_detections> detections{};
    std::size_t count{},candidates{};
    float best_score{};
    double capture_ms{}, inference_ms{},queue_ms{},preprocess_ms{},run_ms{},postprocess_ms{};
};
inline double milliseconds(const Clock::duration duration) noexcept {
    return std::chrono::duration<double, std::milli>(duration).count();
}
}
