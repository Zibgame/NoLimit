#pragma once
#include <NoLimit/Core/Types.hpp>
#include <NoLimit/Core/Windows.hpp>
#include <stop_token>
#include <filesystem>
#include <memory>

namespace nolimit::capture {
class IFrameSource {
public:
    virtual ~IFrameSource() = default;
    virtual bool read(Frame& destination) = 0; // false = end of stream; errors throw
};
[[nodiscard]] std::unique_ptr<IFrameSource> make_source(const std::filesystem::path& path);
enum class DesktopUpdates {images_only,with_heartbeat};
// with_heartbeat may return destination.unchanged=true without pixel data.
// images_only preserves the normal read contract: every success has pixels.
// center_crop > 0 reads back only the centered square of that side on the GPU
// (identity rotation); frame.desktop_left/top carry the crop offset.
[[nodiscard]] std::unique_ptr<IFrameSource> make_desktop_source(HMONITOR monitor, std::stop_token stop = {},
    DesktopUpdates updates=DesktopUpdates::images_only, std::uint32_t center_crop = 0);
// Empty path selects a deterministic synthetic image. WIC handles still images;
// Media Foundation decodes recorded video. Factory must run in a COM apartment.
}
