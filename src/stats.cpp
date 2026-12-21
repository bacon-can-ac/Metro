#include "metro.h"
#include <algorithm>
#include <queue>

int recordFlow(Network* net, int id, int flow) {
    int i = stationIndex(net, id);
    if (i < 0 || flow < 0) return 0;
    net->stations[i].flow = flow;
    return 1;
}

static void collect(const Network* net, Ranking* rows) {
    const Graph& g = net->graph;
    for (int i = 0; i < net->stationCount; ++i) {
        const Station& s = net->stations[i];
        int degree = 0, lines = 0;
        for (int e = g.head[i]; e != -1; e = g.next[e]) ++degree;
        for (int mask = s.mask; mask; mask >>= 1) lines += mask & 1;
        rows[i] = {s.id, degree, lines, s.flow};
    }
}

int hubStat(const Network* net, Ranking* top, int* count) {
    Ranking rows[MAX_STATIONS]{};
    collect(net, rows);
    std::sort(rows, rows + net->stationCount, [](const Ranking& a, const Ranking& b) {
        if (a.degree != b.degree) return a.degree > b.degree;
        return a.id < b.id;
    });
    *count = std::min(10, net->stationCount);
    std::copy_n(rows, *count, top);
    return 1;
}

int flowStat(const Network* net, Ranking* rows, int* count) {
    collect(net, rows);
    *count = net->stationCount;
    std::sort(rows, rows + *count, [](const Ranking& a, const Ranking& b) {
        if (a.flow != b.flow) return a.flow > b.flow;
        return a.id < b.id;
    });
    return 1;
}

// 共用 visited，每个站只入队一次。孤立站也是大小为 1 的连通分量。
int connectivity(const Network* net, Components* result) {
    *result = Components{};
    bool visited[MAX_STATIONS]{};
    const Graph& g = net->graph;
    for (int i = 0; i < net->stationCount; ++i) {
        if (visited[i]) continue;
        if (g.head[i] < 0) result->isolated[result->isolatedCount++] = net->stations[i].id;
        std::queue<int> q;
        q.push(i);
        visited[i] = true;
        int size = 0;
        while (!q.empty()) {
            int u = q.front();
            q.pop();
            ++size;
            for (int e = g.head[u]; e != -1; e = g.next[e]) {
                int v = g.to[e];
                if (!visited[v]) {
                    visited[v] = true;
                    q.push(v);
                }
            }
        }
        result->sizes[result->count++] = size;
    }
    return 1;
}
