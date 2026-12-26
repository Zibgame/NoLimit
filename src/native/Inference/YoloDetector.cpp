#include <NoLimit/Inference/YoloDetector.hpp>
#include <NoLimit/Core/Windows.hpp>
#ifdef __MINGW32__
#define _stdcall __stdcall
#endif
#include <onnxruntime_cxx_api.h>
#ifdef __MINGW32__
#undef _stdcall
#endif
#include <algorithm>
#include <atomic>
#include <bit>
#include <array>
#include <cmath>
#include <cstring>
#include <charconv>
#include <regex>

namespace nolimit::inference {
struct YoloDetector::Impl {
    explicit Impl(const std::filesystem::path& model,YoloOptions configuration)
        : options(configuration),decoder(100000),confidence(configuration.confidence),iou(configuration.iou),class_filter(configuration.class_filter),stretch(configuration.stretch) {
        if(!std::isfinite(options.confidence) || options.confidence<=0 || options.confidence>1 ||
           !std::isfinite(options.iou) || options.iou<0 || options.iou>1)
            throw std::invalid_argument("Confidence and IoU must be in range");
        session_options.SetIntraOpNumThreads(options.use_gpu?1:4);
        session_options.SetInterOpNumThreads(1);
        session_options.SetExecutionMode(ExecutionMode::ORT_SEQUENTIAL);
        session_options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
        if(options.use_gpu) {
            session_options.DisableMemPattern();
            using AppendDml=OrtStatus*(__stdcall*)(OrtSessionOptions*,int);
            const auto append=std::bit_cast<AppendDml>(GetProcAddress(
                GetModuleHandleW(L"onnxruntime.dll"),"OrtSessionOptionsAppendExecutionProvider_DML"));
            if(!append) throw std::runtime_error("DirectML provider is unavailable. Use --cpu or the packaged runtime.");
            Ort::ThrowOnError(append(session_options,0));
        }
        environment.DisableTelemetryEvents();
        session=Ort::Session(environment,model.c_str(),session_options);
        if(session.GetInputCount()!=1 || session.GetOutputCount()<1 || session.GetOutputCount()>2)
            throw std::runtime_error("Expected one YOLO image input and detection output (optional segmentation prototypes)");
        Ort::AllocatorWithDefaultOptions allocator;
        const auto input_type=session.GetInputTypeInfo(0);
        const auto input_info=input_type.GetTensorTypeAndShapeInfo();
        auto shape=input_info.GetShape();
        if(input_info.GetElementType()!=ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT || shape.size()!=4 ||
           (shape[0]!=1 && shape[0]!=-1) || shape[1]!=3)
            throw std::runtime_error("YOLO input must be float32 NCHW [1,3,H,W]");
        input_shape={1,3,shape[2]>0?shape[2]:options.input_size,shape[3]>0?shape[3]:options.input_size};
        if(input_shape[2]<16 || input_shape[3]<16 || input_shape[2]>4096 || input_shape[3]>4096)
            throw std::runtime_error("Unsupported model input size");
        input.resize(static_cast<std::size_t>(input_shape[2]*input_shape[3]*3),114.0F/255.0F);
        input_tensor=Ort::Value::CreateTensor<float>(memory,input.data(),input.size(),input_shape.data(),input_shape.size());
        input_name=session.GetInputNameAllocated(0,allocator).get();
        output_name=session.GetOutputNameAllocated(0,allocator).get();
        const char* inputs[]{input_name.c_str()},*outputs[]{output_name.c_str()};
        auto warmed=session.Run(Ort::RunOptions{},inputs,&input_tensor,1,outputs,1);
        const auto output_info=warmed[0].GetTensorTypeAndShapeInfo();
        output_shape=output_info.GetShape();
        if(output_info.GetElementType()!=ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT ||
           output_shape.size()!=3 || output_shape[0]!=1 || output_info.GetElementCount()>20'000'000)
            throw std::runtime_error("Unsupported YOLO detection output");
        options.format=resolve_yolo_format(output_shape,options.format);
        decode_shape=output_shape;
        if(session.GetOutputCount()==2) {
            // Ultralytics segment: [1,4+classes+masks,N] plus [1,masks,H,W].
            // Fetch only boxes; mask coefficients must never become class scores.
            const auto task=session.GetModelMetadata().LookupCustomMetadataMapAllocated("task",allocator);
            const auto prototype_type=session.GetOutputTypeInfo(1);
            const auto prototype_info=prototype_type.GetTensorTypeAndShapeInfo();
            const auto prototype_shape=prototype_info.GetShape();
            if(!task || std::string_view(task.get())!="segment" || options.format!=YoloFormat::v8 ||
               prototype_info.GetElementType()!=ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT ||
               prototype_shape.size()!=4 || prototype_shape[0]!=1 || prototype_shape[1]<=0 ||
               prototype_shape[2]<=0 || prototype_shape[3]<=0 ||
               prototype_shape[1]>=output_shape[1]-4)
                throw std::runtime_error("Unsupported YOLO segmentation output layout");
            decode_shape[1]-=prototype_shape[1];
        }
        decode_elements=static_cast<std::size_t>(decode_shape[1]*decode_shape[2]);
        const auto names=session.GetModelMetadata().LookupCustomMetadataMapAllocated("names",allocator);
        const auto channels=decode_shape[options.format==YoloFormat::v8?1:2];
        const auto classes=channels-(options.format==YoloFormat::v5?5:4);
        if(names && options.format!=YoloFormat::xyxy && classes>0 && classes<=10000) {
            // Ultralytics exports a Python dict literal. Only read index/name pairs.
            const std::string value(names.get());
            if(value.size()<=256000) {
                static const std::regex entry(R"rx((?:\{|,)\s{0,16}['"]?(\d{1,5})['"]?\s{0,16}:\s{0,16}['"]([^'"\r\n]{1,128})['"])rx");
                class_names.resize(static_cast<std::size_t>(classes));
                for(auto it=std::sregex_iterator(value.begin(),value.end(),entry);it!=std::sregex_iterator();++it) {
                    const auto key=(*it)[1].str();
                    int id{};
                    const auto result=std::from_chars(key.data(),key.data()+key.size(),id);
                    if(result.ec==std::errc{} && id<classes) class_names[id]=(*it)[2].str();
                }
            }
        }
        const auto ignored=session.GetModelMetadata().LookupCustomMetadataMapAllocated("nolimit.ignore_class",allocator);
        if(ignored) {
            const std::string_view value(ignored.get());
            int id=-1;
            const auto parsed=std::from_chars(value.data(),value.data()+value.size(),id);
            if(parsed.ec!=std::errc{} || parsed.ptr!=value.data()+value.size() || id<0 ||
               options.format==YoloFormat::xyxy || id>=classes)
                throw std::runtime_error("Invalid nolimit.ignore_class model metadata");
            options.ignored_class=id;
        }
        output_tensor=std::move(warmed[0]); // reused for subsequent Run calls
        // Validate layout before the live pipeline starts.
        Frame sample;sample.width=static_cast<std::uint32_t>(input_shape[3]);
        sample.height=static_cast<std::uint32_t>(input_shape[2]);
        DetectionBatch batch;
        decoder.decode({output_tensor.GetTensorData<float>(),decode_elements},decode_shape,options,
            letterbox(static_cast<int>(sample.width),static_cast<int>(sample.height),
                      static_cast<int>(sample.width),static_cast<int>(sample.height)),sample.width,sample.height,batch);
    }
    void detect(const Frame& frame,DetectionBatch& result) {
        const auto started=Clock::now();
        const Frame* source=&frame;std::uint32_t left=0,top=0;
        if(options.capture_size>0) {
            if(!frame.width || !frame.height || frame.bgra.size()/4/frame.width<frame.height)
                throw std::invalid_argument("Invalid source image for centered analysis");
            const auto side=std::min({static_cast<std::uint32_t>(options.capture_size),frame.width,frame.height});
            left=(frame.width-side)/2;top=(frame.height-side)/2;
            crop.width=side;crop.height=side;crop.bgra.resize(static_cast<std::size_t>(side)*side*4);
            for(std::uint32_t y=0;y<side;++y)std::memcpy(crop.bgra.data()+static_cast<std::size_t>(y)*side*4,
                frame.bgra.data()+(static_cast<std::size_t>(top+y)*frame.width+left)*4,static_cast<std::size_t>(side)*4);
            source=&crop;
        }
        const auto transform=resize_transform(static_cast<int>(source->width),static_cast<int>(source->height),
                                       static_cast<int>(input_shape[3]),static_cast<int>(input_shape[2]),stretch.load());
        preprocessor.prepare(*source,transform,input);
        const auto prepared=Clock::now();
        const char* inputs[]{input_name.c_str()},*outputs[]{output_name.c_str()};
        session.Run(run_options,inputs,&input_tensor,1,outputs,&output_tensor,1);
        const auto inferred=Clock::now();
        auto current=options;current.confidence=confidence.load();current.iou=iou.load();current.class_filter=class_filter.load();
        decoder.decode({output_tensor.GetTensorData<float>(),decode_elements},
                       decode_shape,current,transform,source->width,source->height,result);
        for(std::size_t i=0;i<result.count;++i){result.detections[i].bounds.x+=left;result.detections[i].bounds.y+=top;}
        result.preprocess_ms=milliseconds(prepared-started);result.run_ms=milliseconds(inferred-prepared);
        result.postprocess_ms=milliseconds(Clock::now()-inferred);
    }
    YoloOptions options;
    YoloDecoder decoder;
    YoloPreprocessor preprocessor;
    Frame crop;
    std::atomic<float> confidence,iou;
    std::atomic<int> class_filter;
    std::atomic<bool> stretch;
    Ort::Env environment{ORT_LOGGING_LEVEL_WARNING,"NoLimit.YOLO"};
    Ort::SessionOptions session_options;
    Ort::RunOptions run_options;
    std::size_t decode_elements{};
    Ort::Session session{nullptr};
    Ort::MemoryInfo memory{Ort::MemoryInfo::CreateCpu(OrtArenaAllocator,OrtMemTypeDefault)};
    std::vector<float> input;
    std::array<std::int64_t,4> input_shape{};
    std::vector<std::int64_t> output_shape,decode_shape;
    std::vector<std::string> class_names;
    std::string input_name,output_name;
    Ort::Value input_tensor{nullptr},output_tensor{nullptr};
};
YoloDetector::YoloDetector(const std::filesystem::path& path,YoloOptions options) : impl_(std::make_unique<Impl>(path,options)) {}
YoloDetector::~YoloDetector()=default;
ModelInfo YoloDetector::info() const {
    const auto& p=*impl_;const auto channels=p.decode_shape[p.options.format==YoloFormat::v8?1:2];
    return {static_cast<int>(p.input_shape[3]),static_cast<int>(p.input_shape[2]),
        p.options.format==YoloFormat::xyxy?0:static_cast<int>(channels)-(p.options.format==YoloFormat::v5?5:4),p.options.format,p.output_shape,p.class_names};
}
void YoloDetector::set_stretch(bool enabled) noexcept {impl_->stretch.store(enabled);}
void YoloDetector::set_filter(float confidence,float iou,int class_filter) noexcept {
    if(std::isfinite(confidence) && confidence>0 && confidence<=1)impl_->confidence.store(confidence);
    if(std::isfinite(iou) && iou>=0 && iou<=1)impl_->iou.store(iou);
    if(class_filter>=-1)impl_->class_filter.store(class_filter);
}
void YoloDetector::detect(const Frame& frame,DetectionBatch& result) { impl_->detect(frame,result); }
}
