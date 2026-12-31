#include "CommandCards.hpp"
#include "Input.hpp"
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
    queue_.push(label, CardQueue::Clock::now());
}

void CommandCards::update(Label label) {
    if (!label.text.empty()) {
        const auto wide = decodeText(label.text);
        const auto code = gameCodePage();
        const auto page = code == CP_ACP ? GetACP() : code;
        BOOL lossy = FALSE;
        char bytes[128]{};
        const int n = WideCharToMultiByte(page, page == CP_UTF8 ? 0 : WC_NO_BEST_FIT_CHARS,
            wide.data(), int(wide.size()), bytes, sizeof bytes, nullptr, page == CP_UTF8 ? nullptr : &lossy);
        if (!n || lossy) throw std::invalid_argument("Overlay text unavailable in the game code page");
        label.text.assign(bytes, n);
    }
    labels_.update(std::move(label), Labels::Clock::now());
}

std::vector<std::unique_ptr<zCView>> CommandCards::views() {
    std::vector<std::unique_ptr<zCView>> items;
    const auto now = CardQueue::Clock::now();
    const auto& cards = queue_.visible(now);
    const auto& labels = labels_.visible(now);
    if ((cards.empty() && labels.empty()) || !screen || !screen->GetFont()) return items;
    const auto age = [&](const CardQueue::Card& c) { return std::chrono::duration<float>(now - c.start).count(); };
    auto* font = screen->GetFont();
    const int h = font->GetFontY();
    if (h < 1 || screen->psizex < 200) return items;
    const int pad = (std::max)(6, h * 2 / 3);
    const int inset = (std::max)(h, screen->psizex / 40);
    const int badge = font->GetFontX(zSTRING("00")) + pad * 2;
    const int limit = screen->psizex * 46 / 100 - badge - 3 * pad;
    int y = screen->psizey * 17 / 100;
    for (const auto& c : cards) {
        const float t = c.navigation ? (std::min)(age(c), 1.f) : age(c);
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
    // Keep labels clear of the command stack. Each lives for this render only.
    const int margin = 6;
    const int maxY = screen->psizey - h - 2*margin;
    std::vector<RECT> occupied;
    if (!items.empty()) occupied.push_back({0, screen->psizey*17/100, screen->psizex/2, y + pad});
    for (const auto& entry : labels) {
        const auto& label = entry.value;
        const zSTRING value(label.text.c_str());
        const int width = font->GetFontX(value);
        const int maxX = screen->psizex - width - 2*margin;
        if (width <= 0 || maxX < 0 || maxY < 0) continue;
        const int left = margin + label.x * maxX / 100;
        const int top = margin + label.y * maxY / 100;
        for (int i = 0; i <= 18; ++i) {
            const int row = top + (i % 2 ? (i + 1)/2 : -i/2) * (h + 3);
            if (row < margin || row > margin + maxY) continue;
            RECT box{left, row, left + width, row + h};
            if (std::any_of(occupied.begin(), occupied.end(), [&](const RECT& r) {
                RECT overlap{};
                return IntersectRect(&overlap, &r, &box) != FALSE;
            })) continue;
            auto view = std::make_unique<zCView>(0, 0, 8191, 8191);
            screen->InsertItem(view.get());
            view->SetFont(font);
            const unsigned rgb = label.rgb;
            zCOLOR color((rgb >> 16) & 255, (rgb >> 8) & 255, rgb & 255, 255);
            view->CreateText(view->anx(left), view->any(row), value, 0, color, FALSE, TRUE);
            occupied.push_back(box);
            items.push_back(std::move(view));
            break;
        }
    }
    return items;
}
}
