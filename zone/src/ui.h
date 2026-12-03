// Інтерфейс: HUD, ростер колонії, накази, інвентар (як у Zomboid, для будь-якої людини), крафт, будівництво, карта світу, меню.
#pragma once
#include "render.h"

enum Panel { PN_NONE, PN_INV, PN_CRAFT, PN_BUILD, PN_COLONY, PN_MAP };
enum Screen { SC_TITLE, SC_OCC, SC_PLAY, SC_PAUSE, SC_OVER };

struct UI {
    Renderer* r = nullptr;
    Panel panel = PN_NONE;
    bool help = false, clickUsed = false;
    bool snapCam = false;           // UI попросив центрувати камеру
    int buildSel = -1;              // обрана споруда для розміщення
    int occSel = 0;
    int invOwner = -1;              // чий інвентар показано (cid); -1 — головна людина
    int invTab = 0;                 // 0 речі, 1 здоров'я, 2 навички
    float scroll = 0;
    bool hasSave = false;
    std::string toast; float toastT = 0;
    // контекстне меню предмета
    bool ctxOpen = false; int ctxItem = -1; int ctxOwner = -1; Vector2 ctxPos{0, 0};
    int lastClickCid = -1; float lastClickT = -10;
    std::vector<Rectangle> blocks, prevBlocks;
    bool mouseOnUI() const;

    void begin();               // на початку кадру
    bool over(Rectangle rc) const;
    bool btn(Rectangle rc, const char* label, bool enabled = true, Color col = Color{60, 70, 60, 255});
    void panelBox(Rectangle rc, const char* title);
    void bar(float x, float y, float w, float h, float frac, Color c, const char* label);
    void hud(Game& g);
    void roster(Game& g);
    void orders(Game& g);
    void minimap(Game& g);
    void inventory(Game& g);
    void ctxMenu(Game& g, Player* p, bool draw);
    void container(Game& g);
    void craft(Game& g);
    void build(Game& g);
    void colony(Game& g);
    void worldMap(Game& g);
    void helpScreen();
    void showInventory(int cid) { invOwner = cid; panel = PN_INV; ctxOpen = false; }
    // повертає 0 нічого, 1 нова гра, 2 продовжити, 3 вийти
    int title();
    int occupation(int& chosen);
    // 0 нічого, 1 продовжити, 2 зберегти, 3 завантажити, 4 в меню
    int pause();
    bool over_screen(const Game& g);
    void tip(const std::string& s) { toast = s; toastT = 2.5f; }
};
