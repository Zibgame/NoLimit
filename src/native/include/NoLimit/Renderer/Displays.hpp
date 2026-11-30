#pragma once
#include <NoLimit/Core/Windows.hpp>
#include <string>
#include <vector>
namespace nolimit::renderer {
struct Display { HMONITOR handle{};RECT bounds{};bool primary{};std::string label; };
[[nodiscard]] std::vector<Display> enumerate_displays();
}
