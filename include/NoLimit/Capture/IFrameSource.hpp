#pragma once
#include <NoLimit/Core/Types.hpp>
#include <filesystem>
#include <memory>

namespace nolimit::capture {
class IFrameSource {
public:
    virtual ~IFrameSource() = default;
    virtual bool read(Frame& destination) = 0; // false = end of stream; errors throw
};
[[nodiscard]] std::unique_ptr<IFrameSource> make_source(const std::filesystem::path& path);
// Empty path selects a deterministic synthetic image. WIC handles still images;
// Media Foundation decodes recorded video. Factory must run in a COM apartment.
}
