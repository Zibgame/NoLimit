#include <NoLimit/UI/Controls.hpp>
#include <algorithm>
#include <cmath>
namespace nolimit::ui {
Color color_at(const BoxAppearance& style,double seconds) noexcept {
    if(!style.rainbow)return style.color;
    const double hue=seconds*style.speed-std::floor(seconds*style.speed);
    const float position=static_cast<float>(hue*6);
    const int sector=static_cast<int>(position);
    const float fraction=position-sector;
    const float alpha=style.color.a;
    switch(sector%6) {
    case 0:return {1,fraction,0,alpha};
    case 1:return {1-fraction,1,0,alpha};
    case 2:return {0,1,fraction,alpha};
    case 3:return {0,1-fraction,1,alpha};
    case 4:return {fraction,0,1,alpha};
    default:return {1,0,1-fraction,alpha};
    }
}
}
