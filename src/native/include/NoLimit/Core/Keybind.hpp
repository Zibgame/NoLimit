#pragma once
#include <windows.h>
#include <array>
#include <charconv>
#include <string_view>
#include <utility>

namespace nolimit::input {
// Canonical names are shared with the web controller. Old saved names remain
// readable; unassigned bindings never match an input.
[[nodiscard]] inline int virtual_key(std::string_view key) noexcept {
    if(key.size()==4 && key.starts_with("Key") && key[3]>='A' && key[3]<='Z')return key[3];
    if(key.size()==6 && key.starts_with("Digit") && key[5]>='0' && key[5]<='9')return key[5];
    if(key.size()==1 && ((key[0]>='A'&&key[0]<='Z')||(key[0]>='0'&&key[0]<='9')))return key[0];
    if(key.size()==7 && key.starts_with("Numpad") && key[6]>='0' && key[6]<='9')return VK_NUMPAD0+key[6]-'0';
    if(key.starts_with("F")) {
        int number{};const auto result=std::from_chars(key.data()+1,key.data()+key.size(),number);
        if(result.ec==std::errc{} && result.ptr==key.data()+key.size() && number>=1 && number<=24)return VK_F1+number-1;
    }
    constexpr auto keys=std::to_array<std::pair<std::string_view,int>>({
        {"MouseLeft",VK_LBUTTON},{"MouseRight",VK_RBUTTON},{"MouseMiddle",VK_MBUTTON},
        {"MouseBack",VK_XBUTTON1},{"MouseForward",VK_XBUTTON2},
        {"Left",VK_LBUTTON},{"Right",VK_RBUTTON},{"Middle",VK_MBUTTON},
        {"XButton1",VK_XBUTTON1},{"XButton2",VK_XBUTTON2},
        {"ShiftLeft",VK_LSHIFT},{"ShiftRight",VK_RSHIFT},{"Shift",VK_SHIFT},
        {"ControlLeft",VK_LCONTROL},{"ControlRight",VK_RCONTROL},{"Ctrl",VK_CONTROL},
        {"AltLeft",VK_LMENU},{"AltRight",VK_RMENU},{"Alt",VK_MENU},{"LMenu",VK_LMENU},{"RMenu",VK_RMENU},
        {"MetaLeft",VK_LWIN},{"MetaRight",VK_RWIN},{"Win",VK_LWIN},
        {"Space",VK_SPACE},{"Enter",VK_RETURN},{"NumpadEnter",VK_RETURN},{"Tab",VK_TAB},
        {"Escape",VK_ESCAPE},{"Esc",VK_ESCAPE},{"Backspace",VK_BACK},{"Delete",VK_DELETE},
        {"Insert",VK_INSERT},{"Home",VK_HOME},{"End",VK_END},{"PageUp",VK_PRIOR},{"PageDown",VK_NEXT},
        {"ArrowLeft",VK_LEFT},{"ArrowRight",VK_RIGHT},{"ArrowUp",VK_UP},{"ArrowDown",VK_DOWN},
        {"CapsLock",VK_CAPITAL},{"Caps",VK_CAPITAL},{"NumLock",VK_NUMLOCK},{"ScrollLock",VK_SCROLL},
        {"Pause",VK_PAUSE},{"PrintScreen",VK_SNAPSHOT},{"ContextMenu",VK_APPS},
        {"NumpadAdd",VK_ADD},{"NumpadSubtract",VK_SUBTRACT},{"NumpadMultiply",VK_MULTIPLY},
        {"NumpadDivide",VK_DIVIDE},{"NumpadDecimal",VK_DECIMAL},
        {"Semicolon",VK_OEM_1},{"Equal",VK_OEM_PLUS},{"Comma",VK_OEM_COMMA},{"Minus",VK_OEM_MINUS},
        {"Period",VK_OEM_PERIOD},{"Slash",VK_OEM_2},{"Backquote",VK_OEM_3},
        {"BracketLeft",VK_OEM_4},{"Backslash",VK_OEM_5},{"BracketRight",VK_OEM_6},
        {"Quote",VK_OEM_7},{"IntlBackslash",VK_OEM_102}
    });
    for(const auto& [name,code]:keys)if(key==name)return code;
    return 0;
}
// Raw mouse edges complement asynchronous polling, especially for background overlays.
// This state is read and written only by the window/render thread.
inline std::array<bool,256> raw_down{};
inline std::array<ULONGLONG,256> raw_time{};
inline void mouse_edges(USHORT flags) noexcept {
    constexpr int codes[]{VK_LBUTTON,VK_RBUTTON,VK_MBUTTON,VK_XBUTTON1,VK_XBUTTON2};
    const auto now=GetTickCount64();
    for(int i=0;i<5;++i){const USHORT down=static_cast<USHORT>(1U<<(i*2)),up=static_cast<USHORT>(down<<1);
        if(flags&(down|up)){raw_down[codes[i]]=(flags&up)==0;raw_time[codes[i]]=now;}}
}
[[nodiscard]] inline bool is_down(std::string_view key) noexcept {
    const int code=virtual_key(key);
    if(!code)return false;
    if(raw_time[code] && GetTickCount64()-raw_time[code]<1000)return raw_down[code];
    return (GetAsyncKeyState(code)&0x8000)!=0;
}
// Lists contain up to four alternatives. A legacy single key is a one-item list.
template<class Predicate>
[[nodiscard]] inline bool any_binding(std::string_view keys, Predicate matches) noexcept {
    while(!keys.empty()) {
        const auto separator=keys.find('|');
        if(matches(keys.substr(0,separator)))return true;
        if(separator==std::string_view::npos)break;
        keys.remove_prefix(separator+1);
    }
    return false;
}
[[nodiscard]] inline bool binding_is_down(std::string_view keys,int excluded=0) noexcept {
    return any_binding(keys,[excluded](std::string_view key){return virtual_key(key)!=excluded && is_down(key);});
}
[[nodiscard]] inline bool valid_binding_list(std::string_view keys) noexcept {
    if(keys.empty())return true;
    if(keys.back()=='|')return false;
    std::array<bool,256> seen{};
    unsigned count=0;
    return !any_binding(keys,[&](std::string_view key){
        const int code=virtual_key(key);
        if(!code || seen[code] || ++count>4)return true;
        seen[code]=true;
        return false;
    });
}
inline constexpr std::array mouse_button_names{"MouseLeft","MouseRight","MouseMiddle","MouseBack","MouseForward"};
[[nodiscard]] inline bool binding_active(std::string_view primary,std::string_view secondary,
                                       bool primary_down,bool secondary_down) noexcept {
    return (virtual_key(primary)!=0 && primary_down)||(virtual_key(secondary)!=0 && secondary_down);
}
}
