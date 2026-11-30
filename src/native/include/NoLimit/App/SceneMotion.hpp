#pragma once
#include <NoLimit/Core/Types.hpp>
#include <memory>
namespace nolimit::app {
// Format/coordinate adapter around AimBuddy's original phase-correlation estimator.
class SceneMotion final {
  public:
    SceneMotion();
    ~SceneMotion();
    void measure(const Frame&, DetectionBatch&);

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace nolimit::app
