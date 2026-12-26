#pragma once
#include <string>
namespace nxp {
int screen_open(const std::string &dir, const std::string &options, int game, const char *version); // the language, or -1: no start screen
bool screen_run(); // true: play
bool screen_up();
int screen_language();
void screen_problem(const std::string &title, const std::string &text);
void screen_close();
}
