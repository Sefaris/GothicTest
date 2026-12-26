#include "Waypoints.hpp"
#include "LiveWorld.hpp"
#include "Inspect.hpp"
#include <algorithm>
#include <cmath>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <ZenGin/zGothicAPI.h>

namespace gothicTest::GT_VARIANT {
using namespace GT_API;
namespace {
zCWayNet* net() {
    auto* value = ogame->GetGameWorld()->wayNet;
    if (!value) throw std::runtime_error("World has no WayNet");
    return value;
}

float distance(const zVEC3& a, const zVEC3& b) {
    return std::hypot(a.n[0] - b.n[0], a.n[1] - b.n[1], a.n[2] - b.n[2]);
}

void point(std::ostream& out, zCWaypoint* wp, bool connections) {
    const auto p = wp->GetPositionWorld();
    out << "{\"name\":" << text(wp->GetName()) << ",\"pos\":[" << p.n[0] << ',' << p.n[1] << ',' << p.n[2] << ']';
    if (connections) {
        out << ",\"distance\":" << distance(player->GetPositionWorld(), p) << ",\"connections\":[";
        bool comma = false;
        for (auto it = wp->wayList.next; it; it = it->next) {
            if (!it->data) continue;
            auto* next = it->data->GetGoalWaypoint(wp);
            if (!next) continue;
            out << (comma ? "," : "") << text(next->GetName());
            comma = true;
        }
        out << ']';
    }
    out << '}';
}

Reply plan(zCWaypoint* end) {
    auto* graph = net();
    if (!end) throw std::runtime_error("Unknown waypoint");
    auto pos = player->GetPositionWorld();
    auto* start = graph->GetNearestWaypoint(pos);
    if (!start) throw std::runtime_error("No waypoint near the hero");
    std::vector<zCWaypoint*> points{start};
    std::unique_ptr<zCRoute> route;
    if (start != end) {
        route.reset(graph->FindRoute(start, end, player));
        if (route) {
            for (auto it = route->wayList.next; it; it = it->next) {
                if (!it->data || points.size() >= 4096) throw std::runtime_error("Invalid WayNet route");
                auto* edge = it->data;
                if (edge->left != points.back() && edge->right != points.back())
                    throw std::runtime_error("Disconnected WayNet route");
                points.push_back(edge->GetGoalWaypoint(points.back()));
            }
        }
    }
    if (points.back() != end)
        return {R"({"available":false,"points":[],"length":null,"reason":"No traversable WayNet route"})"};
    float length = 0;
    std::ostringstream out;
    out.precision(9);
    out << "{\"available\":true,\"points\":[";
    bool comma = false;
    for (auto* wp : points) {
        if (comma) out << ',';
        comma = true;
        point(out, wp, false);
        const auto next = wp->GetPositionWorld();
        length += distance(pos, next);
        pos = next;
    }
    out << "],\"length\":" << length << '}';
    return {out.str()};
}
}

Reply routeTo(const zVEC3& position) { return plan(net()->GetNearestWaypoint(position)); }

Reply waypoints(const Command& command) {
    auto* graph = net();
    const auto& arg = command.keys.at(0);
    if (command.name == "route") return plan(graph->GetWaypoint(zSTRING(arg.c_str())));
    const bool find = command.name == "findwp";
    const auto radius = find ? 0 : liveNumber(arg, 1, 100000);
    const auto limit = liveNumber(command.keys.at(1), 1, 100);
    const auto pos = player->GetPositionWorld();
    std::vector<std::pair<float,zCWaypoint*>> matches;
    for (auto it = graph->wplist.next; it; it = it->next) {
        auto* wp = it->data;
        if (!wp) continue;
        const float d = distance(pos, wp->GetPositionWorld());
        if (!find && d > radius) continue;
        if (find) {
            const std::string name = wp->GetName().ToChar();
            if (name.find(arg) == std::string::npos) continue;
            if (name == arg) { matches.emplace_back(-1.f, wp); continue; }
        }
        matches.emplace_back(d, wp);
    }
    const size_t count = (std::min)(size_t(limit), matches.size());
    std::partial_sort(matches.begin(), matches.begin() + count, matches.end(),
        [](const auto& a, const auto& b) { return a.first < b.first; });
    std::ostringstream out;
    out.precision(9);
    out << '[';
    for (size_t i = 0; i < count; ++i) {
        if (i) out << ',';
        point(out, matches[i].second, true);
    }
    out << ']';
    return {out.str()};
}
}
