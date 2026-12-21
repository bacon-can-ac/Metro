#include "console.h"
#include "display.h"
#include <iostream>
#include <sstream>
#include <iomanip>
#include <string>
#include <cstdlib>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace {
using std::cout;
using std::string;
using std::to_string;
bool interactive = false;
bool redraw = false;
#ifdef _WIN32
UINT oldOutput;
DWORD oldMode;
#endif

constexpr const char* actions[] = {
    "退出系统", "初始化线路", "追加或插站", "站点信息", "最少换乘", "最短时间", "方案比较",
    "客流录入与热度", "枢纽站前十", "连通性检查", "切换算法", "效率对比"
};
constexpr ui::Style colors[] = {ui::mint, ui::blue, ui::gold};

void message(const string& text, ui::Style style = ui::error) {
    cout << "    " << style << text << ui::reset << '\n';
}

// 输入 q 时没有报错，直接回首页。校验失败则保留提示，等用户选择下一步。
Screen stopInput(const string& error) {
    if (error.empty()) return Screen::Home;
    message(error);
    return Screen::Result;
}

void heading(const string& title, const string& detail) {
    if (redraw) cout << "\033[2J\033[H";
    cout << "\n  " << ui::logo << " METRO " << ui::reset << "  " << ui::bold << title << ui::reset;
    int room = ui::width() - 9 - ui::cells(detail);
    if (room < ui::cells(title) + 2) cout << "\n    ";
    else cout << ui::pad(title, room);
    cout << ui::muted << detail << ui::reset << '\n';
    ui::rule(cout);
}

string algorithm(Engine engine) {
    return engine == Engine::Heap ? "堆优化 Dijkstra" : "朴素 Dijkstra";
}

void home(const Network* net, Engine engine, bool demo) {
    heading("地铁换乘路径查询系统", to_string(net->lineCount) + " 条线路    " +
            to_string(net->stationCount) + " 个站点    " + to_string(net->graph.to.size() / 2) + " 个区间");
    const char* groups[] = {"路网维护", "路径查询", "运营分析"};
    const int columns = ui::width();
    const int step = (columns - 2) / 3;
    auto entry = [](int index) {
        const auto ink = index >= 1 && index <= 9 ? colors[(index - 1) / 3] : ui::muted;
        cout << ink << '[' << index << ']' << ui::reset << ' ' << actions[index];
    };
    if (columns >= 60) {
        cout << "\n    ";
        for (int i = 0; i < 3; ++i) {
            cout << colors[i] << groups[i] << ui::reset;
            if (i < 2) cout << ui::pad(groups[i], step);
        }
        cout << '\n';
        constexpr int rows[][3] = {{1,4,7}, {2,5,8}, {3,6,9}, {10,11,0}};
        for (const auto& row : rows) {
            if (row[0] == 10) cout << '\n';
            cout << "    ";
            for (int col = 0; col < 3; ++col) {
                int id = row[col];
                entry(id);
                if (col < 2) cout << ui::pad(actions[id], step - (id >= 10 ? 5 : 4));
            }
            cout << '\n';
        }
    } else {
        for (int i = 1; i <= 12; ++i) {
            cout << "    ";
            entry(i % 12);
            cout << '\n';
        }
    }
    ui::rule(cout);
    if (!net->stationCount) {
        cout << '\n';
        message("从第一条线路开始", ui::mint);
        message("选 1 新建线路，依次录入站点和区间时间。", ui::muted);
        message("如需单独登记站点，在线路编号处输入 0。", ui::muted);
    } else if (net->stationCount <= 12 && net->lineCount <= 6 && columns >= 60) {
        showNetwork(net, cout);
    } else {
        message("选 3 查看完整线路和站点编号。", ui::mint);
    }
    if (demo) {
        cout << '\n';
        message("演示    选 6，再输入 1 4，比较 A 到 D 的两种走法。", ui::mint);
    }
    cout << '\n';
    message("当前使用" + algorithm(engine) + "    /    退出后数据不保留", ui::muted);
}

// 重定向时使用普通 UTF-8 文本。Windows 交互时直接读宽字符，避免中文站名变成问号。
bool readLine(const string& prompt, string& text) {
    cout << "  " << ui::mint << "> " << ui::reset << prompt << "  " << std::flush;
    if (!interactive) cout << '\n';
#ifdef _WIN32
    if (interactive) {
        wchar_t buf[256];
        std::wstring line;
        DWORD count = 0;
        do {
            if (!ReadConsoleW(GetStdHandle(STD_INPUT_HANDLE), buf, 256, &count, nullptr)
                || !count || buf[0] == 26) return false;
            line.append(buf, count);
        } while (line.back() != L'\n');
        while (!line.empty() && (line.back() == L'\n' || line.back() == L'\r')) line.pop_back();
        int n = static_cast<int>(line.size());
        int bytes = WideCharToMultiByte(CP_UTF8, 0, line.data(), n, nullptr, 0, nullptr, nullptr);
        text.resize(bytes);
        if (bytes) WideCharToMultiByte(CP_UTF8, 0, line.data(), n, text.data(), bytes, nullptr, nullptr);
        return true;
    }
#endif
    return static_cast<bool>(std::getline(std::cin, text));
}

bool finished(std::istringstream& input) {
    input >> std::ws;
    return input.eof();
}

// 每个提示读取整行。非法输入不会污染下一次读入，q 取消尚未完成的操作。
template<class... Args>
bool ask(const string& prompt, Args&... values) {
    string text;
    while (readLine(prompt, text)) {
        if (text == "q" || text == "Q") return false;
        std::istringstream input(text);
        if ((input >> ... >> values) && finished(input)) return true;
        message("格式不符，请按提示重输，或输入 q 返回。");
    }
    return false;
}

void listIds(const Network* net) {
    int column = 0;
    const int limit = ui::width() - 2;
    cout << "\n    " << ui::muted << "[编号]站名" << ui::reset << "\n    ";
    for (int i = 0; i < net->stationCount; ++i) {
        const Station& s = net->stations[i];
        const int length = ui::cells(ui::station(s));
        if (column && column + 3 + length > limit) {
            cout << "\n    ";
            column = 0;
        }
        if (column) { cout << "   "; column += 3; }
        cout << ui::blue << '[' << s.id << ']' << ui::reset << s.name;
        column += length;
    }
    cout << "\n\n";
}

bool readStop(Network* draft, const string& prompt, int* id, string& error) {
    if (!ask(prompt, *id)) return false;
    int index = stationIndex(draft, *id);
    if (index >= 0) {
        message("复用站点 " + ui::station(draft->stations[index]), ui::muted);
        return true;
    }
    string name;
    if (!ask("新站名称（不含空格，最多 6 个常用汉字）", name)) return false;
    return addStation(draft, *id, name, &error) != 0;
}

Screen inputLine(Network* net) {
    Network draft = *net;
    int id;
    string name, error;
    if (net->stationCount) listIds(net);
    if (!ask("线路编号 1-10（输入 0 仅登记站点）", id)) return Screen::Home;
    if (id == 0) {
        int stationId;
        if (!ask("站点编号  站名", stationId, name)) return Screen::Home;
        if (addStation(net, stationId, name, &error)) message("站点已登记。", ui::mint);
        else message(error);
        return Screen::Result;
    }
    if (id < 1 || id > MAX_LINES || lineIndex(net, id) >= 0)
        return stopInput("线路编号越界或已存在。");
    int count;
    if (!ask("线路名  站数（如 东西线 3）", name, count)) return Screen::Home;
    if (count < 2 || count > MAX_STOPS) return stopInput("每条线路须有 2 至 50 站。");
    int ids[MAX_STOPS]{}, minutes[MAX_STOPS - 1]{};
    for (int i = 0; i < count; ++i) {
        string prompt = "站点 " + to_string(i + 1) + "/" + to_string(count) + "  编号";
        if (!readStop(&draft, prompt, &ids[i], error)) return stopInput(error);
        if (i && !ask("上一站到本站（分钟）", minutes[i - 1])) return Screen::Home;
    }
    if (!initLine(&draft, id, name, count, ids, minutes, &error))
        return stopInput(error + " 本次录入未生效。");
    *net = std::move(draft);
    if (redraw) heading(actions[1], name);
    message(to_string(id) + "号线已创建。", ui::mint);
    showNetwork(net, cout);
    return Screen::Result;
}

Screen insertStop(Network* net) {
    if (!net->lineCount) return stopInput("暂无线路，请先选择 1 录入。");
    showNetwork(net, cout);
    int id, after, stop, left, right = 0;
    if (!ask("线路编号  前一站编号（填末站编号即追加）", id, after)) return Screen::Home;
    int i = lineIndex(net, id);
    if (i < 0) return stopInput("线路不存在。");
    const Line& line = net->lines[i];
    int p = 0;
    while (p < line.count && line.stops[p] != after) ++p;
    if (p == line.count) return stopInput("该站不在选定的线路上。");
    Network draft = *net;
    string error;
    if (!readStop(&draft, "待插入站点的编号", &stop, error)) return stopInput(error);
    if (!ask("前一站到插入站（分钟）", left)) return Screen::Home;
    if (p + 1 < line.count && !ask("插入站到后一站（分钟）", right)) return Screen::Home;
    if (!extendLine(&draft, id, after, stop, left, right, &error))
        return stopInput(error + " 原线路保持不变。");
    *net = std::move(draft);
    if (redraw) heading(actions[2], net->lines[i].name);
    message(to_string(id) + "号线已更新。", ui::mint);
    showNetwork(net, cout);
    return Screen::Result;
}

Screen query(const Network* net, Engine engine, int choice) {
    listIds(net);
    int a, b;
    if (!ask("起点编号  终点编号（空格分隔）", a, b)) return Screen::Home;
    int from = stationIndex(net, a), to = stationIndex(net, b);
    if (from < 0 || to < 0) return stopInput("站点不存在。");
    if (redraw) heading(actions[choice], algorithm(engine));
    cout << "\n    " << ui::bold << ui::station(net->stations[from])
         << "  →  " << ui::station(net->stations[to]) << ui::reset << '\n';
    if (choice == 6) {
        compareRoute(net, a, b, engine, cout);
        return Screen::Result;
    }
    Route route;
    int success = choice == 4 ? minTransfer(net, a, b, engine, &route)
                              : minTime(net, a, b, engine, &route);
    if (success) printRoute(net, route, cout);
    else message("两站之间暂无可达路径", ui::gold);
    return Screen::Result;
}

void ranking(const Network* net, bool hubs) {
    Ranking rows[MAX_STATIONS]{};
    int count;
    if (hubs) hubStat(net, rows, &count);
    else flowStat(net, rows, &count);
    cout << '\n';
    message(hubs ? "枢纽站排名  /  按连接边数取前 10" : "客流热度  /  按客流量降序", ui::gold);
    message("名次    连接边    线路数    客流(人次)    站点", ui::muted);
    for (int i = 0; i < count; ++i) {
        const Ranking& row = rows[i];
        cout << (i < 3 ? ui::gold : ui::muted) << std::setw(8) << i + 1 << ui::reset
             << (hubs ? ui::mint : ui::reset) << std::setw(10) << row.degree << ui::reset
             << std::setw(10) << row.lineCount << (hubs ? ui::reset : ui::mint)
             << std::setw(14) << row.flow << ui::reset
             << "    " << ui::station(net->stations[stationIndex(net, row.id)]) << '\n';
    }
}

Screen inputFlow(Network* net) {
    cout << '\n';
    message("重复录入会更新原值。输入 0 查看最新排名。", ui::muted);
    string text;
    while (readLine("站点编号  客流量", text)) {
        if (text == "0") break;
        if (text == "q" || text == "Q") return Screen::Home;
        std::istringstream input(text);
        int id, flow;
        if ((input >> id >> flow) && finished(input) && recordFlow(net, id, flow))
            message("客流已更新。", ui::mint);
        else message("请填写已有站点的编号和非负整数客流量。");
    }
    if (redraw) heading(actions[7], "共 " + to_string(net->stationCount) + " 个站点");
    ranking(net, false);
    return Screen::Result;
}

void checkNetwork(const Network* net) {
    Components c;
    connectivity(net, &c);
    cout << "\n    " << (c.count == 1 ? ui::mint : ui::gold)
         << (c.count == 1 ? "全网连通" : "路网未完全连通") << ui::reset
         << "    连通分量 " << c.count << " 个    孤立站 " << c.isolatedCount << " 个\n\n";
    for (int i = 0; i < c.count; ++i)
        cout << "    分量 " << i + 1 << "    " << ui::blue << c.sizes[i] << " 站" << ui::reset << '\n';
    for (int i = 0; i < c.isolatedCount; ++i) {
        int id = c.isolated[i];
        cout << "    " << ui::gold << "未接入    " << ui::reset
             << ui::station(net->stations[stationIndex(net, id)]) << '\n';
    }
}
} // namespace

void prepareConsole() {
#ifdef _WIN32
    DWORD mode;
    interactive = GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &mode) != 0;
    oldOutput = GetConsoleOutputCP();
    if (oldOutput && SetConsoleOutputCP(CP_UTF8))
        std::atexit([] { SetConsoleOutputCP(oldOutput); });
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    redraw = interactive && GetConsoleMode(output, &oldMode) &&
             SetConsoleMode(output, oldMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    if (redraw) std::atexit([] { SetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), oldMode); });
    ui::setColor(redraw && !GetEnvironmentVariableW(L"NO_COLOR", nullptr, 0));
#else
    interactive = isatty(STDIN_FILENO);
    const char* term = std::getenv("TERM");
    redraw = interactive && isatty(STDOUT_FILENO) && term && string(term) != "dumb";
    ui::setColor(redraw && !std::getenv("NO_COLOR"));
#endif
}

// 结果留在当前页。直接输编号可以连做多次查询，回车才重新展开菜单。
int menu(const Network* net, Engine engine, Screen screen) {
    if (screen == Screen::Result) {
        cout << '\n';
        ui::rule(cout);
        message("回车  主菜单      1-11  直接选择功能      0  退出", ui::muted);
    } else {
        home(net, engine, screen == Screen::Demo);
    }
    string text;
    while (readLine("功能编号", text)) {
        bool quit = text == "q" || text == "Q";
        if (screen == Screen::Result && (text.empty() || quit)) {
            screen = Screen::Home;
            home(net, engine, false);
            continue;
        }
        if (quit) return 0;
        std::istringstream input(text);
        int choice;
        if (!(input >> choice) || !finished(input)) message("格式不符，请输入功能编号。");
        else if (choice < 0 || choice > 11) message("请使用菜单中的编号 0-11。");
        else return choice;
    }
    return 0;
}

Screen dispatch(int choice, Network* net, Engine* engine) {
    string detail;
    if (choice >= 4 && choice <= 6) detail = algorithm(*engine) + "    /    ";
    if (choice <= 7) detail += "q 返回主菜单";
    else if (choice <= 9) detail = "共 " + to_string(net->stationCount) + " 个站点";
    else if (choice == 11) detail = "朴素与堆优化 Dijkstra";
    heading(actions[choice], detail);
    if (choice >= 2 && choice <= 9 && net->stationCount == 0)
        return stopInput("暂无站点，请先选择 1 录入。");
    switch (choice) {
    case 1: return inputLine(net);
    case 2: return insertStop(net);
    case 3: {
        showNetwork(net, cout);
        cout << '\n';
        int id;
        if (!ask("站点编号", id)) return Screen::Home;
        if (redraw) heading(actions[3], "站点编号 " + to_string(id));
        if (!showStation(net, id, cout)) message("站点不存在。");
        break;
    }
    case 4: case 5: case 6: return query(net, *engine, choice);
    case 7: ranking(net, false); return inputFlow(net);
    case 8: ranking(net, true); break;
    case 9: checkNetwork(net); break;
    case 10:
        *engine = (*engine == Engine::Heap) ? Engine::Scan : Engine::Heap;
        message("当前使用" + algorithm(*engine), ui::mint);
        break;
    case 11: benchmark(cout); break;
    }
    return Screen::Result;
}
