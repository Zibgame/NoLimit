#include <NoLimit/Inference/YoloDetector.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <immintrin.h>

namespace nolimit::inference {
YoloFormat resolve_yolo_format(std::span<const std::int64_t> shape,YoloFormat requested) {
    if(shape.size()!=3 || shape[0]!=1 || shape[1]<=0 || shape[2]<=0)throw std::runtime_error("Invalid YOLO output shape");
    if(shape[1]>=5 && shape[1]<=1024 && shape[2]>shape[1])return YoloFormat::v8;
    if(shape[2]>=6 && shape[2]<=1024 && shape[1]>shape[2]) {
        if(shape[2]==6 && requested==YoloFormat::xyxy)return requested;
        return YoloFormat::v5;
    }
    throw std::runtime_error("Ambiguous or unsupported YOLO output layout");
}
void YoloPreprocessor::prepare(const Frame& frame,const Letterbox& t,std::span<float> out) {
    const auto plane=static_cast<std::size_t>(t.width)*t.height;
    if(out.size()!=plane*3 || !frame.width || !frame.height || frame.bgra.size()!=static_cast<std::size_t>(frame.width)*frame.height*4)
        throw std::invalid_argument("Invalid YOLO input buffer");
    const bool changed=source_width_!=frame.width || source_height_!=frame.height ||
        transform_.width!=t.width || transform_.height!=t.height || transform_.resized_width!=t.resized_width || transform_.resized_height!=t.resized_height;
    if(changed) {
        source_width_=frame.width;source_height_=frame.height;transform_=t;
        x_.resize(t.resized_width);y_.resize(t.resized_height);
        for(int x=0;x<t.resized_width;++x){const float p=std::clamp((x+.5F)/t.scale_x-.5F,0.0F,static_cast<float>(frame.width-1));const auto a=static_cast<std::size_t>(p);x_[x]={a*4,std::min(a+1,static_cast<std::size_t>(frame.width-1))*4,p-a};}
        for(int y=0;y<t.resized_height;++y){const float p=std::clamp((y+.5F)/t.scale_y-.5F,0.0F,static_cast<float>(frame.height-1));const auto a=static_cast<std::size_t>(p);y_[y]={a*frame.width*4,std::min(a+1,static_cast<std::size_t>(frame.height-1))*frame.width*4,p-a};}
    }
    // Padding remains untouched by the conversion; no per-frame coordinate divisions.
    std::fill(out.begin(),out.end(),114.0F/255.0F);
    const auto scale=_mm_set1_ps(1.0F/255.0F),one=_mm_set1_ps(1.0F);
    for(int y=0;y<t.resized_height;++y) {
        const auto& sy=y_[y];const auto* top=frame.bgra.data()+sy.a;const auto* bottom=frame.bgra.data()+sy.b;
        const auto fy=_mm_set1_ps(sy.weight);
        for(int channel=0;channel<3;++channel) {
            auto* dst=out.data()+channel*plane+static_cast<std::size_t>(y+t.top)*t.width+t.left;const auto c=2-channel;int x=0;
            for(;x+3<t.resized_width;x+=4) {
                const auto& a=x_[x];const auto& b=x_[x+1];const auto& d=x_[x+2];const auto& e=x_[x+3];
                const auto w=_mm_set_ps(e.weight,d.weight,b.weight,a.weight);
                const auto gather=[&](const std::uint8_t* row,bool right){return _mm_set_ps(row[(right?e.b:e.a)+c],row[(right?d.b:d.a)+c],row[(right?b.b:b.a)+c],row[(right?a.b:a.a)+c]);};
                const auto lo=_mm_add_ps(_mm_mul_ps(gather(top,false),_mm_sub_ps(one,w)),_mm_mul_ps(gather(top,true),w));
                const auto hi=_mm_add_ps(_mm_mul_ps(gather(bottom,false),_mm_sub_ps(one,w)),_mm_mul_ps(gather(bottom,true),w));
                _mm_storeu_ps(dst+x,_mm_mul_ps(_mm_add_ps(_mm_mul_ps(lo,_mm_sub_ps(one,fy)),_mm_mul_ps(hi,fy)),scale));
            }
            for(;x<t.resized_width;++x){const auto& sx=x_[x];const float lo=top[sx.a+c]*(1-sx.weight)+top[sx.b+c]*sx.weight;const float hi=bottom[sx.a+c]*(1-sx.weight)+bottom[sx.b+c]*sx.weight;dst[x]=(lo*(1-sy.weight)+hi*sy.weight)/255.0F;}
        }
    }
}
Letterbox letterbox(int sw,int sh,int width,int height) {
    if(sw<=0 || sh<=0 || width<=0 || height<=0 || width>4096 || height>4096)
        throw std::invalid_argument("Invalid letterbox dimensions");
    const float scale=std::min(static_cast<float>(width)/sw,static_cast<float>(height)/sh);
    const int rw=std::clamp(static_cast<int>(std::round(sw*scale)),1,width);
    const int rh=std::clamp(static_cast<int>(std::round(sh*scale)),1,height);
    return {width,height,rw,rh,(width-rw)/2,(height-rh)/2,static_cast<float>(rw)/sw,static_cast<float>(rh)/sh};
}
Letterbox resize_transform(int sw,int sh,int width,int height,bool stretch) {
    auto result=letterbox(sw,sh,width,height);
    if(stretch)result={width,height,width,height,0,0,static_cast<float>(width)/sw,static_cast<float>(height)/sh};
    return result;
}
void prepare_yolo_input(const Frame& frame,const Letterbox& t,const std::span<float> out) {
    const auto plane=static_cast<std::size_t>(t.width)*t.height;
    if(out.size()!=plane*3 || !frame.width || !frame.height ||
       frame.bgra.size()!=static_cast<std::size_t>(frame.width)*frame.height*4)
        throw std::invalid_argument("Invalid YOLO input buffer");
    std::fill(out.begin(),out.end(),114.0F/255.0F);
    for(int y=0;y<t.resized_height;++y) {
        const float sy=std::clamp((y+.5F)/t.scale_y-.5F,0.0F,static_cast<float>(frame.height-1));
        const int y0=static_cast<int>(sy),y1=std::min(y0+1,static_cast<int>(frame.height)-1);
        const float fy=sy-y0;
        for(int x=0;x<t.resized_width;++x) {
            const float sx=std::clamp((x+.5F)/t.scale_x-.5F,0.0F,static_cast<float>(frame.width-1));
            const int x0=static_cast<int>(sx),x1=std::min(x0+1,static_cast<int>(frame.width)-1);
            const float fx=sx-x0;
            const auto a=(static_cast<std::size_t>(y0)*frame.width+x0)*4;
            const auto b=(static_cast<std::size_t>(y0)*frame.width+x1)*4;
            const auto c=(static_cast<std::size_t>(y1)*frame.width+x0)*4;
            const auto d=(static_cast<std::size_t>(y1)*frame.width+x1)*4;
            const auto destination=static_cast<std::size_t>(y+t.top)*t.width+x+t.left;
            for(std::size_t channel=0;channel<3;++channel) {
                const std::size_t component=2-channel; // BGRA -> RGB
                const float top=frame.bgra[a+component]*(1-fx)+frame.bgra[b+component]*fx;
                const float bottom=frame.bgra[c+component]*(1-fx)+frame.bgra[d+component]*fx;
                out[channel*plane+destination]=(top*(1-fy)+bottom*fy)/255.0F;
            }
        }
    }
}
YoloDecoder::YoloDecoder(std::size_t capacity) : capacity_(capacity) { candidates_.reserve(capacity); }
void YoloDecoder::decode(std::span<const float> data,std::span<const std::int64_t> shape,
    const YoloOptions& options,const Letterbox& t,std::uint32_t sw,std::uint32_t sh,DetectionBatch& result) {
    result.count=0;result.candidates=0;result.best_score=0;candidates_.clear();
    if(shape.size()!=3 || shape[0]!=1 || shape[1]<=0 || shape[2]<=0 ||
       static_cast<std::uint64_t>(shape[1])*shape[2]!=data.size())
        throw std::runtime_error("YOLO output must be a float32 rank-3 tensor with batch 1");
    const bool channels_first=options.format==YoloFormat::v8;
    const auto rows=static_cast<std::size_t>(shape[channels_first?2:1]);
    const auto channels=static_cast<std::size_t>(shape[channels_first?1:2]);
    const auto score_start=options.format==YoloFormat::v5 ? 5U : 4U;
    if(rows>capacity_ || channels>1024 || (options.format==YoloFormat::xyxy ? channels!=6 : channels<=score_start))
        throw std::runtime_error("YOLO output shape does not match the selected format");
    const auto value=[&](std::size_t row,std::size_t column) {
        return channels_first?data[column*rows+row]:data[row*channels+column];
    };
    for(std::size_t row=0;row<rows;++row) {
        float confidence{};int class_id{};
        if(options.format==YoloFormat::xyxy) {
            confidence=value(row,4);
            const float raw_class=value(row,5);
            if(!std::isfinite(raw_class) || raw_class<0 || raw_class>100000 ||
               raw_class!=std::floor(raw_class)) continue;
            class_id=static_cast<int>(raw_class);
        } else {
            const float objectness=options.format==YoloFormat::v5?value(row,4):1.0F;
            if(!std::isfinite(objectness) || objectness<=0 || objectness>1) continue;
            float best=0;
            for(std::size_t c=score_start;c<channels;++c) {
                const float score=value(row,c);
                if(std::isfinite(score) && score>=0 && score<=1 && score>best) {
                    best=score;class_id=static_cast<int>(c-score_start);
                }
            }
            confidence=objectness*best;
        }
        if(!std::isfinite(confidence) || confidence<0 || confidence>1 ||
           class_id==options.ignored_class ||
           (options.class_filter>=0 && class_id!=options.class_filter)) continue;
        result.best_score=std::max(result.best_score,confidence);
        if(confidence<options.confidence)continue;
        float x1=value(row,0),y1=value(row,1),x2=value(row,2),y2=value(row,3);
        if(!std::isfinite(x1) || !std::isfinite(y1) || !std::isfinite(x2) || !std::isfinite(y2)) continue;
        if(options.format!=YoloFormat::xyxy) {
            if(x2<=0 || y2<=0) continue;
            const float cx=x1,cy=y1,w=x2,h=y2;
            x1=cx-w*.5F;y1=cy-h*.5F;x2=cx+w*.5F;y2=cy+h*.5F;
        }
        x1=std::clamp((x1-t.left)/t.scale_x,0.0F,static_cast<float>(sw));
        y1=std::clamp((y1-t.top)/t.scale_y,0.0F,static_cast<float>(sh));
        x2=std::clamp((x2-t.left)/t.scale_x,0.0F,static_cast<float>(sw));
        y2=std::clamp((y2-t.top)/t.scale_y,0.0F,static_cast<float>(sh));
        if(x2<=x1 || y2<=y1) continue;
        candidates_.push_back({{x1,y1,x2-x1,y2-y1},confidence,class_id});
    }
    result.candidates=candidates_.size();
    std::sort(candidates_.begin(),candidates_.end(),[](const Detection& a,const Detection& b) {return a.confidence>b.confidence;});
    for(const auto& candidate:candidates_) {
        bool suppressed=false;
        for(std::size_t i=0;i<result.count;++i) {
            const auto& accepted=result.detections[i];
            if(accepted.class_id!=candidate.class_id) continue;
            const auto& a=candidate.bounds;const auto& b=accepted.bounds;
            const float w=std::max(0.0F,std::min(a.x+a.width,b.x+b.width)-std::max(a.x,b.x));
            const float h=std::max(0.0F,std::min(a.y+a.height,b.y+b.height)-std::max(a.y,b.y));
            const float intersection=w*h;
            const float sum=a.width*a.height+b.width*b.height-intersection;
            if(sum>0 && intersection/sum>options.iou) {suppressed=true;break;}
        }
        if(!suppressed) {
            result.detections[result.count++]=candidate;
            if(result.count==max_detections) break;
        }
    }
}
}
