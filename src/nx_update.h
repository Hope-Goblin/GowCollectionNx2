// Is there a newer version of the port? Only asked when the player turned it on. It reads one small text file, latest.txt,
// from the project's page and downloads nothing else. The parts without a console in them are here, so that a PC can test them.
#pragma once
#include <cstdlib>
#include <cstring>
#include <string>
namespace update {
enum State { Off, Looking, Same, Newer, Failed };
struct News { std::string version, what[3]; }; // what is new, in English, Spanish and French
constexpr const char *kHost = "raw.githubusercontent.com";
constexpr const char *kPath = "/hopegoblin-cr/GowCollectionNx2/main/latest.txt";

inline bool version_ok(const std::string &v) { // digits and dots, short: nothing else from the outside is shown as a version
    if (v.empty() || v.size() > 12 || v[0] == '.' || v.back() == '.') return false;
    for (char c : v) if (!(c >= '0' && c <= '9') && c != '.') return false;
    return v.find("..") == std::string::npos;
}
inline int compare(const std::string &a, const std::string &b) { // by its numbers: 1.10 comes after 1.9
    const char *p = a.c_str(), *q = b.c_str();
    while (*p || *q) {
        char *e = const_cast<char *>(p), *f = const_cast<char *>(q);
        const long x = *p ? std::strtol(p, &e, 10) : 0, y = *q ? std::strtol(q, &f, 10) : 0;
        if (x != y) return x < y ? -1 : 1;
        p = *e == '.' ? e + 1 : e, q = *f == '.' ? f + 1 : f;
    }
    return 0;
}
inline std::string clean(std::string s) { // one line of plain text that fits
    size_t cut = s.size();
    for (size_t i = 0; i < s.size(); i++) if ((unsigned char)s[i] < 32 || s[i] == 127) { cut = i; break; }
    s.resize(cut);
    if (s.size() > 160) { size_t n = 160; while (n && ((unsigned char)s[n] & 0xC0) == 0x80) n--; s.resize(n); } // never half a letter
    return s;
}
inline bool parse(const std::string &body, News &n) {
    size_t at = 0;
    bool first = true;
    while (at < body.size()) {
        size_t e = body.find('\n', at);
        if (e == std::string::npos) e = body.size();
        std::string l = body.substr(at, e - at);
        at = e + 1;
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
        if (first) { if (!version_ok(l)) return false; n.version = l, first = false; continue; }
        static const char *const k[3] = {"en=", "es=", "fr="};
        for (int i = 0; i < 3; i++) if (!l.compare(0, 3, k[i])) n.what[i] = clean(l.substr(3));
    }
    return !first;
}
inline bool answer(const std::string &all, std::string &body) { // an HTTP/1.0 answer, whole
    if (all.compare(0, 7, "HTTP/1.") || all.size() < 12 || all.compare(8, 4, " 200")) return false;
    const size_t h = all.find("\r\n\r\n");
    if (h == std::string::npos) return false;
    body = all.substr(h + 4);
    return true;
}
void start(const std::string &dir, const char *mine); // dir: where the guard file goes
void leave();                                         // the game starts: whatever is still going on no longer matters
State state();
const News &news();                                   // once state() is Newer
bool stopped_last_time(const std::string &dir);       // the check before this one never came back
}
