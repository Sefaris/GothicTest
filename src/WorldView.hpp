#pragma once
#include "Engine.hpp"
#include "Protocol.hpp"
#include <optional>
#include <ZenGin/zGothicAPI.h>

namespace GT_API { class zCCamera; class zCWorld; }
namespace gothicTest::GT_VARIANT {

// Each render borrows the live camera for the duration of zCWorld::Render.
// No engine objects are kept across frames, menu changes or loads.
class WorldView {
public:
    std::optional<CameraPose> pose;
    bool hideHud = false;
    bool drawn = false;
    void render(GT_API::zCMenu* title = nullptr);
    bool titleScene = false;
};

class CameraOverride {
public:
    CameraOverride(GT_API::zCWorld& world, GT_API::zCCamera& camera);
    ~CameraOverride();
    CameraOverride(const CameraOverride&) = delete;
    CameraOverride& operator=(const CameraOverride&) = delete;
private:
    GT_API::zCCamera* camera_ = nullptr;
    GT_API::zMAT4 transform_;
    float horizontal_ = 0, vertical_ = 0;
};

} // namespace gothicTest::GT_VARIANT
