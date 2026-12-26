#pragma once
#include <NoLimit/UI/WebControl.hpp>
#include <nlohmann/json_fwd.hpp>

namespace nolimit::ui::settings_codec {
nlohmann::json settings_json(const WebSettings&);
WebSettings parse_settings(const nlohmann::json&, std::size_t monitors);
void known_keys(const nlohmann::json& patch, const nlohmann::json& schema);
} // namespace nolimit::ui::settings_codec
