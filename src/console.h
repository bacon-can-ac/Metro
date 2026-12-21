#pragma once
#include "metro.h"

enum class Screen { Home, Demo, Result };

void prepareConsole();
int menu(const Network* net, Engine engine, Screen screen);
Screen dispatch(int choice, Network* net, Engine* engine);
