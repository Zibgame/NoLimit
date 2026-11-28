#pragma once
#include <NoLimit/Core/Types.hpp>
#include <NoLimit/Profiling/Metrics.hpp>
#include <NoLimit/Renderer/Renderer.hpp>
#include <NoLimit/Renderer/Window.hpp>
#include <string>
namespace nolimit::ui {
class Overlay final {
public:
    Overlay(renderer::Window&, renderer::Renderer&);
    ~Overlay();
    Overlay(const Overlay&) = delete;
    Overlay& operator=(const Overlay&) = delete;
    // Editor changes the first rectangle directly; renderer owns all drawing.
    bool draw(const profiling::Snapshot&, Rectangle& editable, std::uint64_t captured,
              std::uint64_t inferred, std::uint64_t dropped, bool eof, bool hardware,
              const std::string& ort_version, const std::string& source_label);
    void submit();
private:
    renderer::Window& window_;
    bool win32_ready_{}, dx11_ready_{};
};
}
