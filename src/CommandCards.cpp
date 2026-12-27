#include "CommandCards.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {
class CardView final : public zCView {
public:
    CardView(int badge, float opacity) : zCView(0,0,8191,8191), badge_(badge), opacity_(opacity) {}
    void Blit() override {
        zCView::Blit();
        if (!zrenderer) return;
        const auto color = [&](int r, int g, int b) {
            return zCOLOR(static_cast<unsigned char>(r*opacity_), static_cast<unsigned char>(g*opacity_),
                static_cast<unsigned char>(b*opacity_), static_cast<unsigned char>(255*opacity_));
        };
        // Native screen coordinates keep the accent and divider one pixel sharp.
        for (int i = 0; i < 3; ++i)
            zrenderer->DrawLine(float(pposx + i), float(pposy + 1), float(pposx + i),
                float(pposy + psizey - 2), color(219,165,73));
        zrenderer->DrawLine(float(pposx + badge_), float(pposy + psizey/4), float(pposx + badge_),
            float(pposy + 3*psizey/4), color(122,103,71));
    }
private:
    int badge_;
    float opacity_;
};
}
void CommandCards::push(const std::string& label) {
    if (cards_.size() == 4) cards_.pop_front();
    cards_.push_back({label, ++counter_, Clock::now()});
}

std::vector<std::unique_ptr<zCView>> CommandCards::views() {
    std::vector<std::unique_ptr<zCView>> items;
    if (cards_.empty() || !screen || !screen->GetFont()) return items;
    const auto now = Clock::now();
    const auto age = [&](const Card& c) { return std::chrono::duration<float>(now - c.start).count(); };
    while (!cards_.empty() && age(cards_.front()) >= 3.2f) cards_.pop_front();
    auto* font = screen->GetFont();
    const int h = font->GetFontY();
    if (h < 1 || screen->psizex < 200) return items;
    const int pad = (std::max)(6, h * 2 / 3);
    const int inset = (std::max)(h, screen->psizex / 40);
    const int badge = font->GetFontX(zSTRING("00")) + pad * 2;
    const int limit = screen->psizex * 46 / 100 - badge - 3 * pad;
    int y = screen->psizey * 17 / 100;
    for (const auto& c : cards_) {
        const float t = age(c);
        float k = (std::min)({1.f, t / .14f, (3.2f - t) / .4f});
        k = k * k * (3.f - 2.f * k);
        const auto opacity = static_cast<unsigned char>(255 * k);
        if (!opacity) continue;
        auto label = c.label;
        const auto width = [&](const std::string& s) { return font->GetFontX(zSTRING(s.c_str())); };
        if (width(label) > limit) {
            while (label.size() > 4 && width(label + "...") > limit) label.pop_back();
            label += "...";
        }
        const int x = inset - int(h * (1.f - k));
        const int w = (std::max)(h * 10, badge + 2 * pad + width(label));
        auto panel = std::make_unique<CardView>(badge, k);
        // InsertItem(..., TRUE) appends via childs.last. The engine can keep
        // both health bars after that node, so a forced append cuts them off.
        screen->InsertItem(panel.get());
        panel->SetPos(screen->anx(x), screen->any(y));
        panel->SetSize(screen->anx(w), screen->any(h + 2 * pad));
        panel->SetFont(font);
        panel->InsertBack(zSTRING("DLG_CHOICE.TGA"));
        panel->SetAlphaBlendFunc(zRND_ALPHA_FUNC_BLEND);
        panel->SetTransparency(int(253 * k));
        char number[8]{};
        std::snprintf(number, sizeof(number), "%02u", c.number % 100);
        zCOLOR gold(250,198,103,opacity), ivory(255,244,217,opacity);
        panel->CreateText(panel->anx(pad), panel->any(pad), zSTRING(number), 0, gold, FALSE, TRUE);
        panel->CreateText(panel->anx(badge + pad), panel->any(pad), zSTRING(label.c_str()), 0, ivory, FALSE, TRUE);
        items.push_back(std::move(panel));
        y += int((h + 2 * pad + 4) * (t > 2.8f ? k : 1.f));
    }
    return items;
}
}
