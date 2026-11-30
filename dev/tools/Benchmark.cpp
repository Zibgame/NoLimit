#include <NoLimit/Capture/IFrameSource.hpp>
#include <NoLimit/Core/Windows.hpp>
#include <NoLimit/Inference/YoloDetector.hpp>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <numeric>

int wmain(int argc,wchar_t** argv) {
    using namespace nolimit;
    try {
        if(argc<5)throw std::runtime_error("Benchmark model image report format[v5/v8] [cpu] [iterations]");
        ComApartment com;
        auto source=capture::make_source(argv[2]);Frame frame;
        if(!source->read(frame))throw std::runtime_error("Image unavailable");
        inference::YoloOptions options;options.format=std::wstring(argv[4])==L"v5"?inference::YoloFormat::v5:inference::YoloFormat::v8;
        options.use_gpu=argc<6 || std::wstring(argv[5])!=L"cpu";options.confidence=.35F;
        if(argc>7)options.capture_size=std::stoi(argv[7]);
        if(argc>8)options.input_size=std::stoi(argv[8]);
        inference::YoloDetector detector(argv[1],options);DetectionBatch batch;
        for(int i=0;i<5;++i)detector.detect(frame,batch);
        const int iterations=argc>6?std::stoi(argv[6]):60;
        std::vector<double> times;times.reserve(iterations);double prep=0,run=0,post=0;
        for(int i=0;i<iterations;++i){auto start=Clock::now();detector.detect(frame,batch);times.push_back(milliseconds(Clock::now()-start));prep+=batch.preprocess_ms;run+=batch.run_ms;post+=batch.postprocess_ms;}
        std::sort(times.begin(),times.end());
        const auto percentile=[&](double p){return times[static_cast<std::size_t>((times.size()-1)*p)];};
        nlohmann::json report{{"model",std::filesystem::path(argv[1]).filename().string()},
            {"gpu",options.use_gpu},{"iterations",iterations},{"mean_ms",std::accumulate(times.begin(),times.end(),0.0)/times.size()},
            {"p50_ms",percentile(.50)},{"p95_ms",percentile(.95)},{"count",batch.count},{"best_score",batch.best_score}};
        report["preprocess_ms"]=prep/iterations;report["run_ms"]=run/iterations;report["postprocess_ms"]=post/iterations;
        report["boxes"]=nlohmann::json::array();
        for(std::size_t i=0;i<batch.count;++i){const auto& d=batch.detections[i];report["boxes"].push_back({{"class",d.class_id},{"score",d.confidence},{"xywh",{d.bounds.x,d.bounds.y,d.bounds.width,d.bounds.height}}});}
        std::ofstream output{std::filesystem::path(argv[3])};output<<report.dump(2);std::cout<<report.dump()<<'\n';
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
    return 0;
}
