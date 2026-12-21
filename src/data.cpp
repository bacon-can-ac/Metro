#include "metro.h"
#include <stdexcept>

// 仅供 --demo、测试和换乘折算实验使用。正常启动由用户录入。
Network sampleNetwork() {
    Network net;
    std::string error;
    const char* names[] = {"A", "B", "C", "D", "E", "F", "G"};
    for (int i = 0; i < 7; ++i) {
        if (!addStation(&net, i + 1, names[i], &error)) throw std::logic_error(error);
    }
    // 1 号线 A--5--B--5--D，2 号线 A--2--C，3 号线 C--4--D
    // 4 号线 E--3--F，G 为孤立站。
    const int s1[] = {1, 2, 4}, t1[] = {5, 5};
    const int s2[] = {1, 3},    t2[] = {2};
    const int s3[] = {3, 4},    t3[] = {4};
    const int s4[] = {5, 6},    t4[] = {3};
    if (!initLine(&net, 1, "东西线", 3, s1, t1, &error) ||
        !initLine(&net, 2, "北线", 2, s2, t2, &error) ||
        !initLine(&net, 3, "东线", 2, s3, t3, &error) ||
        !initLine(&net, 4, "支线", 2, s4, t4, &error))
        throw std::logic_error(error);
    return net;
}
