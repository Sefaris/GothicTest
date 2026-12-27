#include "Waypoints.hpp"
#include "PathSearch.hpp"
#include <unordered_map>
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

void point(std::ostream& out, zCWaypoint* wp, bool connections, int node = 0) {
    const auto p = wp->GetPositionWorld();
    out << "{\"name\":" << text(wp->GetName()) << ",\"pos\":[" << p.n[0] << ',' << p.n[1] << ',' << p.n[2] << ']';
    if (node) out << ",\"node\":" << node;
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

// Resolve the indices afresh from this world's WayNet. No native object
// addresses leave the bridge or survive a load in the path planner.
struct Graph {
    std::vector<zCWaypoint*> points{nullptr};
    std::unordered_map<zCWaypoint*, int> ids;
    Graph() {
        for (auto it = net()->wplist.next; it; it = it->next) {
            if (!it->data) continue;
            const auto index = static_cast<int>(points.size());
            if (ids.emplace(it->data, index).second) points.push_back(it->data);
        }
    }
};

Reply routeReply(const Graph& graph, const std::vector<zCWaypoint*>& points) {
    if (points.empty())
        return {R"({"available":false,"points":[],"length":null,"reason":"No traversable WayNet route"})"};
    if (points.size() > 4096) throw std::runtime_error("WayNet route is too long");
    float length = 0;
    auto pos = player->GetPositionWorld();
    std::ostringstream out;
    out.precision(9);
    out << "{\"available\":true,\"points\":[";
    bool comma = false;
    for (auto* wp : points) {
        if (comma) out << ',';
        comma = true;
        point(out, wp, false, graph.ids.at(wp));
        const auto next = wp->GetPositionWorld();
        length += distance(pos, next);
        pos = next;
    }
    out << "],\"length\":" << length << '}';
    return {out.str()};
}

Reply replan(const Command& c) {
    const Graph graph;
    const auto count = static_cast<int>(graph.points.size()) - 1;
    const auto start = liveNumber(c.keys.at(0), 1, count);
    const auto end = liveNumber(c.keys.at(1), 1, count);
    std::vector<std::pair<int, int>> excluded;
    std::istringstream pairs(c.keys.at(2));
    std::string edge;
    while (std::getline(pairs, edge, ',')) {
        const auto split = edge.find(':');
        if (split == std::string::npos || excluded.size() >= 6) throw std::invalid_argument("Invalid edge list");
        excluded.emplace_back(liveNumber(edge.substr(0, split), 1, count),
                              liveNumber(edge.substr(split + 1), 1, count));
    }
    const auto visit = [&](int index, auto emit) {
        auto* from = graph.points[index];
        for (auto it = from->wayList.next; it; it = it->next) {
            auto* way = it->data;
            if (!way || (way->left != from && way->right != from) || way->chasm || way->jump) continue;
            auto* to = way->GetGoalWaypoint(from);
            const auto found = graph.ids.find(to);
            if (found == graph.ids.end()) continue;
            const auto next = found->second;
            if (std::any_of(excluded.begin(), excluded.end(), [=](const auto& cut) {
                return (cut.first == index && cut.second == next) || (cut.first == next && cut.second == index);
            })) continue;
            if (!way->CanBeUsed(player) || !to->CanBeUsed(player)) continue;
            emit(next, distance(from->GetPositionWorld(), to->GetPositionWorld()));
        }
    };
    const auto estimate = [&](int index) {
        return distance(graph.points[index]->GetPositionWorld(), graph.points[end]->GetPositionWorld());
    };
    std::vector<zCWaypoint*> points;
    for (int id : findPath(count, start, end, visit, estimate)) points.push_back(graph.points[id]);
    return routeReply(graph, points);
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
    if (points.back() != end) points.clear();
    return routeReply(Graph{}, points);
}
}

Reply routeTo(const zVEC3& position) { return plan(net()->GetNearestWaypoint(position)); }

Reply waypoints(const Command& command) {
    auto* graph = net();
    if (command.name == "replan") return replan(command);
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
