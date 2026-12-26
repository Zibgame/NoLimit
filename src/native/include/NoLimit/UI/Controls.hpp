#pragma once
#include <NoLimit/Core/Types.hpp>
#include <NoLimit/Aiming/AimSettings.hpp>
namespace nolimit::ui {
struct BoxAppearance {
    bool enabled{true};
    Color color{0, 1, 0, 1};
    float thickness{1};
    bool corners{}, rainbow{}, filled{};
    float speed{.15F}, fill_opacity{.08F};
};
// Source compatibility for older integrations; new code uses aiming::AimSettings.
using TigerBotSettings = aiming::AimSettings;

struct Controls {
    float confidence{.50F}, iou{.45F};
    bool show_fps{true};
    bool always_on_top{true};
    bool share_in_capture{};
    Color fps_color{1, 1, 0, 1};
    int class_filter{-1}, format{1};
    bool cpu{}, stretch{};
    int input_size{640}, capture_size{};
    int monitor_index{}, hold_ms{40}, head_class{-2}, box_class{-1};
    bool tracking{true};
    int prediction_ms{40}, stale_ms{150};
    bool fov_enabled{};
    float fov_radius{180}, fov_thickness{1.5F};
    Color fov_color{.65F, .55F, 1, .7F};
    BoxAppearance boxes;
    BoxAppearance heads{true, {1, .3F, .55F, 1}};
    aiming::AimSettings tiger;
};
[[nodiscard]] Color color_at(const BoxAppearance& style, double seconds) noexcept;
} // namespace nolimit::ui
