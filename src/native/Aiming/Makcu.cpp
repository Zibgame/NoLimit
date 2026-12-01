#include <NoLimit/Aiming/Makcu.hpp>
#include <initguid.h>
#include <devguid.h>
#include <setupapi.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cwchar>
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
        std::array<wchar_t, 512> label{}, hardware{};
        std::array<wchar_t, 64> port{};
        SetupDiGetDeviceRegistryPropertyW(devices.value, &device, SPDRP_FRIENDLYNAME, nullptr,
                                          reinterpret_cast<BYTE*>(label.data()), sizeof(label),
                                          nullptr);
        SetupDiGetDeviceRegistryPropertyW(devices.value, &device, SPDRP_HARDWAREID, nullptr,
                                          reinterpret_cast<BYTE*>(hardware.data()),
                                          sizeof(hardware), nullptr);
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
        result.push_back({name, utf8(label.data()), candidate});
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
    if (requested_port.empty())
        requested_port = "COM3";
    const auto ports = serial_ports();
    if (!requested_port.empty() && std::none_of(ports.begin(), ports.end(), [&](const auto& p) {
            return p.name == requested_port;
        }))
        throw std::invalid_argument("Port serie absent. Actualisez la liste des ports.");
    std::unique_lock lock(mutex_, std::try_to_lock);
    if (!lock.owns_lock())
        throw std::runtime_error("Une operation MAKCU est deja en cours.");
    if (!connected_ || (!requested_port.empty() && port_ != requested_port)) {
        bool found = false;
        DWORD connection_error{};
        for (const auto& port : ports) {
            if (requested_port.empty() ? !port.makcu_candidate : port.name != requested_port)
                continue;
            for (const unsigned baud : {4000000U, 115200U}) {
                SetLastError(ERROR_SUCCESS);
                if (probe_locked(port, baud)) {
                    found = true;
                    break;
                }
                const auto error = GetLastError();
                if (error == ERROR_ACCESS_DENIED || error == ERROR_SHARING_VIOLATION)
                    connection_error = error;
            }
            if (found)
                break;
        }
        if (!found && connection_error)
            throw std::runtime_error("Port MAKCU occupe ou inaccessible (Windows " +
                                     std::to_string(connection_error) +
                                     "). Deconnectez l'outil web MAKCU ou fermez l'application qui "
                                     "utilise son port COM, puis retestez.");
        if (!found)
            throw std::runtime_error(
                "MAKCU non detecte. Branchez son port USB de commande et choisissez son port COM "
                "si necessaire. Verifiez qu'aucune autre application ne l'utilise.");
    }
    return {true,port_,baud_,0};
}
MakcuStatus Makcu::test_three_moves(std::string_view requested_port) {
    connect(requested_port);
    std::unique_lock lock(mutex_,std::try_to_lock);
    if(!lock.owns_lock() || !connected_)throw std::runtime_error("Connexion MAKCU indisponible.");
    constexpr std::array<std::string_view, 3> moves{"km.move(60,0)\r\n", "km.move(-30,40)\r\n",
                                                    "km.move(-30,-40)\r\n"};
    for (std::size_t i = 0; i < moves.size(); ++i) {
        if (!write_locked(moves[i]))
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
    std::array<char, 80> command{};
    const int size = std::snprintf(command.data(), command.size(), "km.move(%d,%d)\r\n", dx, dy);
    return size > 0 && static_cast<std::size_t>(size) < command.size() &&
           write_locked({command.data(), static_cast<std::size_t>(size)});
}
bool Makcu::move_now(int dx, int dy) noexcept {
    if (!connected_)
        return false;
    std::unique_lock lock(mutex_, std::try_to_lock);
    if (!lock.owns_lock())
        return false;
    std::array<char, 80> command{};
    const int size = std::snprintf(command.data(), command.size(), "km.move_now(%d,%d)\r\n", dx, dy);
    return size > 0 && static_cast<std::size_t>(size) < command.size() &&
           write_locked({command.data(), static_cast<std::size_t>(size)});
}
bool Makcu::button(unsigned button, bool down) noexcept {
    constexpr std::array<const char*, 5> names{"left", "right", "middle", "side1", "side2"};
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
