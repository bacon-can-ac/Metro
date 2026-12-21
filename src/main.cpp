#include "console.h"
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    prepareConsole();
    Network net;
    Engine engine = Engine::Heap;
    Screen screen = Screen::Home;
    if (argc == 2 && std::string(argv[1]) == "--benchmark")
        return benchmark(std::cout) ? 0 : 1;
    if (argc == 2 && std::string(argv[1]) == "--demo") {
        net = sampleNetwork();
        screen = Screen::Demo;
    } else if (argc != 1) {
        std::cerr << "用法：Metro [--demo | --benchmark]\n";
        return 1;
    }
    while (true) {
        int choice = menu(&net, engine, screen);
        if (choice == 0) break;
        screen = dispatch(choice, &net, &engine);
    }
    return 0;
}
