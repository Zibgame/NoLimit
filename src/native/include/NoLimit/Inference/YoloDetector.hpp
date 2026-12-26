#pragma once
#include <NoLimit/Inference/IDetector.hpp>
#include <span>
namespace nolimit::inference {
// Explicit formats prevent the ambiguous [1,N,6] case from being guessed incorrectly.
enum class YoloFormat { v8, v5, xyxy };
struct YoloOptions {
    YoloFormat format{YoloFormat::v8};
    int input_size{640}; // only used for dynamic spatial input dimensions
    int capture_size{}; // 0: full frame; otherwise centered square in source pixels
    bool use_gpu{true};
    bool stretch{};
    float confidence{0.50F};
    float iou{0.45F};
    int class_filter{-1}; // -1: all classes; class indices are model-specific
    int ignored_class{-1}; // model metadata: reject winning class, never its runner-up
};
struct Letterbox {
    int width{},height{},resized_width{},resized_height{},left{},top{};
    float scale_x{},scale_y{};
};
[[nodiscard]] Letterbox letterbox(int source_width,int source_height,int width,int height);
[[nodiscard]] Letterbox resize_transform(int source_width,int source_height,int width,int height,bool stretch);
void prepare_yolo_input(const Frame& frame, const Letterbox& transform, std::span<float> destination);
class YoloPreprocessor final {
public:
    void prepare(const Frame&,const Letterbox&,std::span<float>);
private:
    struct Sample {std::size_t a{},b{};float weight{};};
    std::vector<Sample> x_,y_;
    std::uint32_t source_width_{},source_height_{};
    Letterbox transform_{};
};
struct ModelInfo {
    int input_width{},input_height{},classes{};
    YoloFormat format{YoloFormat::v8};
    std::vector<std::int64_t> output_shape;
    std::vector<std::string> class_names;
};
[[nodiscard]] YoloFormat resolve_yolo_format(std::span<const std::int64_t>,YoloFormat requested);
class YoloDecoder final {
public:
    explicit YoloDecoder(std::size_t capacity);
    void decode(std::span<const float> tensor, std::span<const std::int64_t> shape,
                const YoloOptions& options, const Letterbox& transform,
                std::uint32_t source_width, std::uint32_t source_height, DetectionBatch& result);
private:
    std::vector<Detection> candidates_;
    std::size_t capacity_;
};
class YoloDetector final : public IDetector {
public:
    explicit YoloDetector(const std::filesystem::path& model, YoloOptions options={});
    ~YoloDetector();
    YoloDetector(const YoloDetector&)=delete;
    YoloDetector& operator=(const YoloDetector&)=delete;
    void detect(const Frame& frame,DetectionBatch& output) override;
    void set_filter(float confidence,float iou,int class_filter) noexcept;
    void set_stretch(bool enabled) noexcept;
    [[nodiscard]] ModelInfo info() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
