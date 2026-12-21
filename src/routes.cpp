#include "metro.h"
#include "display.h"
#include <algorithm>
#include <limits>
#include <ostream>
#include <utility>

namespace {
// 先比第一项，相等时再比第二项。long long 避免累加多个 int 时间时溢出。
using Cost = std::pair<long long, long long>;
const Cost INF{std::numeric_limits<long long>::max(), 0};
struct Node {
    Cost cost;
    int state;
};

Cost advanceCost(Cost cost, int minutes, int change, Goal goal) {
    if (goal == Goal::Transfers)
        return {cost.first + change, cost.second + minutes};
    int wait = (goal == Goal::WithWait) ? 3 * change : 0;
    return {cost.first + minutes + wait, cost.second + change};
}

// 基线：每轮扫描未确定状态。相同代价时，按下标升序确定。
int selectByScan(const std::vector<Cost>& dist, const std::vector<char>& done,
                 Metrics* stats) {
    int best = -1;
    for (int i = 0; i < static_cast<int>(dist.size()); ++i) {
        if (done[i]) continue;
        if (best < 0) {
            best = i;
        } else {
            ++stats->comparisons;
            if (dist[i] < dist[best]) best = i;
        }
    }
    return (best < 0 || dist[best] == INF) ? -1 : best;
}

// 比较器返回 true 表示 a 应排在 b 后面。堆顶是代价最小的状态。
struct Later {
    Metrics* stats;
    bool operator()(const Node& a, const Node& b) const {
        ++stats->comparisons;
        if (a.cost == b.cost) return a.state > b.state;
        return a.cost > b.cost;
    }
};

int selectByHeap(std::vector<Node>& heap, const std::vector<char>& done, Metrics* stats) {
    while (!heap.empty()) {
        std::pop_heap(heap.begin(), heap.end(), Later{stats});
        int u = heap.back().state;
        heap.pop_back();
        // 同一个状态的旧记录可能还在堆里，第一次出堆才有效。
        if (!done[u]) return u;
    }
    return -1;
}
} // namespace

int shortestPath(const Graph* graph, int start, int end, Goal goal,
                 Engine engine, Route* result, Metrics* metrics) {
    *result = Route{};
    Metrics stats{};
    if (metrics) *metrics = stats;
    const Graph& g = *graph;
    int n = static_cast<int>(g.head.size());
    if (start < 0 || start >= n || end < 0 || end >= n) return 0;

    // 同站同时间，坐不同的线到达，后续换乘次数可能不同。
    // 状态 = 站点下标 * 线路槽数 + (到达线路编号 - 1)。
    // 另设一个虚拟起点，表示还没上车，第一段不用换乘。
    int source = n * g.slots;
    int states = source + 1;
    std::vector<Cost> dist(states, INF);
    std::vector<char> done(states, 0);
    std::vector<int> prev(states, -1), viaEdge(states, -1);
    std::vector<Node> heap;
    dist[source] = {0, 0};
    if (engine == Engine::Heap) heap.push_back({dist[source], source});

    int target = -1;
    while (true) {
        int u = engine == Engine::Scan ? selectByScan(dist, done, &stats)
                                        : selectByHeap(heap, done, &stats);
        if (u == -1) break;
        done[u] = 1;
        int station = (u == source) ? start : u / g.slots;
        int lastLine = (u == source) ? 0 : u % g.slots + 1;
        if (station == end) {
            target = u;
            break;
        }

        for (int e = g.head[station]; e != -1; e = g.next[e]) {
            // 共线区间可能能乘多条线，分别尝试，不能只选掩码的第一位。
            for (int line = 1; line <= g.slots; ++line) {
                if (!(g.mask[e] & (1 << (line - 1)))) continue;
                int v = g.to[e] * g.slots + line - 1;
                if (done[v]) continue;
                int change = (lastLine != 0 && lastLine != line) ? 1 : 0;
                Cost candidate = advanceCost(dist[u], g.w[e], change, goal);
                ++stats.attempts;
                if (candidate < dist[v]) {
                    ++stats.updates;
                    dist[v] = candidate;
                    prev[v] = u;
                    viaEdge[v] = e;
                    if (engine == Engine::Heap) {
                        heap.push_back({candidate, v});
                        std::push_heap(heap.begin(), heap.end(), Later{&stats});
                    }
                }
            }
        }
    }
    stats.bytes = dist.capacity() * sizeof(Cost) + done.capacity() * sizeof(char)
                + (prev.capacity() + viaEdge.capacity()) * sizeof(int)
                + heap.capacity() * sizeof(Node);
    if (metrics) *metrics = stats;
    if (target < 0) return 0;

    // 反向沿前驱收集站点、线路和时间，再统一恢复成乘车顺序。
    for (int v = target; v != source; v = prev[v]) {
        result->stops.push_back(v / g.slots);
        result->lines.push_back(v % g.slots + 1);
        int t = g.w[viaEdge[v]];
        result->minutes.push_back(t);
        result->time += t;
    }
    result->stops.push_back(start);
    std::reverse(result->stops.begin(), result->stops.end());
    std::reverse(result->lines.begin(), result->lines.end());
    std::reverse(result->minutes.begin(), result->minutes.end());
    for (size_t i = 1; i < result->lines.size(); ++i)
        if (result->lines[i - 1] != result->lines[i]) ++result->transfers;
    return 1;
}

int minTransfer(const Network* net, int from, int to, Engine engine, Route* result) {
    return shortestPath(&net->graph, stationIndex(net, from), stationIndex(net, to),
                        Goal::Transfers, engine, result);
}

int minTime(const Network* net, int from, int to, Engine engine, Route* result) {
    return shortestPath(&net->graph, stationIndex(net, from), stationIndex(net, to),
                        Goal::Time, engine, result);
}

void printRoute(const Network* net, const Route& r, std::ostream& out) {
    if (r.stops.empty()) return;
    const auto time = "运行 " + std::to_string(r.time) + " 分钟";
    const auto changes = "换乘 " + std::to_string(r.transfers) + " 次";
    out << "    " << ui::bold << time << ui::pad(time, 18) << changes << ui::reset
        << ui::muted << ui::pad(changes, 14) << r.lines.size() << " 个区间" << ui::reset << '\n';
    if (r.lines.empty()) {
        out << "    " << ui::station(net->stations[r.stops.front()]) << "   起终点相同，无需乘车。\n";
        return;
    }
    // 连续乘坐同一条线路时只显示一次线路名，换线才另起一行。
    for (size_t begin = 0; begin < r.lines.size(); ) {
        size_t end = begin + 1;
        while (end < r.lines.size() && r.lines[end] == r.lines[begin]) ++end;
        if (begin) {
            out << std::string(ui::trackIndent(ui::width()) + 2, ' ')
                << ui::gold << "在 " << net->stations[r.stops[begin]].name << " 换乘" << ui::reset << '\n';
        }
        const Line& line = net->lines[lineIndex(net, r.lines[begin])];
        ui::track(out, net, line, r.stops.data() + begin, r.minutes.data() + begin,
                  end - begin + 1, true);
        begin = end;
    }
}

int compareRoute(const Network* net, int from, int to, Engine engine, std::ostream& out) {
    Route few, fast;
    if (stationIndex(net, from) < 0 || stationIndex(net, to) < 0) {
        out << "    " << ui::error << "站点不存在。" << ui::reset << '\n';
        return 0;
    }
    if (!minTransfer(net, from, to, engine, &few) || !minTime(net, from, to, engine, &fast)) {
        out << "    " << ui::gold << "两站之间暂无可达路径" << ui::reset << '\n';
        return 0;
    }
    out << "\n    " << ui::mint << "方案一  /  最少换乘" << ui::reset << '\n';
    printRoute(net, few, out);
    out << "\n    " << ui::blue << "方案二  /  最短时间" << ui::reset << '\n';
    printRoute(net, fast, out);
    out << "\n    " << ui::gold;
    if (fast.time == few.time && fast.transfers == few.transfers)
        out << "两种方案的运行时间和换乘次数相同。";
    else
        out << "方案二快 " << few.time - fast.time << " 分钟，但多换乘 "
            << fast.transfers - few.transfers << " 次。";
    out << ui::reset << '\n';
    return 1;
}
