#include "metro.h"
#include <algorithm>
#include <climits>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace {
int checks = 0;
#define CHECK(test) do { ++checks; if (!(test)) throw std::runtime_error( \
    "Line " + std::to_string(__LINE__) + ": " #test); } while (false)

Network stations(int count) {
    Network net;
    std::string err;
    for (int i = 1; i <= count; ++i)
        CHECK(addStation(&net, i, "S" + std::to_string(i), &err));
    return net;
}

int edge(const Network& net, int a, int b) {
    int u = stationIndex(&net, a), v = stationIndex(&net, b);
    if (u < 0 || v < 0) return -1;
    for (int e = net.graph.head[u]; e != -1; e = net.graph.next[e])
        if (net.graph.to[e] == v) return e;
    return -1;
}

void basic() {
    Network net = sampleNetwork();
    CHECK(net.stationCount == 7 && net.lineCount == 4 && net.graph.to.size() == 10);
    CHECK(net.stations[0].mask == 3 && net.stations[2].mask == 6);
    std::ostringstream out;
    CHECK(showStation(&net, 3, out));
    CHECK(out.str().find("[1]A   2 分钟") != std::string::npos);
    CHECK(out.str().find("[4]D   4 分钟") != std::string::npos);
    CHECK(!showStation(&net, 88, out));
    for (Engine engine : {Engine::Scan, Engine::Heap}) {
        Route r;
        CHECK(minTransfer(&net, 1, 4, engine, &r));
        CHECK(r.time == 10 && r.transfers == 0);
        CHECK(r.stops == std::vector<int>({0, 1, 3}));
        CHECK(minTime(&net, 1, 4, engine, &r));
        CHECK(r.time == 6 && r.transfers == 1);
        CHECK(r.stops == std::vector<int>({0, 2, 3}));
        CHECK(r.lines == std::vector<int>({2, 3}));
        CHECK(r.minutes == std::vector<int>({2, 4}));
        CHECK(minTime(&net, 4, 1, engine, &r));
        CHECK(r.lines == std::vector<int>({3, 2}));
        CHECK(!minTransfer(&net, 1, 6, engine, &r) && r.stops.empty());
        CHECK(!minTime(&net, 42, 6, engine, &r));
        CHECK(minTime(&net, 7, 7, engine, &r));
        CHECK(r.stops.size() == 1 && r.lines.empty() && r.time == 0 && r.transfers == 0);
        CHECK(shortestPath(&net.graph, 0, 3, Goal::WithWait, engine, &r));
        CHECK(r.time == 6 && r.transfers == 1);
        CHECK(compareRoute(&net, 1, 4, engine, out));
        CHECK(out.str().find("方案二快 4 分钟，但多换乘 1 次") != std::string::npos);
        CHECK(compareRoute(&net, 5, 6, engine, out));
        CHECK(out.str().find("次数相同") != std::string::npos);
        CHECK(!compareRoute(&net, 1, 7, engine, out));
        CHECK(out.str().find("两站之间暂无可达路径") != std::string::npos);
    }
}

void edits() {
    auto net = sampleNetwork();
    std::string err;
    CHECK(addStation(&net, 80, "新站", &err));
    CHECK(!addStation(&net, 80, "同号", &err));
    CHECK(!addStation(&net, -5, "负数", &err));
    CHECK(!addStation(&net, 99, "超长测试站点名", &err));
    CHECK(!extendLine(&net, 1, 2, 2, 3, 4, &err));
    CHECK(!extendLine(&net, 1, 2, 1, 3, 4, &err));
    CHECK(!extendLine(&net, 1, 2, 80, 2, 0, &err));
    CHECK(!extendLine(&net, 1, 2, 100, 2, 3, &err));
    CHECK(!extendLine(&net, 1, 99, 80, 2, 3, &err));
    CHECK(!extendLine(&net, 9, 2, 80, 2, 3, &err));
    CHECK(!extendLine(&net, 1, 4, 80, 2, 3, &err));
    CHECK(net.graph.to.size() == 10 && edge(net, 2, 4) >= 0);
    CHECK(extendLine(&net, 1, 2, 80, 2, 4, &err));
    CHECK(edge(net, 2, 4) == -1 && edge(net, 4, 2) == -1);
    CHECK(edge(net, 2, 80) >= 0 && edge(net, 80, 4) >= 0);
    CHECK(extendLine(&net, 1, 4, 7, 1, 0, &err));
    CHECK(extendLine(&net, 1, 1, 6, 7, 8, &err));
    Route r;
    CHECK(minTransfer(&net, 1, 7, Engine::Heap, &r));
    CHECK(r.minutes == std::vector<int>({7, 8, 2, 4, 1}));
    CHECK(r.transfers == 0 && r.time == 22);
    CHECK(net.stations[5].mask == 9);
    Components c;
    connectivity(&net, &c);
    CHECK(c.count == 1 && c.sizes[0] == 8 && c.isolatedCount == 0);
}

void shared() {
    auto net = stations(5);
    int a[] = {1, 2, 3}, b[] = {3, 2, 4}, t[] = {2, 2}, wrong[] = {3, 2};
    std::string err;
    CHECK(initLine(&net, 10, "十", 3, a, t, &err));
    CHECK(!initLine(&net, 10, "十", 3, a, t, &err));
    CHECK(!initLine(&net, 2, "二", 3, b, wrong, &err));
    CHECK(net.lineCount == 1 && net.stations[3].mask == 0);
    CHECK(initLine(&net, 2, "二", 3, b, t, &err));
    CHECK(net.graph.to.size() == 6);
    CHECK(net.graph.mask[edge(net, 2, 3)] == 514);
    Route r;
    CHECK(minTime(&net, 3, 4, Engine::Scan, &r));
    CHECK(r.time == 4 && r.transfers == 0 && r.lines.front() == 2);
    CHECK(minTransfer(&net, 1, 3, Engine::Heap, &r));
    CHECK(r.transfers == 0 && r.lines.back() == 10);
    CHECK(extendLine(&net, 2, 3, 5, 1, 2, &err));
    CHECK(net.graph.mask[edge(net, 3, 2)] == 512);
    CHECK(net.graph.mask[edge(net, 2, 3)] == 512);
    CHECK(minTransfer(&net, 3, 4, Engine::Heap, &r));
    CHECK(r.time == 5 && r.transfers == 0);
    CHECK(minTime(&net, 3, 4, Engine::Heap, &r));
    CHECK(r.time == 4 && r.transfers == 1);
}

void statsAndLimits() {
    auto net = sampleNetwork();
    Components c;
    CHECK(connectivity(&net, &c));
    CHECK(c.count == 3 && c.sizes[0] == 4 && c.sizes[1] == 2 && c.sizes[2] == 1);
    CHECK(c.isolatedCount == 1 && c.isolated[0] == 7);
    CHECK(recordFlow(&net, 7, 900) && recordFlow(&net, 2, 100));
    CHECK(!recordFlow(&net, 7, -1) && !recordFlow(&net, 22, 8));
    Ranking rows[MAX_STATIONS]{};
    int count;
    CHECK(flowStat(&net, rows, &count) && rows[0].id == 7 && rows[0].flow == 900);
    CHECK(hubStat(&net, rows, &count) && count == 7);
    CHECK(rows[0].id == 1 && rows[0].degree == 2 && rows[0].lineCount == 2);
    CHECK(rows[1].id == 2 && rows[1].lineCount == 1 && rows[6].degree == 0);

    Network empty;
    CHECK(connectivity(&empty, &c) && !c.count);
    CHECK(hubStat(&empty, rows, &count) && !count);
    auto full = stations(200);
    std::string err;
    CHECK(!addStation(&full, 201, "X", &err));
    int ids[50], times[49];
    for (int i = 0; i < 50; ++i) ids[i] = i + 1;
    std::fill_n(times, 49, INT_MAX);
    CHECK(!initLine(&full, 1, "X", 51, ids, times, &err));
    CHECK(!initLine(&full, 0, "X", 50, ids, times, &err));
    CHECK(!initLine(&full, 11, "X", 50, ids, times, &err));
    CHECK(!initLine(&full, 1, "1234567890123456", 50, ids, times, &err));
    for (int i = 1; i <= 10; ++i)
        CHECK(initLine(&full, i, std::to_string(i), 50, ids, times, &err));
    CHECK(full.stations[0].mask == 1023 && full.graph.to.size() == 98);
    CHECK(!extendLine(&full, 1, 50, 51, 1, 0, &err));
    CHECK(hubStat(&full, rows, &count) && count == 10 && rows[9].id == 11);
    Route r;
    CHECK(minTime(&full, 1, 50, Engine::Heap, &r) && r.time == 49LL * INT_MAX);
}

// 独立参照：不使用前向星或 Dijkstra，直接从原始线路枚举简单路径。
// 正时间下，删去一次绕圈不增加换乘次数，所以无需重复经过同一站。
using Score = std::pair<long long, long long>;
void enumerate(const Network& net, int u, int end, int last, int visited,
               int minutes, int changes, Score* best) {
    if (u == end) {
        best[0] = std::min(best[0], Score{minutes, changes});
        best[1] = std::min(best[1], Score{changes, minutes});
        best[2] = std::min(best[2], Score{minutes + changes * 3, changes});
        return;
    }
    visited |= 1 << u;
    for (int i = 0; i < net.lineCount; ++i) {
        const Line& l = net.lines[i];
        for (int j = 0; j < l.count; ++j) {
            if (l.stops[j] != u) continue;
            for (int k : {j - 1, j + 1}) {
                if (k < 0 || k >= l.count || (visited & (1 << l.stops[k]))) continue;
                enumerate(net, l.stops[k], end, l.id, visited,
                          minutes + l.minutes[std::min(j,k)], changes + (last && last != l.id), best);
            }
        }
    }
}

void crossCheck() {
    std::mt19937 rng(567065);
    std::string err;
    for (int test = 0; test < 30; ++test) {
        auto net = stations(6);
        int ids[] = {1,2,3,4,5,6};
        for (int i = 1; i <= 4; ++i) {
            std::shuffle(ids, ids + 6, rng);
            int n = 2 + static_cast<int>(rng() % 3);
            int times[3]{};
            for (int j = 0; j + 1 < n; ++j)
                times[j] = 1 + (ids[j] * ids[j + 1] + test) % 7;
            CHECK(initLine(&net, i, std::to_string(i), n, ids, times, &err));
        }
        for (int a = 1; a <= 6; ++a) for (int b = 1; b <= 6; ++b) {
            Score best[3];
            std::fill_n(best, 3, Score{INT_MAX, INT_MAX});
            enumerate(net, a, b, 0, 0, 0, 0, best);
            for (Engine engine : {Engine::Scan, Engine::Heap}) {
                for (Goal goal : {Goal::Time, Goal::Transfers, Goal::WithWait}) {
                    Route r;
                    int ok = shortestPath(&net.graph, a - 1, b - 1, goal, engine, &r);
                    CHECK(ok == (best[0].first != INT_MAX));
                    if (!ok) continue;
                    CHECK(r.stops.front() == a - 1 && r.stops.back() == b - 1);
                    CHECK(r.stops.size() == r.lines.size() + 1 && r.minutes.size() == r.lines.size());
                    int t = 0, changes = 0;
                    for (size_t j = 0; j < r.lines.size(); ++j) {
                        int e = edge(net, r.stops[j] + 1, r.stops[j + 1] + 1);
                        CHECK(e >= 0 && net.graph.w[e] == r.minutes[j]);
                        CHECK(net.graph.mask[e] & (1 << (r.lines[j] - 1)));
                        t += r.minutes[j];
                        if (j && r.lines[j] != r.lines[j - 1]) ++changes;
                    }
                    CHECK(r.time == t && r.transfers == changes);
                    if (goal == Goal::Time) CHECK(best[0] == Score(t, changes));
                    if (goal == Goal::Transfers) CHECK(best[1] == Score(changes, t));
                    if (goal == Goal::WithWait) CHECK(best[2] == Score(t + changes * 3, changes));
                }
            }
        }
    }
}
} // namespace

int main() {
    try {
        basic();
        edits();
        shared();
        statsAndLimits();
        crossCheck();
        std::cout << "PASS: sample, edits, shared tracks, stats, limits, "
                  << "30 small networks x 36 pairs x 3 objectives x 2 engines. "
                  << checks << " checks.\n";
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
