#pragma once
#include <iosfwd>
#include <string>
#include <vector>

// 业务数据的容量按任务书限定，性能实验只借用 Graph，不放宽这些上限。
constexpr int MAX_STATIONS = 200;
constexpr int MAX_LINES = 10;
constexpr int MAX_STOPS = 50;
constexpr int MAX_EDGES = 1000;  // 一段双向区间占两条边

struct Station {
    int id = 0;
    char name[20]{};
    int mask = 0;             // 第 i 条线路对应 1 << (i-1)
    int flow = 0;
};

struct Line {
    int id = 0;
    char name[16]{};
    int count = 0;
    int stops[MAX_STOPS]{};   // 外部站点编号，可以不连续
    int minutes[MAX_STOPS - 1]{}; // minutes[i] 对应 stops[i] 至 stops[i+1]
};

// 前向星。vector 在这里是可按实验规模分配的连续数组。
// 图和路径内部用站点下标 0..n-1，只有输入输出使用外部编号。
struct Graph {
    std::vector<int> head, to, next, w, mask;
    int slots = 1;            // 最大线路编号，供路径搜索分配状态
    explicit Graph(int n = 0) : head(n, -1) {}
    void addArc(int u, int v, int minutes, int bit);
};

struct Network {
    Station stations[MAX_STATIONS]{};
    Line lines[MAX_LINES]{};
    int stationCount = 0;
    int lineCount = 0;
    Graph graph;
};

int stationIndex(const Network* net, int id);
int lineIndex(const Network* net, int id);
int addStation(Network* net, int id, const std::string& name, std::string* error);
int initLine(Network* net, int id, const std::string& name, int count,
             const int* ids, const int* minutes, std::string* error);
// afterId 是插入点前一站。末尾追加时 rightMinutes 必须为 0。
int extendLine(Network* net, int lineId, int afterId, int stationId,
               int leftMinutes, int rightMinutes, std::string* error);
std::string lineNames(const Network* net, int mask);
int showStation(const Network* net, int id, std::ostream& out);
void showNetwork(const Network* net, std::ostream& out);

enum class Engine { Scan, Heap };
enum class Goal { Time, Transfers, WithWait };
struct Route {
    std::vector<int> stops;   // 站点下标序列
    std::vector<int> lines;   // lines[i] 是第 i 段的线路编号
    std::vector<int> minutes;
    long long time = 0;       // 始终只记录车上运行时间
    int transfers = 0;
};
struct Metrics {
    long long comparisons = 0; // 选取最小值时的键比较
    long long attempts = 0;    // 尝试松弛次数
    long long updates = 0;     // 成功松弛次数
    long long bytes = 0;       // 主要工作数组和堆的容量估计
};
int shortestPath(const Graph* graph, int start, int end, Goal goal,
                 Engine engine, Route* result, Metrics* metrics = nullptr);
int minTransfer(const Network* net, int from, int to, Engine engine, Route* result);
int minTime(const Network* net, int from, int to, Engine engine, Route* result);
void printRoute(const Network* net, const Route& route, std::ostream& out);
int compareRoute(const Network* net, int from, int to, Engine engine, std::ostream& out);

struct Ranking {
    int id;
    int degree;
    int lineCount;
    int flow;
};
struct Components {
    int count = 0;
    int sizes[MAX_STATIONS]{};
    int isolatedCount = 0;
    int isolated[MAX_STATIONS]{};  // 外部编号
};
int recordFlow(Network* net, int id, int flow);
int hubStat(const Network* net, Ranking* top, int* count);
int flowStat(const Network* net, Ranking* rows, int* count);
int connectivity(const Network* net, Components* result);

Network sampleNetwork();
int benchmark(std::ostream& out);
