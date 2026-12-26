#include <cmath>
#include <stdexcept>
#include <ZenGin/zGothicAPI.h>
#include "WorldView.hpp"

namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {
thread_local WorldView* active = nullptr;
}

void WorldView::render(zCMenu* title) {
    drawn = false;
    titleScene = title != nullptr;
    struct Restore {
        WorldView* previous;
        int hud;
        ~Restore() {
            active = previous;
            if (hud >= 0) ogame->SetShowPlayerStatus(hud);
        }
    } restore{active, hideHud ? ogame->GetShowPlayerStatus() : -1};
    active = this;
    if (hideHud) ogame->SetShowPlayerStatus(0);
    if (title) title->Render();
    else ogame->Render();
}

CameraOverride::CameraOverride(zCWorld& world, zCCamera& camera) {
    if (!active || !camera.connectedVob) return;
    if (active->titleScene) {
        // A mod can render its title through the game session or the native menu world.
        if (!(&world == zCMenu::world && &camera == zCMenu::camera) &&
            !(ogame && &world == ogame->GetGameWorld() && &camera == ogame->GetCamera())) return;
    } else {
        if (!ogame || &world != ogame->GetGameWorld() || camera.connectedVob != ogame->GetCameraVob()) return;
        active->drawn = true;
    }
    if (!active->pose || !screen) return;
    const auto& p = *active->pose;
    const float aspect = float(screen->nax(8192)) / screen->nay(8192);
    if (!std::isfinite(aspect) || aspect <= 0) return;
    active->drawn = true;
    camera_ = &camera;
    camera.GetFOV(horizontal_, vertical_);
    transform_ = camera.connectedVob->trafoObjToWorld;
    camera.connectedVob->SetPositionWorld(zVEC3(p[0],p[1],p[2]));
    camera.connectedVob->SetHeadingWorld(zVEC3(p[3],p[4],p[5]));
    constexpr float halfRadians = 3.14159265f / 360.f;
    camera.SetFOV(p[6], std::atan(std::tan(p[6] * halfRadians) / aspect) / halfRadians);
    camera.Activate();
}

CameraOverride::~CameraOverride() {
    if (!camera_) return;
    camera_->SetFOV(horizontal_,vertical_);
    camera_->connectedVob->SetTrafoObjToWorld(transform_);
    camera_->Activate();
}

} // namespace gothicTest::GT_VARIANT
