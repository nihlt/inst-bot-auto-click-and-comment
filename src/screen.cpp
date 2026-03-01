#include <iostream>
#include <windows.h>
#include "bot_logic.h"

int main() {
    std::cout << "--- smart insta bot ---\n";
    std::cout << "press ctrl+c to stop.\n\n";

    InstaBot bot;
    bot.Start();

    return 0;
}
