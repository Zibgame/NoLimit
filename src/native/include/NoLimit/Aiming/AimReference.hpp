#pragma once
#include <NoLimit/Aiming/AimSettings.hpp>
#include <utility>
namespace nolimit::aiming {
[[nodiscard]] inline std::pair<double, double>
movement_reference(const AimSettings& s, double x, double y, int width, int height) noexcept {
    return s.detection_area == 1 ? std::pair{width * .5, height * .5} : std::pair{x, y};
}
} // namespace nolimit::aiming
