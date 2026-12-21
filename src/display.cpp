#include "display.h"
#include <algorithm>
#include <iostream>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <sys/ioctl.h>
#include <unistd.h>
#endif

namespace ui {
namespace {
bool color = false;
constexpr Style lines[MAX_LINES] = {
    mint, blue, gold, {"1;38;2;201;162;255"}, {"1;38;2;249;146;181"},
    {"1;38;2;174;221;122"}, {"1;38;2;99;205;244"}, {"1;38;2;255;151;101"},
    {"1;38;2;222;173;229"}, {"1;38;2;232;214;128"}
};
}

void setColor(bool enabled) { color = enabled; }

std::ostream& operator<<(std::ostream& out, Style style) {
    if (color && &out == &std::cout) out << "\033[" << style.code << 'm';
    return out;
}

int width() {
    int columns = 80;
#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFO info;
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &info))
        columns = info.srWindow.Right - info.srWindow.Left + 1;
#else
    winsize info{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &info) == 0 && info.ws_col)
        columns = info.ws_col;
#endif
    return std::clamp(columns - 4, 24, 72);
}

// UTF-8 字节数和终端列数不同。中文站名按双列，拉丁字母、数字按单列。
int cells(std::string_view text) {
    int n = 0;
    for (unsigned char c : text) {
        if ((c & 0xc0) == 0x80) continue;
        n += c >= 0xe3 ? 2 : 1;
    }
    return n;
}

std::string pad(std::string_view text, int columns) {
    return std::string(std::max(1, columns - cells(text)), ' ');
}

void rule(std::ostream& out) {
    out << "  " << Style{"38;2;83;104;124"};
    const int n = width();
    for (int i = 0; i < n; ++i) out << "─";
    out << reset << '\n';
}

std::string station(const Station& s) {
    return "[" + std::to_string(s.id) + "]" + s.name;
}

void track(std::ostream& out, const Network* net, const Line& line,
           const int* stops, const int* minutes, size_t count, bool directed) {
    const Style ink = lines[line.id - 1];
    const int limit = width();
    const int indent = trackIndent(limit);
    const std::string label = std::to_string(line.id) + "号线  " + line.name;
    out << "    " << ink << label << reset;
    if (cells(label) + 2 >= indent) out << '\n' << std::string(indent + 2, ' ');
    else out << pad(label, indent - 2);
    int column = indent;
    for (size_t i = 0; i < count; ++i) {
        const auto name = station(net->stations[stops[i]]);
        const auto link = i ? " ─ " + std::to_string(minutes[i - 1]) +
                                  (directed ? "分 → " : "分 ─ ") : "";
        const int length = cells(link) + cells(name);
        if (column + length > limit) {
            column = std::max(0, std::min(indent, limit - length));
            out << '\n' << std::string(column + 2, ' ');
        }
        if (i) out << ink << link << reset;
        out << name;
        column += length;
    }
    out << '\n';
}
} // namespace ui
