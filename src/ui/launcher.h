// The screen before the game: Play, Options, Controls, Credits, Exit. launcher.cpp draws and decides; the console's side
// (window, controller, files) is launcher_nx.cpp, and preview.cpp stands in for it on a PC.
#pragma once
#include <cstdint>
#include <string>
namespace launcher {
enum Button : uint32_t { A = 1, B = 2, X = 4, Y = 8, Plus = 16, Up = 32, Down = 64, Left = 128, Right = 256 };
struct Host { // what launcher.cpp needs from the outside
    virtual uint32_t *begin(int &stride) = 0; // the next picture's pixels, W x H; null: no window
    virtual void end() = 0;                   // shows it, waiting for the screen
    virtual uint32_t pressed() = 0;           // Buttons that went down since the last call (held directions repeat)
    virtual bool alive() = 0;                 // false: the console wants the program to end
    virtual uint64_t now_ns() = 0;
    // the version check, which is off until the player turns it on (nx_update.h)
    virtual void look() {}                    // starts it, once
    virtual int news(std::string &, std::string *) { return 0; } // 0 nothing yet, 1 looking, 2 up to date, 3 a newer one (its version; en, es, fr), 4 no answer
    virtual ~Host() = default;
};
struct Setup {
    int game = 1;              // 1 or 2
    std::string options;       // data/vitart_options.ini
    std::string seen;          // which messages were shown (a small file)
    int console_language = 0;  // 0 English, 1 Spanish, 2 French
    std::string version;
};
bool open(Host &h, const Setup &s);
void set(const char *key, const char *value); // an option, after open()
int language();                             // 0 English, 1 Spanish, 2 French, after the options
bool run();                                 // true: play; false: leave
void loading(float share, const char *what); // one picture of the loading page; what: "code", "shaders", "start"
void problem(const std::string &title, const std::string &text); // until + or B
void fade();                                // to black, before the window goes to the game
void close();                               // the memory
}
