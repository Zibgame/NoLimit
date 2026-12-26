#include <NoLimit/Aiming/Makcu.hpp>
#include <initguid.h>
#include <devguid.h>
#include <setupapi.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cwchar>
#include <iterator>
#include <thread>

namespace nolimit::mouse {
namespace {
struct DeviceList {
    HDEVINFO value{SetupDiGetClassDevsW(&GUID_DEVCLASS_PORTS, nullptr, nullptr, DIGCF_PRESENT)};
    ~DeviceList() {
        if (value != INVALID_HANDLE_VALUE)
            SetupDiDestroyDeviceInfoList(value);
    }
};
std::string utf8(const wchar_t* text) {
    const int size = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1)
        return {};
    std::string value(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text, -1, value.data(), size, nullptr, nullptr);
    value.pop_back();
    return value;
}
} // namespace
std::vector<SerialPort> serial_ports() {
    DeviceList devices;
    std::vector<SerialPort> result;
    if (devices.value == INVALID_HANDLE_VALUE)
        return result;
    for (DWORD index = 0;; ++index) {
        SP_DEVINFO_DATA device{};
        device.cbSize = sizeof(device);
        if (!SetupDiEnumDeviceInfo(devices.value, index, &device))
            break;
        std::array<wchar_t, 512> label{}, hardware{}, manufacturer{};
        std::array<wchar_t, 64> port{};
        SetupDiGetDeviceRegistryPropertyW(devices.value, &device, SPDRP_FRIENDLYNAME, nullptr,
                                          reinterpret_cast<BYTE*>(label.data()), sizeof(label),
                                          nullptr);
        SetupDiGetDeviceRegistryPropertyW(devices.value, &device, SPDRP_HARDWAREID, nullptr,
                                          reinterpret_cast<BYTE*>(hardware.data()),
                                          sizeof(hardware), nullptr);
        SetupDiGetDeviceRegistryPropertyW(devices.value, &device, SPDRP_MFG, nullptr,
                                          reinterpret_cast<BYTE*>(manufacturer.data()),
                                          sizeof(manufacturer), nullptr);
        const HKEY key = SetupDiOpenDevRegKey(devices.value, &device, DICS_FLAG_GLOBAL, 0,
                                              DIREG_DEV, KEY_QUERY_VALUE);
        if (key == INVALID_HANDLE_VALUE)
            continue;
        DWORD bytes = sizeof(port);
        const auto error = RegQueryValueExW(key, L"PortName", nullptr, nullptr,
                                            reinterpret_cast<BYTE*>(port.data()), &bytes);
        RegCloseKey(key);
        const auto name = utf8(port.data());
        if (error != ERROR_SUCCESS || !name.starts_with("COM") || name.size() < 4 ||
            !std::all_of(name.begin() + 3, name.end(), [](char c) { return c >= '0' && c <= '9'; }))
            continue;
        const bool candidate = std::wcsstr(hardware.data(), L"VID_1A86&PID_55D3") != nullptr;
        // The Toolkit's virtual serial driver identifies itself separately from WCH.
        const bool toolkit_forwarding = _wcsicmp(manufacturer.data(), L"MAKCU") == 0;
        result.push_back({name, utf8(label.data()), candidate, toolkit_forwarding});
    }
    return result;
}
Makcu& makcu_device() {
    static Makcu device;
    return device;
}
MakcuStatus Makcu::status() const {
    std::scoped_lock lock(mutex_);
    return {connected_.load(), port_, baud_, 0};
}
void Makcu::close_locked() noexcept {
    connected_ = false;
    handle_.reset(nullptr);
    baud_ = 0;
}
bool Makcu::write_locked(std::string_view command) noexcept {
    if (!handle_.get() || handle_.get() == INVALID_HANDLE_VALUE)
        return false;
    DWORD written{};
    if (!WriteFile(handle_.get(), command.data(), static_cast<DWORD>(command.size()), &written,
                   nullptr) ||
        written != command.size()) {
        close_locked();
        return false;
    }
    return true;
}
bool Makcu::probe_locked(const SerialPort& port, unsigned baud) {
    close_locked();
    const std::string path = "\\\\.\\" + port.name;
    handle_.reset(CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                              0, nullptr));
    if (handle_.get() == INVALID_HANDLE_VALUE)
        return false;
    DCB settings{};
    settings.DCBlength = sizeof(settings);
    if (!GetCommState(handle_.get(), &settings)) {
        close_locked();
        return false;
    }
    settings.BaudRate = baud;
    settings.ByteSize = 8;
    settings.Parity = NOPARITY;
    settings.StopBits = ONESTOPBIT;
    settings.fBinary = TRUE;
    settings.fParity = FALSE;
    settings.fOutxCtsFlow = FALSE;
    settings.fOutxDsrFlow = FALSE;
    settings.fDtrControl = DTR_CONTROL_DISABLE;
    settings.fRtsControl = RTS_CONTROL_DISABLE;
    settings.fDsrSensitivity = FALSE;
    settings.fOutX = FALSE;
    settings.fInX = FALSE;
    settings.fAbortOnError = FALSE;
    COMMTIMEOUTS timeout{};
    timeout.ReadIntervalTimeout = MAXDWORD;
    timeout.ReadTotalTimeoutConstant = 25;
    timeout.WriteTotalTimeoutConstant = 20;
    if (!SetCommState(handle_.get(), &settings) || !SetCommTimeouts(handle_.get(), &timeout)) {
        close_locked();
        return false;
    }
    SetupComm(handle_.get(), 8192, 8192);
    PurgeComm(handle_.get(), PURGE_RXCLEAR | PURGE_TXCLEAR);
    if (!write_locked("km.version()\r\n"))
        return false;
    std::string reply;
    reply.reserve(1024);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(400);
    while (std::chrono::steady_clock::now() < deadline && reply.size() < 2048) {
        std::array<char, 256> bytes{};
        DWORD count{};
        if (!ReadFile(handle_.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &count,
                      nullptr))
            break;
        reply.append(bytes.data(), count);
        if (reply.find("km.MAKCU") != std::string::npos) {
            if (!write_locked("km.echo(0)\r\n"))
                return false;
            port_ = port.name;
            baud_ = baud;
            connected_ = true;
            return true;
        }
    }
    close_locked();
    return false;
}
MakcuStatus Makcu::connect(std::string_view requested_port) {
    const bool automatic = requested_port.empty() || requested_port == "Auto";
    const auto ports = serial_ports();
    std::unique_lock lock(mutex_, std::try_to_lock);
    if (!lock.owns_lock())
        throw std::runtime_error("Another MAKCU operation is in progress.");
    const auto matches = [&](const SerialPort& port) {
        return automatic ? port.toolkit_forwarding : port.name == requested_port;
    };
    const auto selected = std::find_if(ports.begin(), ports.end(), matches);
    if (selected == ports.end()) {
        close_locked();
        throw std::runtime_error(automatic ? "No MAKCU Toolkit virtual port found." : "Selected serial port is absent.");
    }
    if (automatic && std::find_if(std::next(selected), ports.end(), matches) != ports.end()) {
        close_locked();
        throw std::runtime_error("Multiple MAKCU virtual ports found. Select one manually.");
    }
    if (connected_ && port_ == selected->name)
        return {true, port_, baud_, 0};

    DWORD connection_error{};
    for (const unsigned baud : {4000000U, 115200U}) {
        SetLastError(ERROR_SUCCESS);
        if (probe_locked(*selected, baud))
            return {true, port_, baud_, 0};
        const auto error = GetLastError();
        if (error == ERROR_ACCESS_DENIED || error == ERROR_SHARING_VIOLATION)
            connection_error = error;
    }
    if (connection_error)
        throw std::runtime_error("Selected MAKCU port is busy or inaccessible (Windows " +
                                 std::to_string(connection_error) + ").");
    throw std::runtime_error("Selected serial port did not identify itself as MAKCU.");
}
MakcuStatus Makcu::test_three_moves(std::string_view requested_port) {
    connect(requested_port);
    std::unique_lock lock(mutex_,std::try_to_lock);
    if(!lock.owns_lock() || !connected_)throw std::runtime_error("Connexion MAKCU indisponible.");
    constexpr std::array moves{std::pair{60,0},std::pair{-30,40},std::pair{-30,-40}};
    for (std::size_t i = 0; i < moves.size(); ++i) {
        if (!move_locked(moves[i].first,moves[i].second))
            throw std::runtime_error("Connexion MAKCU perdue pendant le test.");
        if (i + 1 < moves.size())
            std::this_thread::sleep_for(std::chrono::milliseconds(180));
    }
    return {true, port_, baud_, 3};
}
bool Makcu::move(int dx, int dy) noexcept {
    if (!connected_)
        return false;
    std::unique_lock lock(mutex_, std::try_to_lock);
    if (!lock.owns_lock())
        return false;
    return move_locked(dx,dy);
}
bool Makcu::move_locked(int dx, int dy) noexcept {
    std::array<char, 80> command{};
    const int size = std::snprintf(command.data(), command.size(), "km.move(%d,%d)\r\n", dx, dy);
    return size > 0 && static_cast<std::size_t>(size) < command.size() &&
           write_locked({command.data(), static_cast<std::size_t>(size)});
}
bool Makcu::button(unsigned button, bool down) noexcept {
    constexpr std::array<const char*, 5> names{"left", "right", "middle", "ms1", "ms2"};
    if (button >= names.size() || !connected_)
        return false;
    std::unique_lock lock(mutex_, std::try_to_lock);
    if (!lock.owns_lock())
        return false;
    std::array<char, 48> command{};
    const int size =
        std::snprintf(command.data(), command.size(), "km.%s(%d)\r\n", names[button], down ? 1 : 0);
    return size > 0 && write_locked({command.data(), static_cast<std::size_t>(size)});
}
bool Makcu::wheel(int steps, bool horizontal) noexcept {
    if (!connected_)
        return false;
    std::unique_lock lock(mutex_, std::try_to_lock);
    if (!lock.owns_lock())
        return false;
    std::array<char, 48> command{};
    const int size = std::snprintf(command.data(), command.size(), "km.%s(%d)\r\n",
                                   horizontal ? "pan" : "wheel", steps);
    return size > 0 && write_locked({command.data(), static_cast<std::size_t>(size)});
}
} // namespace nolimit::mouse
