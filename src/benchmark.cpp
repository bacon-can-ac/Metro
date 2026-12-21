#include "metro.h"
#include "display.h"
#include <algorithm>
#include <chrono>
#include <iomanip>
#include <ostream>
#include <random>
#include <set>
#include <utility>

namespace {
constexpr int RUNS = 30;
using Clock = std::chrono::steady_clock;
struct Report {
    Metrics totals;
    double ms = 0;
};

// 单独生成连通的稀疏图，先连一条链，再补不重复的双向区间。
// 纯时间实验统一使用一个线路位，使每站只有一个搜索状态。
Graph makeGraph(int n, int edges, std::mt19937& rng) {
    Graph g(n);
    std::set<std::pair<int, int>> pairs;
    auto connect = [&](int a, int b) {
        if (a == b || !pairs.insert(std::minmax(a, b)).second) return;
        int t = 1 + static_cast<int>(rng() % 10);
        g.addArc(a, b, t, 1);
        g.addArc(b, a, t, 1);
    };
    for (int i = 1; i < n; ++i) connect(i - 1, i);
    while (static_cast<int>(g.to.size()) < edges) {
        int a = static_cast<int>(rng() % n);
        int b = static_cast<int>(rng() % n);
        connect(a, b);
    }
    return g;
}

void measure(const Graph& g, int a, int b, Engine engine, Report* report, Route* route) {
    Metrics m;
    auto begin = Clock::now();
    shortestPath(&g, a, b, Goal::Time, engine, route, &m);
    auto end = Clock::now();
    report->ms += std::chrono::duration<double, std::milli>(end - begin).count();
    report->totals.comparisons += m.comparisons;
    report->totals.attempts += m.attempts;
    report->totals.updates += m.updates;
    report->totals.bytes = std::max(report->totals.bytes, m.bytes);
}

void printRow(std::ostream& out, int n, int edges, const char* label, const Report& r) {
    out << "    " << std::setw(4) << n << std::setw(6) << edges << "  " << label
        << ui::mint << std::setw(11) << std::fixed << std::setprecision(3) << r.ms << ui::reset
        << std::setw(11) << r.totals.comparisons << std::setw(10) << r.totals.attempts
        << std::setw(10) << r.totals.updates << std::setw(10) << r.totals.bytes << '\n';
}
} // namespace

int benchmark(std::ostream& out) {
    auto flags = out.flags();
    auto precision = out.precision();
    out << "    " << ui::blue << "最短路实验" << ui::reset << "    每档 " << RUNS
        << " 对起终点，边数按有向边计，固定种子 567065\n"
        << ui::muted << "    站数  边数  算法   总耗时ms   选点比较  尝试松弛  成功松弛  工作字节\n" << ui::reset;
    for (int n : {200, 1000, 2000}) {
        int edges = n * 5 / 2;
        std::mt19937 rng(567065);
        Graph graph = makeGraph(n, edges, rng);
        Report scan, heap;
        for (int i = 0; i < RUNS; ++i) {
            int a = static_cast<int>(rng() % n);
            int b = (a + 1 + static_cast<int>(rng() % (n - 1))) % n;
            Route x, y;
            if (i % 2 == 0) {
                measure(graph, a, b, Engine::Scan, &scan, &x);
                measure(graph, a, b, Engine::Heap, &heap, &y);
            } else {
                measure(graph, a, b, Engine::Heap, &heap, &y);
                measure(graph, a, b, Engine::Scan, &scan, &x);
            }
            if (x.stops.empty() || x.time != y.time || x.stops != y.stops ||
                x.minutes != y.minutes || x.lines != y.lines) {
                out << "  校验失败，站点数 " << n << "，查询 " << a << " → " << b << '\n';
                out.flags(flags);
                out.precision(precision);
                return 0;
            }
        }
        printRow(out, n, edges, "朴素", scan);
        printRow(out, n, edges, "堆版", heap);
    }
    out.flags(flags);
    out.precision(precision);
    out << "    " << ui::mint << "全部查询一致。" << ui::reset
        << "计时含工作区初始化、搜索和路径还原。建议用 Release 版。\n"
        << "    " << ui::muted << "工作字节为单次查询主要数组与堆的最大容量估算。" << ui::reset << '\n';

    // 按题目要求单独展示换乘折算效果，不干扰两种基本查询。
    Network example = sampleNetwork();
    Route few, fast, withWait;
    minTransfer(&example, 1, 4, Engine::Heap, &few);
    minTime(&example, 1, 4, Engine::Heap, &fast);
    shortestPath(&example.graph, 0, 3, Goal::WithWait, Engine::Heap, &withWait);
    out << "\n    " << ui::blue << "折算实验" << ui::reset << "    A → D，直达 " << few.time
        << " 分钟，最快 " << fast.time << " 分钟，每次换乘加 3 分钟\n";
    printRoute(&example, withWait, out);
    out << "    " << ui::gold << "折算值 " << withWait.time + 3LL * withWait.transfers
        << " 分钟。" << ui::reset << "折算后仍可能选择换乘，严格最少换乘须优先比较次数。\n";
    return 1;
}
