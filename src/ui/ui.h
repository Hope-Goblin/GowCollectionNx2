// The start screen's drawing: text, plates, particles and the two-light backdrop, all on the CPU into 0xAABBGGRR pixels.
// Knows nothing about the console, so the same file draws the previews on a PC (preview.cpp).
#pragma once
#include <cstdint>
#include <string>
#include <vector>
namespace ui {
constexpr int W = 1920, H = 1080;
constexpr uint32_t rgb(uint32_t r, uint32_t g, uint32_t b) { return b << 16 | g << 8 | r; }
struct Theme { // one per game
    uint32_t light, metal_top, metal_bottom, accent, accent_edge, line, spark;
};
extern const Theme kTheme[2];
constexpr uint32_t kText = rgb(238, 229, 212), kSoft = rgb(178, 166, 150), kDim = rgb(122, 112, 102), kWarn = rgb(242, 122, 88);
enum Font { Title, Head, Body, Strong, fonts };

bool init(); // the letters
int width(Font f, int px, const std::string &s);
// one line on any opaque picture of w x h pixels, whatever its channel order; for the trophy notice
void text_on(uint32_t *px, int w, int h, Font f, int size, int x, int y, uint32_t c, const std::string &s);

// A see-through page (premultiplied), drawn when something changes and laid over the moving picture on every frame.
struct Page {
    std::vector<uint32_t> px;
    std::vector<int> from, to; // what each row holds
    Page();
    void clear();
    void rect(int x, int y, int w, int h, uint32_t c, int a);
    void plate(int x, int y, int w, int h, int a);                // a dark panel whose right side fades away
    void card(int x, int y, int w, int h, uint32_t edge);         // a framed panel
    void frame(int x, int y, int w, int h, uint32_t c, int a);
    void diamond(int x, int y, int r, uint32_t c);
    void arrow(int x, int y, int r, bool right, uint32_t c);
    void meander(int x, int y, int w, int unit, uint32_t c, int a); // a Greek key border, 7 units tall
    int text(Font f, int px, int x, int y, uint32_t c, const std::string &s, int a = 255);
    int text_right(Font f, int px, int right, int y, uint32_t c, const std::string &s);
    int metal(Font f, int px, int x, int y, uint32_t top, uint32_t bottom, const std::string &s); // two tones and a shadow
    int wrap(Font f, int px, int x, int y, int w, int line, uint32_t c, const std::string &s);     // returns the next baseline
    int button(int x, int y, const std::string &b, const std::string &what);                       // a controller button and what it does
private:
    void put(int x, int y, uint32_t c, int a);
    int run(Font f, int px, int x, int y, uint32_t top, uint32_t bottom, int a, const std::string &s);
    void touch(int y, int x0, int x1);
};

// The moving picture behind everything.
class Backdrop {
public:
    bool load(int game); // the two pictures inside the program
    void step(float seconds);
    void draw(uint32_t *out, int stride, float shown); // shown 0..1: the fade from black
private:
    int game_ = 0;
    std::vector<uint32_t> a_, b_; // the usual light; lightning, or the threads alight
    float time_ = 0, next_ = 3.5f, flash_ = -1, k_ = 0;
    struct Spark { float x, y, vx, vy, size, life, total; };
    std::vector<Spark> sparks_;
    struct Drop { float x, y, v, len, a; };
    std::vector<Drop> rain_;
};
void lay(uint32_t *out, int stride, const Page &p, float alpha); // a page over the picture
void slab(uint32_t *out, int stride, float x, float y, int w, int h, const Theme &t, float alpha); // behind the chosen line
}
