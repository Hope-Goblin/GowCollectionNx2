#include "launcher.h"
#include "ui.h"
#include "deeds.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>
namespace launcher {
using namespace ui;
namespace {
Host *g_h;
Setup g_s;
const Theme *g_t;
std::unique_ptr<Backdrop> g_back;
std::unique_ptr<Page> g_page;
float g_shown = 0, g_page_a = 0, g_slab_y = 0, g_slab_to = 0, g_slab_x = 0;
int g_slab_w = 0;
bool g_slab = false;
uint64_t g_last = 0;
int g_lang = 0, g_deed = 0;
constexpr int L = 150; // the left margin

const char *tr(const char *en, const char *es, const char *fr) { return g_lang == 1 ? es : g_lang == 2 ? fr : en; }

// ---------------------------------------------------------------- options: lines of the game's own ini, the rest untouched
std::vector<std::string> g_ini;
void ini_read() {
    g_ini.clear();
    if (std::FILE *f = std::fopen(g_s.options.c_str(), "r")) {
        char l[1024];
        while (std::fgets(l, sizeof l, f)) {
            std::string s = l;
            while (!s.empty() && (unsigned char)s.back() <= 32) s.pop_back();
            if (!s.empty()) g_ini.push_back(s);
        }
        std::fclose(f);
    }
}
std::string ini_get(const std::string &k, const std::string &def) {
    for (const std::string &l : g_ini) if (!l.compare(0, k.size() + 1, k + "=")) return l.substr(k.size() + 1);
    return def;
}
void ini_set(const std::string &k, const std::string &v) { // an empty value takes the line out
    for (size_t i = 0; i < g_ini.size(); i++)
        if (!g_ini[i].compare(0, k.size() + 1, k + "=")) {
            if (v.empty()) g_ini.erase(g_ini.begin() + (long)i); else g_ini[i] = k + "=" + v;
            return;
        }
    if (!v.empty()) g_ini.push_back(k + "=" + v);
}
bool ini_write() {
    std::string all;
    for (const std::string &l : g_ini) all += l + "\n";
    std::FILE *f = std::fopen(g_s.options.c_str(), "w");
    if (!f) return false;
    const bool ok = std::fwrite(all.data(), 1, all.size(), f) == all.size();
    return std::fclose(f) == 0 && ok;
}
struct Choice { const char *value; const char *name[3]; };
struct Option { const char *key; const char *name[3]; const char *help[3]; int def; std::vector<Choice> is; };
const std::vector<Option> &options() {
    static const Choice off = {"0", {"Off", "No", "Non"}}, on = {"1", {"On", "Sí", "Oui"}};
    static const std::vector<Option> o = {
        {"language", {"Language", "Idioma", "Langue"},
         {"The language of this screen and of the game's texts.", "El idioma de esta pantalla y de los textos del juego.", "La langue de cet écran et des textes du jeu."}, 0,
         {{"", {"Same as the console", "Igual que la consola", "Comme la console"}}, {"en", {"English", "English", "English"}}, {"es", {"Español", "Español", "Español"}}, {"fr", {"Français", "Français", "Français"}}}},
        {"resolution", {"Resolution", "Resolución", "Résolution"},
         {"Auto keeps the pace steady: it moves between 720 and 1440 lines as the scene gets heavier or lighter.",
          "Auto mantiene el ritmo: se mueve entre 720 y 1440 líneas según lo pesada que sea la escena.",
          "Auto garde un rythme stable : entre 720 et 1440 lignes selon le poids de la scène."}, 0,
         {{"1", {"Auto", "Auto", "Auto"}}, {"2", {"1080p", "1080p", "1080p"}}, {"3", {"1440p", "1440p", "1440p"}}, {"4", {"4K", "4K", "4K"}}}},
        {"fps", {"Frame rate", "Cuadros por segundo", "Images par seconde"},
         {"60 is the smoothest. 30 leaves the console more room at high resolutions.", "60 es lo más fluido. 30 le deja más margen a la consola en resoluciones altas.",
          "60 est le plus fluide. 30 laisse plus de marge à la console en haute résolution."}, 0,
         {{"60", {"60", "60", "60"}}, {"30", {"30", "30", "30"}}}},
        // (the key is the runtime's: its "display mode" line became anti-aliasing here)
        {"borderless", {"Edge smoothing", "Suavizado de bordes", "Lissage des bords"},
         {"Softens jagged edges (FXAA). It helps most at the lower resolutions.", "Suaviza los bordes dentados (FXAA). Ayuda más en las resoluciones bajas.",
          "Adoucit les bords crénelés (FXAA). Surtout utile en basse résolution."}, 0, {off, on}},
        {"enemy_health_bars", {"Enemy health bars", "Vida de los enemigos", "Vie des ennemis"},
         {"A small bar over each enemy. The original game has none.", "Una barra pequeña sobre cada enemigo. El juego original no la tiene.", "Une petite barre au-dessus de chaque ennemi. Le jeu d'origine n'en a pas."}, 0, {off, on}},
        {"auto_qte", {"Automatic finishers", "Remates automáticos", "Coups de grâce automatiques"},
         {"The button sequences of the finishing moves press themselves.", "Las secuencias de botones de los remates se hacen solas.", "Les séquences de touches des coups de grâce se font toutes seules."}, 0, {off, on}},
        {"update_check", {"Look for new versions", "Buscar versiones nuevas", "Chercher les mises à jour"},
         {"Asks GitHub at each start if there is a newer version of this port. It only tells you: nothing is downloaded.",
          "Pregunta a GitHub en cada inicio si hay una versión más nueva de este port. Solo te avisa: no descarga nada.",
          "Demande à GitHub à chaque démarrage s'il existe une version plus récente. Il prévient seulement : rien n'est téléchargé."}, 0, {off, on}},
        {"fps_counter", {"FPS counter", "Contador de FPS", "Compteur de FPS"},
         {"Shows the frame rate in a corner of the game.", "Muestra los cuadros por segundo en una esquina del juego.", "Affiche les images par seconde dans un coin du jeu."}, 0, {off, on}},
    };
    return o;
}
int g_news = 0;
std::string g_new, g_what[3];
void news_now() { // the check is the player's choice; its answer appears when it comes
    if (ini_get("update_check", "0") != "1") { g_news = 0; return; }
    g_h->look(), g_news = g_h->news(g_new, g_what);
}
int option_at(const Option &o) {
    std::string v = ini_get(o.key, "");
    if (!std::strcmp(o.key, "resolution") && (v.empty() || v == "0")) v = "1";
    for (size_t i = 0; i < o.is.size(); i++) if (v == o.is[i].value) return (int)i;
    return o.def;
}
void language_now() {
    const std::string v = ini_get("language", "");
    g_lang = v == "es" ? 1 : v == "fr" ? 2 : v == "en" ? 0 : g_s.console_language;
}

// ---------------------------------------------------------------- the messages
uint32_t g_rand;
uint32_t rnd() { g_rand ^= g_rand << 13, g_rand ^= g_rand >> 17, g_rand ^= g_rand << 5; return g_rand; }
int deed_next(int avoid) { // one not shown yet; when all were, the list starts again
    uint32_t seen = 0;
    if (std::FILE *f = std::fopen(g_s.seen.c_str(), "r")) { if (std::fscanf(f, "%x", &seen) != 1) seen = 0; std::fclose(f); }
    constexpr uint32_t all = (1u << deeds::kCount) - 1;
    if ((seen & all) == all) seen = avoid >= 0 ? 1u << avoid : 0;
    int k = (int)(rnd() % deeds::kCount);
    while (seen >> k & 1) k = (k + 1) % deeds::kCount;
    if (std::FILE *f = std::fopen(g_s.seen.c_str(), "w")) std::fprintf(f, "%x\n", seen | 1u << k), std::fclose(f);
    return k;
}

// ---------------------------------------------------------------- a picture
bool show() {
    int stride = 0;
    uint32_t *out = g_h->begin(stride);
    if (!out) return false;
    const uint64_t t = g_h->now_ns();
    const float dt = g_last ? std::min(0.1f, (float)(t - g_last) / 1e9f) : 0.016f;
    g_last = t;
    g_shown = std::min(1.f, g_shown + dt * 1.8f), g_page_a = std::min(1.f, g_page_a + dt * 5.f);
    g_back->step(dt), g_back->draw(out, stride, g_shown);
    if (g_slab) {
        if (g_slab_y < 0) g_slab_y = g_slab_to;
        g_slab_y += (g_slab_to - g_slab_y) * (1 - std::exp(-dt * 20));
        slab(out, stride, g_slab_x, g_slab_y, g_slab_w, 70, *g_t, g_shown * g_page_a);
    }
    lay(out, stride, *g_page, g_shown * g_page_a);
    g_h->end();
    return true;
}
void slab_at(int x, int y, int w) { g_slab = true, g_slab_x = (float)x, g_slab_to = (float)y, g_slab_w = w; }
void footer(std::initializer_list<std::pair<const char *, const char *>> b) {
    Page &p = *g_page;
    p.meander(L, H - 134, W - 2 * L, 2, g_t->line, 150);
    int x = L;
    for (auto &[k, what] : b) x = p.button(x, H - 66, k, what);
    p.text_right(Body, 24, W - L, H - 66, kSoft, g_s.version);
}
int heading(const char *s) {
    Page &p = *g_page;
    p.plate(0, 0, 1460, H, 172);
    p.metal(Title, 70, L - 3, 168, g_t->metal_top, g_t->metal_bottom, s);
    p.rect(L + 14, 200, 940, 1, g_t->line, 230), p.diamond(L, 200, 7, g_t->accent_edge);
    return 250;
}

enum { Main, Options, Controls, Credits };
int g_at = Main, g_pick = 0, g_opt = 0;
constexpr int kMain = 5;

void paint_main() {
    Page &p = *g_page;
    p.plate(0, 0, 900, H, 80);
    p.meander(L, 118, 224, 2, g_t->line, 190);
    const int end = p.metal(Title, 108, L - 5, 256, g_t->metal_top, g_t->metal_bottom, "GOD OF WAR");
    if (g_s.game == 2) p.metal(Title, 108, end + 34, 256, g_t->metal_top, g_t->metal_bottom, "II");
    p.diamond(L, 306, 7, g_t->accent_edge), p.rect(L + 14, 306, 610, 1, g_t->line, 230);
    p.text(Body, 31, L, 354, kSoft, tr("The HD Collection, running natively on Nintendo Switch 2", "La HD Collection, nativa en Nintendo Switch 2", "La HD Collection, native sur Nintendo Switch 2"));
    if (g_news == 3) {
        constexpr int nw = 640, nx = W - L - nw;
        const std::string t = std::string(tr("Version ", "Versión ", "Version ")) + g_new + tr(" is available", " disponible", " disponible"), &w = g_what[g_lang].empty() ? g_what[0] : g_what[g_lang];
        int n = 0;
        if (!w.empty()) { Page *m = new Page; n = m->wrap(Body, 27, 0, 0, nw - 80, 36, kText, w) / 36; delete m; }
        p.card(nx, 96, nw, 88 + n * 36 + (n ? 8 : 0), g_t->line);
        p.text(Head, 28, nx + 40, 96 + 54, g_t->light, t);
        if (n) p.wrap(Body, 27, nx + 40, 96 + 96, nw - 80, 36, kText, w);
    }
    const char *const name[kMain] = {tr("Play", "Jugar", "Jouer"), tr("Options", "Opciones", "Options"), tr("Controls", "Controles", "Commandes"),
                                     tr("Credits", "Créditos", "Crédits"), tr("Exit", "Salir", "Quitter")};
    for (int i = 0; i < kMain; i++) {
        const int y = 424 + i * 84;
        if (i == g_pick) slab_at(L - 32, y, 640);
        p.text(Head, i == g_pick ? 48 : 44, L, y + 51, i == g_pick ? rgb(255, 246, 226) : kSoft, name[i]);
    }
    // the message
    const int cw = 640, cx = W - L - cw, tx = cx + 40, tw = cw - 80;
    int lines = 0; // measured first: the card grows upward
    { Page *m = new Page; lines = (m->wrap(Body, 33, 0, 0, tw, 43, kText, deeds::kDeed[g_deed][g_lang])) / 43; delete m; }
    const int ch = 108 + lines * 43, cy = H - 172 - ch;
    p.card(cx, cy, cw, ch, g_t->line);
    p.text(Head, 28, tx, cy + 56, g_t->light, deeds::kLead[g_lang]);
    p.wrap(Body, 33, tx, cy + 106, tw, 43, kText, deeds::kDeed[g_deed][g_lang]);
    footer({{"A", tr("Select", "Elegir", "Choisir")}, {"Y", tr("Another idea", "Otra idea", "Une autre idée")}, {"+", tr("Exit", "Salir", "Quitter")}});
}
void paint_options() {
    Page &p = *g_page;
    int y = heading(tr("Options", "Opciones", "Options"));
    const auto &o = options();
    for (int i = 0; i <= (int)o.size(); i++, y += 64) {
        const bool sel = i == g_opt;
        if (sel) slab_at(L - 32, y, 1060);
        if (i == (int)o.size()) {
            p.text(Strong, 33, L, y + 46, sel ? rgb(255, 246, 226) : kSoft, tr("Back to the defaults", "Valores originales", "Revenir aux réglages d'origine"));
            break;
        }
        const int at = option_at(o[i]);
        p.text(Strong, 33, L, y + 46, sel ? rgb(255, 246, 226) : kSoft, o[i].name[g_lang]);
        const char *v = o[i].is[at].name[g_lang];
        constexpr int mid = L + 780;
        p.text(Body, 33, mid - width(Body, 33, v) / 2, y + 46, sel ? kText : kSoft, v);
        if (sel) {
            if (at > 0) p.arrow(mid - 172, y + 35, 11, false, g_t->accent_edge);
            if (at + 1 < (int)o[i].is.size()) p.arrow(mid + 172, y + 35, 11, true, g_t->accent_edge);
        }
    }
    y = H - 196;
    p.wrap(Body, 29, L, y, 1000, 38, kSoft, g_opt < (int)o.size() ? (std::strcmp(o[g_opt].key, "update_check") || !g_news ? std::string(o[g_opt].help[g_lang])
            : g_news == 1 ? tr("Looking...", "Buscando...", "Recherche...") : g_news == 2 ? tr("You have the newest version.", "Tienes la versión más nueva.", "Tu as la version la plus récente.")
            : g_news == 3 ? std::string(tr("There is a newer version: ", "Hay una versión más nueva: ", "Il existe une version plus récente : ")) + g_new
            : tr("GitHub did not answer. It will try again at the next start.", "GitHub no respondió. Lo intentará de nuevo en el próximo inicio.", "GitHub n'a pas répondu. Nouvel essai au prochain démarrage."))
        : tr("Everything on this page as it came. Saved games are not touched.", "Todo en esta página como vino. Las partidas guardadas no se tocan.", "Toute cette page comme à l'origine. Les parties enregistrées ne changent pas."));
    footer({{"<>", tr("Change", "Cambiar", "Modifier")}, {"B", tr("Back", "Volver", "Retour")}});
}
void paint_controls() {
    Page &p = *g_page;
    int y = heading(tr("Controls", "Controles", "Commandes"));
    g_slab = false;
    const struct { const char *b; const char *t[3]; } r[] = {
        {"L STICK", {"Move", "Moverse", "Se déplacer"}},
        {"R STICK", {"Evade", "Esquivar", "Esquiver"}},
        {"Y", {"Light attack", "Ataque ligero", "Attaque légère"}},
        {"X", {"Heavy attack", "Ataque fuerte", "Attaque puissante"}},
        {"A", {"Grab", "Agarrar", "Saisir"}},
        {"B", {"Jump", "Saltar", "Sauter"}},
        {"L", {"Block", "Bloquear", "Parer"}},
        {"L3 + R3", {"Rage", "Furia", "Rage"}},
        {"+", {"Pause: weapons, saves and the game's own options", "Pausa: armas, partidas y las opciones del juego", "Pause : armes, sauvegardes et options du jeu"}},
    };
    y += 28;
    for (auto &e : r) p.button(L, y + 12, e.b, ""), p.text(Body, 33, L + 200, y + 12, kText, e.t[g_lang]), y += 60;
    p.wrap(Body, 29, L, y + 26, 1000, 38, kSoft,
           tr("These are the usual controls. Everything else, such as magic and chests, is shown on screen with the Switch's own button pictures, and the full list is in the game's own menus.",
              "Estos son los controles de siempre. Lo demás, como la magia y los cofres, aparece en pantalla con los botones de la Switch, y la lista completa está en los menús del juego.",
              "Ce sont les commandes habituelles. Le reste, comme la magie et les coffres, s'affiche à l'écran avec les touches de la Switch, et la liste complète est dans les menus du jeu."));
    footer({{"B", tr("Back", "Volver", "Retour")}});
}
void paint_credits() {
    Page &p = *g_page;
    int y = heading(tr("Credits", "Créditos", "Crédits")) + 34;
    g_slab = false;
    p.text(Body, 31, L, y, kSoft, tr("Nintendo Switch 2 port", "Port para Nintendo Switch 2", "Portage Nintendo Switch 2"));
    p.metal(Head, 58, L - 2, y + 64, g_t->metal_top, g_t->metal_bottom, "Hope Goblin");
    y += 130;
    p.text(Head, 27, L, y, g_t->light, tr("Standing on the work of", "Sobre el trabajo de", "Grâce au travail de")), y += 46;
    const struct { const char *who; const char *t[3]; } r[] = {
        {"Guto Recomp", {"the Nintendo Switch port and its renderer", "el port para Nintendo Switch y su renderizador", "le portage Nintendo Switch et son moteur de rendu"}},
        {"luisxl15", {"the vitaRT runtime, the PC and Android ports", "el runtime vitaRT, los ports de PC y Android", "le runtime vitaRT, les portages PC et Android"}},
        {"soyjxck", {"vitarecomp, from Vita code to C", "vitarecomp, del código de Vita a C", "vitarecomp, du code Vita vers le C"}},
        {"ouncebrew, fincs, devkitPro", {"drako3d, deko3d, uam and the console's libraries", "drako3d, deko3d, uam y las bibliotecas de la consola", "drako3d, deko3d, uam et les bibliothèques de la console"}},
        {"Alex Barney, Sean Barrett", {"LibAtrac9; stb", "LibAtrac9; stb", "LibAtrac9 ; stb"}},
        {"Natanael Gama, Juan Pablo del Peral", {"the Cinzel and Alegreya Sans letters", "las letras Cinzel y Alegreya Sans", "les polices Cinzel et Alegreya Sans"}},
    };
    for (auto &e : r) { const int x = p.text(Strong, 30, L, y, kText, e.who); p.text(Body, 29, x + 18, y, kSoft, e.t[g_lang]), y += 45; }
    p.wrap(Body, 26, L, y + 34, 1040, 35, kSoft,
           tr("God of War was made by Santa Monica Studio and the HD Collection by Bluepoint Games and Sanzaru Games; the names belong to Sony Interactive Entertainment. This is a fan project with no ties to them. It asks for no money and holds nothing of the game: that comes from your own copy.",
              "God of War es obra de Santa Monica Studio y la HD Collection de Bluepoint Games y Sanzaru Games; los nombres pertenecen a Sony Interactive Entertainment. Este es un proyecto de fans sin relación con ellos. No pide dinero ni contiene nada del juego: eso sale de tu propia copia.",
              "God of War est l'œuvre de Santa Monica Studio, et la HD Collection celle de Bluepoint Games et Sanzaru Games ; les noms appartiennent à Sony Interactive Entertainment. Ceci est un projet de fans sans lien avec eux. Il ne demande pas d'argent et ne contient rien du jeu : cela vient de ta propre copie."));
    footer({{"B", tr("Back", "Volver", "Retour")}});
}
void paint() {
    g_page->clear();
    g_slab = false;
    if (g_at == Main) paint_main();
    else if (g_at == Options) paint_options();
    else if (g_at == Controls) paint_controls();
    else paint_credits();
}
void go(int page) { g_at = page, g_page_a = 0.15f, g_slab_y = -1, paint(); }
}

int language() { return g_lang; }
void set(const char *key, const char *value) { ini_set(key, value), ini_write(); }
bool open(Host &h, const Setup &s) {
    g_h = &h, g_s = s, g_t = &kTheme[s.game == 2];
    if (!init()) return false;
    g_rand = (uint32_t)h.now_ns() * 2654435761u | 1;
    std::srand(rnd());
    for (int i = 0; i < 8; i++) rnd();
    g_back = std::make_unique<Backdrop>(), g_page = std::make_unique<Page>();
    g_back->load(s.game);
    ini_read(), language_now();
    g_shown = g_page_a = 0, g_last = 0, g_slab_y = -1;
    return true;
}
bool run() {
    g_deed = deed_next(-1);
    g_pick = 0;
    news_now(), go(Main);
    while (g_h->alive()) {
        if (const int was = g_news; news_now(), g_news != was) paint();
        const uint32_t b = g_h->pressed();
        if (g_at == Main) {
            if (b & Plus) return false;
            if (b & Up) g_pick = (g_pick + kMain - 1) % kMain, paint();
            else if (b & Down) g_pick = (g_pick + 1) % kMain, paint();
            else if (b & Y) g_deed = deed_next(g_deed), paint();
            else if (b & A) {
                if (g_pick == 0) return true;
                if (g_pick == 4) return false;
                go(g_pick);
            }
        } else if (b & (B | Plus)) go(Main);
        else if (g_at == Options) {
            const auto &o = options();
            const int n = (int)o.size() + 1;
            if (b & Up) g_opt = (g_opt + n - 1) % n, paint();
            else if (b & Down) g_opt = (g_opt + 1) % n, paint();
            else if (g_opt == n - 1 && (b & A)) {
                for (const Option &e : o) ini_set(e.key, e.is[e.def].value);
                ini_write(), language_now(), paint();
            } else if (g_opt < n - 1 && (b & (A | Left | Right))) {
                const Option &e = o[g_opt];
                const int m = (int)e.is.size(), at = option_at(e), to = b & Left ? std::max(0, at - 1) : b & Right ? std::min(m - 1, at + 1) : (at + 1) % m;
                if (to != at) ini_set(e.key, e.is[to].value), ini_write(), language_now(), paint();
            }
        }
        if (!show()) return true; // no window: straight to the game
    }
    return false;
}
void loading(float share, const char *what) {
    static float drawn = -1;
    static std::string last;
    share = std::clamp(share, 0.f, 1.f);
    if (drawn < 0 || share < drawn) drawn = std::min(drawn < 0 ? 0 : drawn, share);
    drawn += (share - drawn) * 0.22f;
    if (last != what) last = what;
    Page &p = *g_page;
    p.clear(), g_slab = false;
    p.plate(0, 0, 900, H, 80);
    for (int y = H - 340; y < H; y++) p.rect(0, y, W, 1, 0, std::min(150, (y - H + 340) * 150 / 160)); // the bar and the message stay readable
    p.meander(L, 118, 224, 2, g_t->line, 190);
    const int end = p.metal(Title, 108, L - 5, 256, g_t->metal_top, g_t->metal_bottom, "GOD OF WAR");
    if (g_s.game == 2) p.metal(Title, 108, end + 34, 256, g_t->metal_top, g_t->metal_bottom, "II");
    p.diamond(L, 306, 7, g_t->accent_edge), p.rect(L + 14, 306, 610, 1, g_t->line, 230);
    const char *t = last == "shaders" ? tr("Preparing the shaders", "Preparando los shaders", "Préparation des shaders")
                  : last == "start" ? tr("Opening the game", "Abriendo el juego", "Ouverture du jeu") : tr("Loading", "Cargando", "Chargement");
    constexpr int y = H - 196, w = W - 2 * L;
    p.text(Head, 32, L, y - 26, kText, t);
    p.text_right(Strong, 30, W - L, y - 26, g_t->light, std::to_string((int)(drawn * 100 + 0.5f)) + "%");
    p.rect(L, y, w, 10, 0, 170);
    const int f = (int)(w * drawn);
    p.rect(L, y, f, 10, g_t->accent_edge, 70), p.rect(L, y + 1, f, 8, g_t->accent, 255), p.rect(L, y + 1, f, 2, g_t->accent_edge, 220);
    p.frame(L - 3, y - 3, w + 6, 16, g_t->line, 230);
    p.diamond(L + f, y + 5, 11, g_t->accent_edge);
    p.wrap(Body, 28, L, y + 68, w, 38, kSoft, std::string(deeds::kLead[g_lang]) + " " + deeds::kDeed[g_deed][g_lang]);
    g_page_a = 1;
    show();
}
void problem(const std::string &title, const std::string &text) {
    g_page->clear(), g_slab = false;
    const int y = heading(title.c_str());
    g_page->wrap(Body, 34, L, y + 40, 1010, 46, kText, text);
    footer({{"+", tr("Exit", "Salir", "Quitter")}});
    while (g_h->alive()) {
        if (g_h->pressed() & (Plus | B)) break;
        if (!show()) break;
    }
}
void fade() {
    for (float k = 0.9f; k > 0; k -= 0.12f) {
        g_shown = k, g_page_a = 1, g_last = 0;
        const float keep = g_shown;
        if (!show()) break;
        g_shown = keep;
    }
}
void close() { g_back.reset(), g_page.reset(); }
}
