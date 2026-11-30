#pragma once
#include <NoLimit/Core/Types.hpp>
#include <filesystem>
#include <memory>
#include <string>

namespace nolimit::inference {
class IDetector {
public:
    virtual ~IDetector() = default;
    // Input valid only during call. Caller owns output; implementations reuse tensors.
    virtual void detect(const Frame& frame, DetectionBatch& output) = 0;
};
class DemoDetector final : public IDetector {
public:
    void detect(const Frame& frame, DetectionBatch& output) override;
};
// Native ORT version/model validation utility. See YoloDetector for inference.
class OnnxRuntime final {
public:
    OnnxRuntime();
    ~OnnxRuntime();
    OnnxRuntime(const OnnxRuntime&) = delete;
    OnnxRuntime& operator=(const OnnxRuntime&) = delete;
    [[nodiscard]] std::string version() const;
    void validate_model(const std::filesystem::path& model) const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
