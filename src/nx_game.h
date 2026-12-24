#pragma once
#include <string>
namespace nxp {
enum class GameFile { Ok, Missing, Damaged, OtherVersion, NotMapped };
GameFile game_file_look(const std::string &path); // quick: is it there, whole and for this version?
GameFile game_file_load(const std::string &path); // reads it and maps it as code
}
