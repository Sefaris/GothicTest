#pragma once
#include <algorithm>
#include <cmath>
#include <queue>
#include <utility>
#include <vector>

namespace gothicTest {
// Node zero is reserved for the approach from the hero. All WayNet nodes
// are one-based. The caller supplies legal neighbours and Euclidean costs.
template<class Neighbours, class Estimate>
std::vector<int> findPath(int count, int start, int end, Neighbours neighbours, Estimate estimate) {
    if (start < 1 || start > count || end < 1 || end > count) return {};
    struct Entry {
        float total, travelled;
        int node;
        bool operator<(const Entry& rhs) const { return total > rhs.total; }
    };
    std::priority_queue<Entry> queue;
    std::vector<float> best(count + 1, INFINITY);
    std::vector<int> previous(count + 1, 0);
    best[start] = 0;
    queue.push({estimate(start), 0.f, start});
    while (!queue.empty()) {
        const auto top = queue.top();
        queue.pop();
        if (top.travelled != best[top.node]) continue;
        if (top.node == end) {
            std::vector<int> path;
            for (int id = end; id; id = previous[id]) path.push_back(id);
            std::reverse(path.begin(), path.end());
            return path;
        }
        neighbours(top.node, [&](int next, float cost) {
            if (next < 1 || next > count || !std::isfinite(cost) || cost < 0.f) return;
            const auto travel = top.travelled + cost;
            if (travel >= best[next]) return;
            best[next] = travel;
            previous[next] = top.node;
            queue.push({travel + estimate(next), travel, next});
        });
    }
    return {};
}
}
