#include "metro.h"
#include "display.h"
#include <algorithm>
#include <cstring>
#include <ostream>

int stationIndex(const Network* net, int id) {
    for (int i = 0; i < net->stationCount; ++i)
        if (net->stations[i].id == id) return i;
    return -1;
}

int lineIndex(const Network* net, int id) {
    for (int i = 0; i < net->lineCount; ++i)
        if (net->lines[i].id == id) return i;
    return -1;
}

static int fail(std::string* error, const std::string& message) {
    *error = message;
    return 0;
}

static bool validName(const std::string& s, size_t capacity) {
    if (s.empty() || s.size() >= capacity) return false;
    for (unsigned char c : s)
        if (c <= 32 || c == 127) return false;
    return true;
}

int addStation(Network* net, int id, const std::string& name, std::string* error) {
    if (id <= 0 || stationIndex(net, id) >= 0)
        return fail(error, "站点编号须为正整数且不能重复。");
    if (net->stationCount >= MAX_STATIONS) return fail(error, "已达 200 站上限。");
    if (!validName(name, sizeof(Station::name)))
        return fail(error, "站名须为 1 至 19 个 UTF-8 字节，不能有空格。");
    Station& s = net->stations[net->stationCount++];
    s = Station{};
    s.id = id;
    std::memcpy(s.name, name.c_str(), name.size() + 1);
    net->graph.head.push_back(-1); // 单独登记的站暂时没有邻居
    return 1;
}

// 头插法。例如原 head[u] 是 3，新边下标是 8，则 8 的下一条是 3。
void Graph::addArc(int u, int v, int minutes, int bit) {
    int edge = static_cast<int>(to.size());
    to.push_back(v);
    w.push_back(minutes);
    mask.push_back(bit);
    next.push_back(head[u]);
    head[u] = edge;
}

// 两条线共用同一区间时合并掩码，不增加邻居数量。
// 一条边只有一个时间字段。若报了不同时间，要求重新核对。
static int link(Graph* g, int u, int v, int t, int bit, std::string* error) {
    for (int e = g->head[u]; e != -1; e = g->next[e]) {
        if (g->to[e] != v) continue;
        if (g->mask[e] & bit) return fail(error, "同一条线路重复建边。");
        if (g->w[e] != t) return fail(error, "共线区间运行时间不一致。");
        g->mask[e] |= bit;
        return 1;
    }
    if (g->to.size() >= MAX_EDGES) return fail(error, "有向边数量超限。");
    g->addArc(u, v, t, bit);
    return 1;
}

// 只在临时副本中重建。一次插站可能同时影响两个方向和其他共线线路。
static int rebuild(Network* draft, std::string* error) {
    Graph& graph = draft->graph;
    graph = Graph(draft->stationCount);
    for (int i = 0; i < draft->stationCount; ++i) draft->stations[i].mask = 0;

    for (int i = 0; i < draft->lineCount; ++i) {
        const Line& line = draft->lines[i];
        int bit = 1 << (line.id - 1);
        graph.slots = std::max(graph.slots, line.id);
        int prev = -1;
        for (int j = 0; j < line.count; ++j) {
            int u = stationIndex(draft, line.stops[j]);
            if (u < 0) return fail(error, "线路引用了尚未登记的站点。");
            if (u == prev) return fail(error, "相邻站点相同，会产生自环。");
            if (draft->stations[u].mask & bit)
                return fail(error, "同一线路内不能重复经过同一站点。");
            draft->stations[u].mask |= bit;
            if (j > 0) {
                int t = line.minutes[j - 1];
                if (t <= 0) return fail(error, "运行时间须为正整数。");
                if (!link(&graph, prev, u, t, bit, error) ||
                    !link(&graph, u, prev, t, bit, error)) return 0;
            }
            prev = u;
        }
    }
    return 1;
}

int initLine(Network* net, int id, const std::string& name, int count,
             const int* ids, const int* minutes, std::string* error) {
    if (id < 1 || id > MAX_LINES || lineIndex(net, id) >= 0)
        return fail(error, "线路编号须在 1 至 10 之间且不能重复。");
    if (!validName(name, sizeof(Line::name)))
        return fail(error, "线路名须为 1 至 15 个 UTF-8 字节，不能有空格。");
    if (count < 2 || count > MAX_STOPS) return fail(error, "每条线路须有 2 至 50 站。");

    Network draft = *net;
    Line& line = draft.lines[draft.lineCount++];
    line.id = id;
    std::memcpy(line.name, name.c_str(), name.size() + 1);
    line.count = count;
    std::copy_n(ids, count, line.stops);
    std::copy_n(minutes, count - 1, line.minutes);
    if (!rebuild(&draft, error)) return 0;
    *net = std::move(draft);
    return 1;
}

int extendLine(Network* net, int lineId, int afterId, int stationId,
               int leftMinutes, int rightMinutes, std::string* error) {
    int index = lineIndex(net, lineId);
    if (index < 0) return fail(error, "线路不存在。");
    Network draft = *net;
    Line& line = draft.lines[index];
    int n = line.count;
    if (n >= MAX_STOPS) return fail(error, "该线路已有 50 站。");
    int p = 0;
    while (p < n && line.stops[p] != afterId) ++p;
    if (p == n) return fail(error, "插入位置不在这条线路上。");
    if (p == n - 1 && rightMinutes != 0)
        return fail(error, "末尾追加只需填写左侧时间。");

    // 在第 p 站之后插入。先从尾部搬移，避免覆盖还没搬走的数据。
    for (int i = n; i > p + 1; --i) line.stops[i] = line.stops[i - 1];
    for (int i = n - 1; i > p + 1; --i) line.minutes[i] = line.minutes[i - 1];
    line.stops[p + 1] = stationId;
    line.minutes[p] = leftMinutes;
    if (p < n - 1) line.minutes[p + 1] = rightMinutes;
    ++line.count;
    if (!rebuild(&draft, error)) return 0;
    *net = std::move(draft);
    return 1;
}

std::string lineNames(const Network* net, int mask) {
    std::string names;
    for (int i = 0; i < net->lineCount; ++i) {
        const Line& line = net->lines[i];
        if (mask & (1 << (line.id - 1))) {
            if (!names.empty()) names += "、";
            names += std::to_string(line.id) + "号线·" + line.name;
        }
    }
    return names.empty() ? "暂无所属线路" : names;
}

int showStation(const Network* net, int id, std::ostream& out) {
    int u = stationIndex(net, id);
    if (u == -1) return 0;
    const Station& s = net->stations[u];
    out << "\n    " << ui::mint << ui::station(s) << ui::reset << "     客流 " << s.flow
        << " 人次\n    " << ui::muted << "所属线路    " << ui::reset << lineNames(net, s.mask) << '\n';
    const Graph& g = net->graph;
    if (g.head[u] == -1) out << "    暂无相邻站点\n";
    else out << "\n    " << ui::blue << "相邻站点" << ui::reset << '\n';
    for (int e = g.head[u]; e != -1; e = g.next[e]) {
        const Station& next = net->stations[g.to[e]];
        out << "    " << ui::blue << "→ " << ui::reset << ui::station(next)
            << "   " << g.w[e] << " 分钟   " << ui::muted << lineNames(net, g.mask[e]) << ui::reset << '\n';
    }
    return 1;
}

void showNetwork(const Network* net, std::ostream& out) {
    if (!net->stationCount) {
        out << "    暂无站点，请先选择 1 录入。\n";
        return;
    }
    const int indent = ui::trackIndent(ui::width());
    out << "\n    " << ui::bold << "线路总览" << ui::reset << ui::muted
        << ui::pad("线路总览", indent - 2) << "[编号]站名" << ui::reset << '\n';
    for (int i = 0; i < net->lineCount; ++i) {
        const Line& line = net->lines[i];
        int stops[MAX_STOPS];
        for (int j = 0; j < line.count; ++j)
            stops[j] = stationIndex(net, line.stops[j]);
        ui::track(out, net, line, stops, line.minutes, line.count, false);
    }
    for (int i = 0; i < net->stationCount; ++i) {
        const Station& s = net->stations[i];
        if (!s.mask) out << "    " << ui::muted << "未接入" << ui::reset
                         << ui::pad("未接入", indent - 2) << ui::station(s) << '\n';
    }
}
