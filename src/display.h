#pragma once
#include "metro.h"
#include <string_view>

// 控制台、线路总览和查询结果共用的显示规则。
namespace ui {
struct Style { const char* code; };
inline constexpr Style reset{"0"}, bold{"1"}, muted{"38;2;151;166;186"};
inline constexpr Style mint{"1;38;2;80;220;192"}, blue{"1;38;2;135;183;255"};
inline constexpr Style gold{"1;38;2;255;193;109"}, error{"1;38;2;255;134;128"};
inline constexpr Style logo{"1;38;2;10;36;45;48;2;80;220;192"};

void setColor(bool enabled);
std::ostream& operator<<(std::ostream& out, Style style);
int width();
int cells(std::string_view text);
std::string pad(std::string_view text, int columns);
void rule(std::ostream& out);
std::string station(const Station& s);

// 线路名称与站序分栏，窄屏时站序另起一行。
inline int trackIndent(int columns) { return columns >= 60 ? 20 : 4; }
// stops 使用内部站点下标，minutes 记录相邻两站间的分钟数。
void track(std::ostream& out, const Network* net, const Line& line,
           const int* stops, const int* minutes, std::size_t count, bool directed);
} // namespace ui
