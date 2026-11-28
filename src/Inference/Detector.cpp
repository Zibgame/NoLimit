#include <NoLimit/Inference/IDetector.hpp>
#include <NoLimit/Core/Windows.hpp>
#ifdef __MINGW32__
#define _stdcall __stdcall
#endif
#include <onnxruntime_cxx_api.h>
#ifdef __MINGW32__
#undef _stdcall
#endif
namespace nolimit::inference {
void DemoDetector::detect(const Frame& frame, DetectionBatch& output) {
    output.count = 2;
    const auto w = static_cast<float>(frame.width);
    const auto h = static_cast<float>(frame.height);
    output.detections[0] = {{w * .1F, h * .2F, w * .25F, h * .4F}, .95F, 0};
    output.detections[1] = {{w * .55F, h * .3F, w * .2F, h * .3F}, .88F, 1};
}
struct OnnxRuntime::Impl {
    Ort::Env environment{ORT_LOGGING_LEVEL_WARNING, "NoLimit"};
};
OnnxRuntime::OnnxRuntime() : impl_(std::make_unique<Impl>()) {}
OnnxRuntime::~OnnxRuntime() = default;
std::string OnnxRuntime::version() const { return OrtGetApiBase()->GetVersionString(); }
void OnnxRuntime::validate_model(const std::filesystem::path& model) const {
    Ort::SessionOptions options;
    options.SetIntraOpNumThreads(1);
    options.SetInterOpNumThreads(1);
    options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
    Ort::Session session(impl_->environment, model.c_str(), options);
}
}
