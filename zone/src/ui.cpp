#include "ui.h"

static Color C(int r, int g, int b, int a = 255) { return Color{(unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)a}; }
static const Color PANEL = C(22, 24, 28, 238), EDGE = C(90, 96, 104), TXT = C(232, 232, 224), DIM = C(150, 154, 150), HEAD_C = C(250, 225, 150);
static bool shiftDown() { return IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT); }

bool UI::mouseOnUI() const { for (auto& b : prevBlocks) if (over(b)) return true; return false; }
void UI::begin() { prevBlocks.swap(blocks); blocks.clear(); clickUsed = false; snapCam = false; if (toastT > 0) toastT -= GetFrameTime(); }
bool UI::over(Rectangle rc) const { Vector2 m = GetMousePosition(); return m.x >= rc.x && m.y >= rc.y && m.x < rc.x + rc.width && m.y < rc.y + rc.height; }
bool UI::btn(Rectangle rc, const char* label, bool enabled, Color col) {
    bool hov = over(rc) && enabled;
    Color c = enabled ? (hov ? C(col.r + 40, col.g + 40, col.b + 40) : col) : C(40, 40, 42);
    DrawRectangleRec(rc, c); DrawRectangleLinesEx(rc, 1, hov ? C(250, 240, 180) : EDGE);
    float fs = 16; float tw = r->textW(label, fs); while (tw > rc.width - 6 && fs > 11) { fs -= 1; tw = r->textW(label, fs); }
    r->text(label, rc.x + (rc.width - tw) / 2, rc.y + (rc.height - fs) / 2 - 1, fs, enabled ? TXT : DIM);
    if (hov && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !clickUsed) { clickUsed = true; return true; }
    return false;
}
void UI::panelBox(Rectangle rc, const char* title) {
    blocks.push_back(rc);
    DrawRectangleRec(rc, PANEL); DrawRectangleLinesEx(rc, 1, EDGE);
    r->text(title, rc.x + 12, rc.y + 8, 20, HEAD_C);
    DrawRectangle((int)rc.x + 10, (int)rc.y + 34, (int)rc.width - 20, 1, EDGE);
}
void UI::bar(float x, float y, float w, float h, float frac, Color c, const char* label) {
    DrawRectangle((int)x, (int)y, (int)w, (int)h, C(0, 0, 0, 170));
    DrawRectangle((int)x, (int)y, (int)(w * clampv(frac, 0.f, 1.f)), (int)h, c);
    DrawRectangleLines((int)x, (int)y, (int)w, (int)h, C(0, 0, 0, 200));
    r->text(label, x + 5, y - 1, 14, TXT);
}
static Color itemColor(const ItemDef& d) {
    switch (d.type) {
        case IT_FOOD: case IT_DRINK: return C(240, 200, 130); case IT_MED: return C(240, 130, 130); case IT_MELEE: case IT_GUN: return C(200, 200, 240);
        case IT_AMMO: return C(220, 190, 120); case IT_CLOTH: return C(170, 220, 190); case IT_TOOL: return C(190, 210, 230); default: return TXT;
    }
}
static std::string itemLabel(const Item& it) {
    std::string s = idef(it.id).name; if (it.n > 1) s += " ×" + std::to_string(it.n);
    if (idef(it.id).type == IT_GUN) s += " (" + std::to_string(it.ammo) + ")";
    if (it.id == I_WATER_RAW) s += " [сира]";
    return s;
}

// ------------------------------------------------------------------ HUD
void UI::hud(Game& g) {
    int W = GetScreenWidth(), H = GetScreenHeight();
    const Player* fp = g.person(g.primary());
    float x = 14, y = 12, w = 190, h = 17;
    if (fp) {
        const Player& p = *fp;
        r->text(p.name.c_str(), x, y - 2, 16, HEAD_C);
        r->text(g.controlled >= 0 ? "керуєте" : "вибрано", x + 120, y, 12, g.controlled >= 0 ? C(120, 240, 140) : DIM);
        y += 18;
        bar(x, y, w, h, p.hp / 100, C(200, 50, 50), "Здоров'я"); y += h + 3;
        bar(x, y, w, h, p.food / 100, C(220, 150, 50), "Ситість"); y += h + 3;
        bar(x, y, w, h, p.water / 100, C(60, 130, 220), "Вода"); y += h + 3;
        bar(x, y, w, h, p.energy / 100, C(210, 200, 80), "Бадьорість"); y += h + 3;
        bar(x, y, w, h, p.endur / 100, C(90, 190, 110), "Витривалість"); y += h + 6;
        float my = 12;
        for (auto& m : g.moodles(p)) {
            Color c = m.sev == 0 ? C(130, 220, 140) : m.sev == 1 ? C(230, 210, 90) : m.sev == 2 ? C(240, 150, 60) : C(240, 70, 60);
            DrawRectangle(214, (int)my, 8, 16, c); r->text(m.text.c_str(), 228, my - 1, 16, c); my += 19;
        }
    }
    roster(g);
    // годинник і швидкість
    std::string clk = g.clockStr(); float cw = r->textW(clk.c_str(), 22);
    Rectangle cb{(float)W / 2 - cw / 2 - 12, 8, cw + 24, 32}; blocks.push_back(cb);
    DrawRectangleRec(cb, C(0, 0, 0, 150)); r->text(clk.c_str(), W / 2 - cw / 2, 12, 22, TXT);
    {
        const char* sp[] = {"II", "×1", "×2", "×4"}; float bx = (float)W / 2 - 4 * 30;
        for (int i = 0; i < 4; i++) {
            Rectangle b{bx + i * 60, 44, 56, 22}; blocks.push_back(b);
            if (btn(b, sp[i], true, g.speedIdx == i ? C(80, 110, 70) : C(40, 44, 50))) g.speedIdx = i;
        }
    }
    char b[200]; snprintf(b, sizeof b, "Колонія: %d  |  Вцілілих знайдено: %zu  |  Вбито: %d  |  Склад (їжа): %d", g.livingCount(), g.survivors.size(), g.kills, g.storageFood());
    r->text(b, W / 2 - r->textW(b, 14) / 2, 70, 14, DIM);
    if (g.tapTainted) r->text("УВАГА: вода з крана заражена!", W / 2 - 130, 88, 16, C(240, 80, 70));
    // зброя фокусної людини
    if (fp) {
        const Player& p = *fp;
        std::string wn = p.held.id == I_NONE ? "Кулаки" : idef(p.held.id).name;
        if (p.held.id != I_NONE && idef(p.held.id).type == IT_GUN) { char a[64]; snprintf(a, sizeof a, "  %d/%d  (запас %d)", p.held.ammo, idef(p.held.id).ammoCap, p.inv.count(idef(p.held.id).ammoItem)); wn += a; }
        float tw = r->textW(wn.c_str(), 20);
        DrawRectangle(W - (int)tw - 30, H - 50, (int)tw + 24, 36, C(0, 0, 0, 150)); r->text(wn.c_str(), W - tw - 18, H - 44, 20, TXT);
        if (p.light) r->text("Ліхтарик увімкнено", W - 200, H - 72, 15, C(255, 240, 160));
    }
    // журнал
    float ly = (float)H - 78; int shown = 0;
    for (int i = (int)g.log.size() - 1; i >= 0 && shown < 6; i--, shown++) {
        Color c = shown == 0 ? TXT : C(190, 192, 186, 255 - shown * 28);
        r->text(g.log[i].c_str(), 16, ly - shown * 19, 16, c);
    }
    if (g.controlled >= 0 && g.hover.kind != IK_NONE && !g.pl.sleeping) {
        std::string t = "[E] " + g.hover.label; if (g.hover.kind == IK_DOOR || g.hover.kind == IK_WINDOW) t += "   [V] барикада";
        float tw = r->textW(t.c_str(), 18);
        DrawRectangle(W / 2 - (int)tw / 2 - 10, H - 96, (int)tw + 20, 28, C(0, 0, 0, 170)); r->text(t.c_str(), W / 2 - tw / 2, H - 92, 18, C(255, 244, 180));
    }
    if (g.controlled >= 0 && g.act.kind != A_NONE) {
        float fr = g.act.t / std::max(.01f, g.act.dur); DrawRectangle(W / 2 - 80, H - 130, 160, 12, C(0, 0, 0, 180)); DrawRectangle(W / 2 - 80, H - 130, (int)(160 * clampv(fr, 0.f, 1.f)), 12, C(240, 210, 90));
    }
    if (toastT > 0) { float tw = r->textW(toast.c_str(), 18); r->text(toast.c_str(), W / 2 - tw / 2, H / 2 - 120, 18, Fade(C(255, 240, 160), std::min(1.f, toastT))); }
    orders(g);
    minimap(g);
    // панель кнопок
    {
        const char* nm[] = {"Інвентар (I)", "Крафт (C)", "Будівн. (B)", "Колонія (Tab)", "Мапа (M)"}; Panel pn[] = {PN_INV, PN_CRAFT, PN_BUILD, PN_COLONY, PN_MAP};
        float bx = W - 5 * 106 - 14, by = 12 + 192 + 26;
        for (int i = 0; i < 5; i++) { Rectangle rc{bx + i * 106, by, 102, 24}; blocks.push_back(rc); if (btn(rc, nm[i], true, panel == pn[i] ? C(80, 100, 70) : C(40, 44, 50))) { panel = panel == pn[i] ? PN_NONE : pn[i]; buildSel = -1; ctxOpen = false; } }
    }
    r->text("F1 — довідка", W - 112, H - 74 - 30, 13, C(120, 124, 120));
}

void UI::roster(Game& g) {
    float x = 14, y = 150; const float rw = 190, rh = 30;
    int ids_n = 0;
    for (auto& c : g.cols) {
        const Player& p = c.inControl ? g.pl : static_cast<const Player&>(c);
        if (!p.alive && !c.inControl) continue;
        Rectangle row{x, y, rw, rh}; blocks.push_back(row);
        bool selected = g.isSel(c.cid), ctl = c.inControl;
        DrawRectangleRec(row, selected ? C(60, 70, 40, 220) : C(0, 0, 0, 150));
        DrawRectangleLinesEx(row, 1, ctl ? C(110, 240, 130) : selected ? C(250, 230, 110) : C(60, 64, 70));
        std::string nm = p.name; if (nm.size() > 16) nm = nm.substr(0, 16);
        r->text(nm.c_str(), x + 6, y + 1, 14, TXT);
        char sub[48]; snprintf(sub, sizeof sub, "%s", ctl ? "керуєте" : p.sleeping ? "спить" : jobName(c.job)); r->text(sub, x + 6, y + 15, 11, DIM);
        bool bite = false; for (auto& w : p.wounds) if (w.kind == W_BITE) bite = true;
        if (bite) DrawCircle((int)(x + rw - 12), (int)(y + 9), 4, C(220, 50, 50));
        if (c.squad) { char sq[8]; snprintf(sq, sizeof sq, "%d", c.squad); r->text(sq, x + rw - 28, y + 1, 14, HEAD_C); }
        DrawRectangle((int)x + 90, (int)y + 20, 90, 4, C(0, 0, 0, 200)); DrawRectangle((int)x + 90, (int)y + 20, (int)(90 * clampv(p.hp / 100, 0.f, 1.f)), 4, p.hp > 50 ? C(90, 200, 90) : C(220, 70, 60));
        if (over(row) && !clickUsed) {
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                clickUsed = true;
                if (lastClickCid == c.cid && r->time - lastClickT < .4f) { g.possess(c.cid); snapCam = true; lastClickCid = -1; }
                else { g.select(c.cid, shiftDown()); lastClickCid = c.cid; lastClickT = r->time; if (!shiftDown()) snapCam = true; }
            } else if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) { clickUsed = true; showInventory(c.cid); }
        }
        y += rh + 2; if (++ids_n >= 14) break;
    }
    if (ids_n) r->text("ЛКМ — вибрати · 2×ЛКМ — керувати · ПКМ — інвентар", x, y + 2, 10, DIM);
}

void UI::orders(Game& g) {
    if (g.sel.empty()) return;
    int W = GetScreenWidth(), H = GetScreenHeight();
    Rectangle rc{(float)W / 2 - 320, (float)H - 62, 640, 56};
    blocks.push_back(rc); DrawRectangleRec(rc, C(10, 12, 14, 215)); DrawRectangleLinesEx(rc, 1, EDGE);
    char b[96]; snprintf(b, sizeof b, "Вибрано: %zu", g.sel.size()); r->text(b, rc.x + 8, rc.y + 3, 14, HEAD_C);
    r->text("ПКМ: земля — іти · будинок — обшук · вцілілий — вербувати", rc.x + 100, rc.y + 4, 12, DIM);
    struct { Job j; const char* n; } J[] = {{J_IDLE, "Стояти"}, {J_FOLLOW, "Слідувати"}, {J_GUARD, "Охорона"}, {J_SCAV, "Обшук"}, {J_FARM, "Ферма"}, {J_BUILD, "Будувати"}, {J_WATER, "Вода"}};
    float bx = rc.x + 6;
    for (auto& jb : J) { if (btn({bx, rc.y + 26, 64, 26}, jb.n, true, C(50, 62, 80))) g.orderJob(jb.j); bx += 66; }
    if (btn({bx + 4, rc.y + 26, 84, 26}, "Керувати", g.sel.size() == 1, C(60, 100, 60))) { g.possess(g.sel[0]); snapCam = true; }
    if (btn({bx + 92, rc.y + 26, 60, 26}, "Речі", true, C(80, 70, 50))) showInventory(g.sel[0]);
}

void UI::minimap(Game& g) {
    int W = GetScreenWidth(); const int S = 192; float mx = W - S - 14, my = 12;
    Rectangle rc{mx - 2, my - 2, S + 4, S + 4}; blocks.push_back(rc);
    DrawRectangleRec(rc, C(0, 0, 0, 200));
    int z = g.viewZ;
    for (int yy = 0; yy < MAPH; yy += 2) for (int xx = 0; xx < MAPW; xx += 2) {
        if (!g.world.seen[tileIdx(xx, yy, z)]) continue;
        const Tile& t = g.world.at(xx, yy, z); Color c;
        switch (t.kind) { case TK_ROAD: c = C(70, 72, 78); break; case TK_SIDEWALK: c = C(120, 120, 116); break; case TK_GRASS: c = C(52, 90, 46); break; case TK_TREE: c = C(34, 70, 36); break;
            case TK_WALL: case TK_WINDOW: c = C(190, 180, 160); break; case TK_DOOR: c = C(190, 130, 70); break; default: c = C(130, 100, 70); }
        DrawRectangle((int)mx + xx / 2, (int)my + yy / 2, 1, 1, c);
    }
    for (int i = 1; i < GRID; i++) { DrawRectangle((int)mx + i * S / GRID, (int)my, 1, S, C(255, 255, 255, 30)); DrawRectangle((int)mx, (int)my + i * S / GRID, S, 1, C(255, 255, 255, 30)); }
    for (auto& z2 : g.zs) if (z2.alive && z2.z == z && g.vis[ftile(z2.pos.y) * MAPW + ftile(z2.pos.x)]) DrawRectangle((int)(mx + z2.pos.x / 2), (int)(my + z2.pos.y / 2), 2, 2, C(230, 60, 50));
    for (auto& s : g.survivors) if (g.world.seen[tileIdx(ftile(s.pos.x), ftile(s.pos.y), s.z)]) DrawRectangle((int)(mx + s.pos.x / 2) - 1, (int)(my + s.pos.y / 2) - 1, 3, 3, C(250, 210, 60));
    for (auto& c : g.cols) { const Player& p = c.inControl ? g.pl : static_cast<const Player&>(c); if (p.alive) DrawRectangle((int)(mx + p.pos.x / 2) - 1, (int)(my + p.pos.y / 2) - 1, 3, 3, g.isSel(c.cid) || c.inControl ? C(255, 255, 255) : C(90, 230, 110)); }
    DrawCircleLines((int)(mx + g.baseCenter.x / 2), (int)(my + g.baseCenter.y / 2), g.baseRadius / 2, C(255, 255, 255, 110));
    // рамка камери
    {
        Vec2 f = g.focusPos(); DrawRectangleLines((int)(mx + f.x / 2) - 10, (int)(my + f.y / 2) - 7, 20, 14, C(255, 255, 255, 120));
    }
    char fl[64]; snprintf(fl, sizeof fl, "Поверх %d  ([ ] — зміна)", z + 1); r->text(fl, mx + 4, my + S + 4, 12, DIM);
    if (over(rc) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !clickUsed) {
        clickUsed = true; Vector2 m = GetMousePosition();
        r->centerOn(Vec2((m.x - mx) * 2, (m.y - my) * 2), z);
    }
}

// ------------------------------------------------------------------ інвентар (як у Zomboid: для будь-якої людини)
void UI::ctxMenu(Game& g, Player* p, bool draw) {
    if (!ctxOpen || !p) { if (!p) ctxOpen = false; return; }
    if (ctxItem < 0 || ctxItem >= (int)p->inv.items.size()) { ctxOpen = false; return; }
    const Item it = p->inv.items[ctxItem]; const ItemDef& d = idef(it.id);
    struct E { std::string label; int act; int arg; };
    std::vector<E> es;
    if (d.type == IT_FOOD || d.type == IT_DRINK || d.type == IT_MED || d.type == IT_TOOL || d.type == IT_MISC) es.push_back({d.type == IT_FOOD || d.type == IT_DRINK ? (it.id == I_WATER_RAW ? "Пити (сира вода!)" : "З'їсти / випити") : "Використати", 0, 0});
    if (d.type == IT_MELEE || d.type == IT_GUN) es.push_back({"Взяти в руки", 1, 0});
    if (d.type == IT_CLOTH && d.slot != SL_NONE) es.push_back({"Одягнути", 2, 0});
    if (d.type == IT_CLOTH || it.id == I_SHEET) es.push_back({"Роздерти на ганчірки", 3, 0});
    if (g.openContainer >= 0 && p == &g.pl) es.push_back({"Покласти в контейнер", 5, 0});
    int gn = 0;
    for (auto& c : g.cols) {
        Player* o = g.person(c.cid); if (!o || o == p || !o->alive || o->z != p->z || dist(o->pos, p->pos) > 3.5f) continue;
        if (gn++ >= 4) break; es.push_back({"Дати: " + o->name, 6, c.cid});
    }
    es.push_back({"Викинути", 4, 0});
    float w = 230, rh = 24; Rectangle rc{ctxPos.x, ctxPos.y, w, rh * es.size() + 6};
    int W = GetScreenWidth(), H = GetScreenHeight();
    if (rc.x + rc.width > W) rc.x = W - rc.width - 4;
    if (rc.y + rc.height > H) rc.y = H - rc.height - 4;
    if (!draw) {
        blocks.push_back(rc);
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
            bool inside = over(rc); clickUsed = true;
            if (inside) {
                int k = (int)((GetMousePosition().y - rc.y - 3) / rh);
                if (k >= 0 && k < (int)es.size()) {
                    int idx = ctxItem; auto& e = es[k];
                    switch (e.act) {
                        case 0: g.useItem(*p, idx); break; case 1: g.equipItem(*p, idx); break; case 2: g.wearItem(*p, idx); break;
                        case 3: g.ripItem(*p, idx); break; case 4: g.dropItem(*p, idx); break; case 5: g.putTo(g.openContainer, idx); break;
                        case 6: { Player* o = g.person(e.arg); if (o) g.giveItem(*p, idx, *o); break; }
                    }
                }
            }
            ctxOpen = false;
        }
        return;
    }
    DrawRectangleRec(rc, C(18, 20, 24, 250)); DrawRectangleLinesEx(rc, 1, EDGE);
    for (size_t i = 0; i < es.size(); i++) {
        Rectangle row{rc.x + 2, rc.y + 3 + i * rh, rc.width - 4, rh}; if (over(row)) DrawRectangleRec(row, C(70, 80, 60, 230));
        r->text(es[i].label.c_str(), row.x + 6, row.y + 3, 16, es[i].act == 4 ? C(230, 150, 130) : TXT);
    }
}

void UI::inventory(Game& g) {
    int cid = invOwner >= 0 && g.person(invOwner) ? invOwner : g.primary();
    Player* p = g.person(cid);
    int W = GetScreenWidth(); (void)W;
    Rectangle rc{230, 96, 760, 540};
    if (!p) { panelBox(rc, "Інвентар"); r->text("Виберіть людину у списку ліворуч.", rc.x + 14, rc.y + 50, 16, DIM); return; }
    ctxMenu(g, p, false);
    panelBox(rc, (p->name + " — " + occName(p->occ)).c_str());
    if (btn({rc.x + rc.width - 34, rc.y + 6, 24, 24}, "x", true, C(100, 50, 50))) { panel = PN_NONE; ctxOpen = false; return; }
    // вкладки
    const char* tn[] = {"Речі", "Здоров'я", "Навички"};
    for (int i = 0; i < 3; i++) if (btn({rc.x + 340 + i * 100.f, rc.y + 6, 96, 24}, tn[i], true, invTab == i ? C(80, 100, 70) : C(40, 44, 50))) invTab = i;
    const Colonist* col = g.slot(cid);
    if (col) {   // перемикання між людьми
        if (btn({rc.x + 10, rc.y + 504, 150, 28}, col->inControl ? "Керуєте" : "Взяти керування", !col->inControl, C(60, 100, 60))) { g.possess(cid); snapCam = true; }
    }
    float x0 = rc.x + 12, y0 = rc.y + 44;
    if (invTab == 0) {
        // ліва колонка: екіпіровка
        r->text("Екіпіровка (захист: укус / подряпини)", x0, y0, 14, HEAD_C); y0 += 22;
        for (int s = 1; s < SL_COUNT; s++) {
            Rectangle row{x0, y0, 300, 24}; bool hov = over(row); if (hov) DrawRectangleRec(row, C(60, 66, 74, 200));
            r->text(slotName(s), x0 + 4, y0 + 3, 14, DIM);
            if (p->worn[s].id != I_NONE) {
                const ItemDef& d = idef(p->worn[s].id); r->text(d.name, x0 + 104, y0 + 3, 13, itemColor(d));
                char b[24]; snprintf(b, sizeof b, "%d/%d", d.bite, d.scratch); r->text(b, x0 + 262, y0 + 3, 13, C(150, 220, 170));
                if (hov && !clickUsed && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { clickUsed = true; g.takeOff(*p, s); }
            } else r->text("—", x0 + 104, y0 + 3, 14, C(90, 92, 96));
            y0 += 25;
        }
        y0 += 4;
        r->text("В руках:", x0, y0, 14, DIM);
        if (p->held.id != I_NONE) { r->text(itemLabel(p->held).c_str(), x0 + 70, y0, 14, C(190, 230, 190)); if (btn({x0 + 200, y0 - 3, 70, 22}, "Зняти", true)) g.unequip(*p); }
        else r->text("кулаки", x0 + 70, y0, 14, DIM);
        y0 += 30;
        // захист по частинах тіла
        r->text("Захист частин тіла від укусу:", x0, y0, 14, HEAD_C); y0 += 20;
        for (int bp = 0; bp < BP_COUNT; bp++) {
            float pr = p->protection(bp, true);
            r->text(partName(bp), x0 + 4, y0, 13, DIM);
            DrawRectangle((int)x0 + 90, (int)y0 + 3, 130, 9, C(0, 0, 0, 170)); DrawRectangle((int)x0 + 90, (int)y0 + 3, (int)(130 * pr), 9, pr > .5f ? C(90, 200, 120) : pr > .2f ? C(220, 200, 90) : C(200, 90, 80));
            char b[16]; snprintf(b, sizeof b, "%d%%", (int)(pr * 100)); r->text(b, x0 + 226, y0, 13, TXT);
            y0 += 18;
        }
        // права колонка: речі
        float x1 = rc.x + 330, y1 = rc.y + 44;
        float wt = p->inv.weight() + idef(p->held.id).weight, cap = g.carryCap(*p);
        char b[96]; snprintf(b, sizeof b, "Речі   %.1f / %.1f кг", wt, cap); r->text(b, x1, y1, 14, wt > cap ? C(240, 110, 70) : HEAD_C);
        r->text("ЛКМ/ПКМ — меню дій", x1 + 230, y1 + 1, 12, DIM); y1 += 22;
        Rectangle list{x1, y1, 414, rc.y + rc.height - y1 - 10};
        float rowH = 22; int total = (int)p->inv.items.size(); int vis = (int)(list.height / rowH);
        if (over(list)) { float wh = GetMouseWheelMove(); if (wh != 0) scroll = clampv(scroll - wh * 2, 0.f, (float)std::max(0, total - vis)); }
        scroll = clampv(scroll, 0.f, (float)std::max(0, total - vis));
        for (int i = (int)scroll; i < total && i < (int)scroll + vis; i++) {
            const Item& it = p->inv.items[i]; Rectangle row{x1, y1 + (i - (int)scroll) * rowH, list.width, rowH};
            bool hov = over(row) && !ctxOpen; if (hov) DrawRectangleRec(row, C(60, 66, 74, 200));
            r->text(itemLabel(it).c_str(), row.x + 6, row.y + 2, 15, itemColor(idef(it.id)));
            snprintf(b, sizeof b, "%.1f", idef(it.id).weight * it.n); r->text(b, row.x + row.width - 40, row.y + 2, 14, DIM);
            if (hov && !clickUsed && (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))) {
                clickUsed = true; ctxOpen = true; ctxItem = i; ctxOwner = cid; ctxPos = GetMousePosition();
                if (shiftDown() && g.openContainer >= 0 && p == &g.pl) { g.putTo(g.openContainer, i); ctxOpen = false; }
            }
        }
        if (total == 0) r->text("Порожньо", x1 + 6, y1 + 2, 15, DIM);
        if (total > vis) { snprintf(b, sizeof b, "▼ ще %d (колесо миші)", total - vis - (int)scroll); r->text(b, x1, list.y + list.height - 16, 12, DIM); }
    } else if (invTab == 1) {
        char b[160];
        snprintf(b, sizeof b, "Здоров'я %.0f   Їжа %.0f   Вода %.0f   Сили %.0f", p->hp, p->food, p->water, p->energy); r->text(b, x0, y0, 16, TXT); y0 += 24;
        snprintf(b, sizeof b, "Мокрий %.0f%%   Холод %.0f%%   Нудота %.0f", p->wet * 100.f, p->cold * 100.f, p->sick); r->text(b, x0, y0, 14, DIM); y0 += 24;
        for (auto& m : g.moodles(*p)) { r->text(m.text.c_str(), x0, y0, 14, m.sev >= 2 ? C(240, 150, 60) : m.sev == 1 ? C(230, 210, 90) : C(130, 220, 140)); y0 += 18; }
        y0 += 8; r->text("Рани:", x0, y0, 16, HEAD_C); y0 += 24;
        if (p->wounds.empty()) r->text("Ран немає.", x0, y0, 15, DIM);
        for (int i = 0; i < (int)p->wounds.size(); i++) {
            const Wound& w = p->wounds[i];
            std::string s = std::string(partName(w.part)) + " — " + woundName(w.kind);
            if (w.bandaged) s += "  [перев'язано]";
            if (w.dirty) s += "  [брудна]";
            if (w.infected) s += "  [запалення]";
            DrawRectangle((int)x0, (int)y0, 676, 30, C(34, 38, 44, 220));
            r->text(s.c_str(), x0 + 8, y0 + 6, 15, w.kind == W_BITE ? C(240, 110, 100) : TXT);
            float bx = rc.x + 430;
            if (btn({bx, y0 + 3, 78, 24}, "Бинт", p->inv.count(I_BANDAGE) > 0, C(60, 80, 90))) g.bandageWound(*p, i, I_BANDAGE);
            if (btn({bx + 82, y0 + 3, 96, 24}, "Ганчірка", p->inv.count(I_RAG) > 0, C(70, 70, 60))) g.bandageWound(*p, i, I_RAG);
            if (btn({bx + 182, y0 + 3, 66, 24}, "Аптечка", p->inv.count(I_FIRSTAID) > 0, C(80, 60, 60))) g.bandageWound(*p, i, I_FIRSTAID);
            y0 += 34; if (y0 > rc.y + rc.height - 40) break;
        }
        r->text("Укус зазвичай означає зараження — але захисний одяг може врятувати.", x0, rc.y + rc.height - 24, 12, DIM);
    } else {
        for (int s = 0; s < SK_COUNT; s++) {
            int lv = p->sk[s]; float need = Skills::needed(lv);
            r->text(skillName(s), x0, y0, 16, TXT);
            char b[32]; snprintf(b, sizeof b, "рів. %d", lv); r->text(b, x0 + 150, y0, 15, HEAD_C);
            DrawRectangle((int)x0 + 220, (int)y0 + 5, 200, 9, C(0, 0, 0, 170));
            DrawRectangle((int)x0 + 220, (int)y0 + 5, (int)(200 * (lv >= 10 ? 1.f : p->sk.xp[s] / need)), 9, C(110, 190, 110));
            r->text(skillDesc(s), x0 + 440, y0 + 1, 11, DIM);
            y0 += 30;
        }
    }
    ctxMenu(g, p, true);
}

void UI::container(Game& g) {
    if (g.openContainer < 0 || g.openContainer >= (int)g.world.furn.size() || g.controlled < 0) { g.openContainer = -1; return; }
    Furn& f = g.world.furn[g.openContainer];
    if (!f.alive || dist(Vec2(f.x + .5f, f.y + .5f), g.pl.pos) > 3.4f || f.z != g.pl.z) { g.openContainer = -1; return; }
    int W = GetScreenWidth(); Rectangle rc{(float)W - 360, 330, 340, 340};
    panelBox(rc, furnName(f.kind));
    if (btn({rc.x + rc.width - 120, rc.y + 5, 108, 24}, "Взяти все")) { g.takeAll(g.openContainer); return; }
    float y = rc.y + 42;
    if (f.inv.empty()) r->text("Порожньо", rc.x + 14, y, 16, DIM);
    for (int i = 0; i < (int)f.inv.items.size(); i++) {
        const Item& it = f.inv.items[i]; Rectangle row{rc.x + 8, y, rc.width - 16, 22};
        if (y > rc.y + rc.height - 40) { r->text("…", rc.x + 14, y, 16, DIM); break; }
        bool hov = over(row); if (hov) DrawRectangleRec(row, C(60, 66, 74, 200));
        r->text(itemLabel(it).c_str(), row.x + 6, y + 1, 16, itemColor(idef(it.id)));
        if (hov && !clickUsed && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { clickUsed = true; g.takeFrom(g.openContainer, i); break; }
        y += 23;
    }
    r->text("ЛКМ — взяти. Покласти: інвентар (I) → предмет → «Покласти»", rc.x + 10, rc.y + rc.height - 20, 12, DIM);
}

// ------------------------------------------------------------------ крафт
void UI::craft(Game& g) {
    Rectangle rc{230, 96, 620, 560}; panelBox(rc, "Крафт та виготовлення");
    const auto& R = recipes(); float y = rc.y + 42;
    if (g.controlled < 0) { r->text("Візьміть керування людиною (2×ЛКМ у списку), щоб щось виготовити.", rc.x + 14, y, 15, C(240, 160, 110)); y += 22; }
    else if (g.nearFire()) { r->text("Поруч вогнище — можна готувати і кип'ятити воду", rc.x + 14, y, 13, C(255, 190, 110)); y += 20; }
    float rowH = 62; int vis = (int)((rc.y + rc.height - y - 8) / rowH);
    int total = (int)R.size(); if (over(rc)) { float wh = GetMouseWheelMove(); if (wh != 0) scroll = clampv(scroll - wh * 2, 0.f, (float)std::max(0, total - vis)); }
    scroll = clampv(scroll, 0.f, (float)std::max(0, total - vis));
    for (int i = (int)scroll; i < total && i < (int)scroll + vis; i++) {
        const Recipe& rp = R[i]; bool ok = g.controlled >= 0 && g.canCraft(i);
        std::string in; for (auto& p : rp.in) { if (!in.empty()) in += ", "; in += std::string(idef(p.first).name) + " ×" + std::to_string(p.second); }
        std::string extra;
        if (rp.tool != I_NONE) extra += std::string("  [потрібно: ") + idef(rp.tool).name + "]";
        if (rp.needFire) extra += "  [біля вогнища]";
        if (rp.minLevel > 0) extra += std::string("  [") + skillName(rp.skill) + " " + std::to_string(rp.minLevel) + "]";
        Rectangle row{rc.x + 8, y, rc.width - 16, rowH - 4}; DrawRectangleRec(row, C(32, 36, 42, 200));
        r->text(rp.name, row.x + 8, y + 3, 17, ok ? TXT : DIM);
        r->text((in + extra).c_str(), row.x + 8, y + 24, 12, DIM);
        if (rp.hint && *rp.hint) r->text(rp.hint, row.x + 8, y + 40, 11, C(150, 180, 150));
        if (btn({row.x + row.width - 96, y + 14, 88, 30}, "Зробити", ok, C(60, 90, 60))) g.craft(i);
        y += rowH;
    }
    if (total > vis) r->text("Колесо миші — прокрутка", rc.x + 14, rc.y + rc.height - 18, 11, DIM);
}

// ------------------------------------------------------------------ будівництво
void UI::build(Game& g) {
    Rectangle rc{230, 96, 520, 520}; panelBox(rc, "Будівництво (у межах бази)");
    float y = rc.y + 44;
    r->text("Оберіть споруду, потім ЛКМ по клітинці. ПКМ/Esc — скасувати.", rc.x + 12, y - 4, 13, DIM); y += 20;
    for (int k = 0; k < BK_COUNT; k++) {
        const BuildDef& d = buildDef(k); bool ok = true; std::string cs;
        for (auto& c : d.cost) { if (!cs.empty()) cs += ", "; cs += std::string(idef(c.first).name) + " ×" + std::to_string(c.second); if (!g.hasMaterial(c.first, c.second)) ok = false; }
        bool sel = buildSel == k;
        r->text(d.name, rc.x + 14, y, 18, sel ? C(160, 240, 160) : (ok ? TXT : DIM));
        r->text(cs.c_str(), rc.x + 14, y + 20, 13, ok ? DIM : C(200, 110, 90));
        if (btn({rc.x + rc.width - 100, y + 2, 88, 30}, sel ? "Обрано" : "Обрати", true, sel ? C(50, 110, 60) : C(60, 70, 80))) { buildSel = k; panel = PN_NONE; tip(std::string("Розміщення: ") + d.name); }
        y += 44;
    }
    r->text("Плани будують колоністи з роботою «Будувати». Матеріали беруться зі скринь бази та з інвентаря.", rc.x + 12, rc.y + rc.height - 22, 12, DIM);
}

// ------------------------------------------------------------------ колонія
void UI::colony(Game& g) {
    int W = GetScreenWidth(); Rectangle rc{(float)W / 2 - 340, 96, 680, 570}; panelBox(rc, "Колонія");
    float y = rc.y + 42; char b[200];
    snprintf(b, sizeof b, "Склад: їжа/вода %d | дошки %d | цвяхи %d | насіння %d | набої 9мм %d", g.storageFood(), g.storageCount(I_PLANK), g.storageCount(I_NAILS), g.storageCount(I_SEEDS), g.storageCount(I_AMMO9));
    r->text(b, rc.x + 14, y, 14, HEAD_C); y += 22;
    if (g.storageCrates().empty()) { r->text("Збудуйте скриню (B) у межах бази — це спільний склад.", rc.x + 14, y, 13, C(240, 140, 100)); }
    y += 20;
    if (btn({rc.x + 14, y, 250, 26}, g.waterSafeOnly ? "Пити лише безпечну воду: ТАК" : "Пити лише безпечну воду: НІ", true, g.waterSafeOnly ? C(60, 110, 80) : C(90, 60, 60))) g.waterSafeOnly = !g.waterSafeOnly;
    if (btn({rc.x + 274, y, 200, 26}, "Центр бази = тут", true, C(60, 70, 90))) g.setBaseHere();
    if (btn({rc.x + 484, y, 180, 26}, "Загін: Ctrl+1..9", false)) {}
    y += 34;
    r->text("Вода з крана може бути заражена — слідкуйте за радіо. Кип'ятіть її (казан + вогнище) або використовуйте таблетки.", rc.x + 14, y, 12, DIM); y += 22;
    if (g.cols.empty()) r->text("Колоністів немає.", rc.x + 14, y, 16, DIM);
    int shown = 0;
    for (auto& c : g.cols) {
        const Player& p = c.inControl ? g.pl : static_cast<const Player&>(c);
        if (!p.alive && !c.inControl) continue;
        if (y > rc.y + rc.height - 70) { r->text("…", rc.x + 14, y, 16, DIM); break; }
        Rectangle row{rc.x + 8, y, rc.width - 16, 64}; DrawRectangleRec(row, g.isSel(c.cid) ? C(44, 50, 36, 230) : C(34, 38, 44, 220));
        snprintf(b, sizeof b, "%s%s — %s", c.squad ? (std::to_string(c.squad) + "• ").c_str() : "", p.name.c_str(), c.inControl ? "ви керуєте" : c.status.c_str()); r->text(b, rc.x + 16, y + 3, 16, TXT);
        snprintf(b, sizeof b, "HP %.0f  Їжа %.0f  Вода %.0f  Сили %.0f", p.hp, p.food, p.water, p.energy); r->text(b, rc.x + 16, y + 24, 13, DIM);
        snprintf(b, sizeof b, "В руках: %s", p.held.id == I_NONE ? "—" : idef(p.held.id).name); r->text(b, rc.x + 16, y + 42, 12, DIM);
        float bx = rc.x + 330;
        if (btn({bx, y + 4, 150, 26}, (std::string("Робота: ") + jobName(c.job)).c_str(), !c.inControl, C(50, 70, 100))) { g.select(c.cid, false); g.orderJob((Job)((c.job + 1) % J_COUNT)); }
        if (btn({bx + 156, y + 4, 90, 26}, "Керувати", !c.inControl, C(60, 100, 60))) { g.possess(c.cid); snapCam = true; }
        if (btn({bx + 252, y + 4, 70, 26}, "Речі", true, C(80, 70, 50))) showInventory(c.cid);
        if (btn({bx, y + 34, 150, 26}, "Вибрати", true, C(60, 60, 80))) { g.select(c.cid, shiftDown()); snapCam = true; }
        y += 68; shown++;
    }
    (void)shown;
}

// ------------------------------------------------------------------ карта світу (чанки 4×4)
void UI::worldMap(Game& g) {
    int W = GetScreenWidth(), H = GetScreenHeight(); (void)H;
    float cell = 112; Rectangle rc{(float)W / 2 - cell * GRID / 2 - 20, 96, cell * GRID + 40, cell * GRID + 110}; panelBox(rc, "Мапа світу — зони (чанки 96×96)");
    float ox = rc.x + 20, oy = rc.y + 46;
    for (int zi = 0; zi < GRID * GRID; zi++) {
        int zx = zi % GRID, zy = zi / GRID; Rectangle c{ox + zx * cell, oy + zy * cell, cell - 4, cell - 4};
        bool expl = (g.exploredMask >> zi) & 1, rum = (g.rumorMask >> zi) & 1;
        Color base = expl ? (g.world.zoneKind[zi] == ZK_CITY ? C(90, 94, 110) : g.world.zoneKind[zi] == ZK_SUBURB ? C(86, 110, 86) : g.world.zoneKind[zi] == ZK_INDUSTRIAL ? C(110, 100, 86) : C(70, 100, 60)) : C(30, 32, 36);
        DrawRectangleRec(c, base); DrawRectangleLinesEx(c, 1, EDGE);
        r->text(expl || zi == g.world.startZone ? zoneKindName(g.world.zoneKind[zi]) : "Невідомо", c.x + 6, c.y + 4, 13, expl ? TXT : DIM);
        if (rum) r->text("чутки про вцілілих", c.x + 6, c.y + 22, 11, C(250, 210, 60));
        char b[16]; snprintf(b, sizeof b, "%c%d", 'A' + zx, zy + 1); r->text(b, c.x + c.width - 24, c.y + c.height - 18, 13, DIM);
        if (zi == g.world.startZone) r->text("старт", c.x + 6, c.y + c.height - 18, 12, C(140, 220, 150));
        // люди
        for (auto& co : g.cols) { const Player& p = co.inControl ? g.pl : static_cast<const Player&>(co); if (!p.alive || g.zoneOf(p.pos) != zi) continue;
            float px = c.x + (p.pos.x - zx * ZONE) / ZONE * c.width, py = c.y + (p.pos.y - zy * ZONE) / ZONE * c.height; DrawCircle((int)px, (int)py, 3, g.isSel(co.cid) ? C(255, 255, 255) : C(90, 230, 110)); }
        if (over(c) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !clickUsed) {
            clickUsed = true; r->centerOn(Vec2(zx * ZONE + ZONE / 2.f, zy * ZONE + ZONE / 2.f), g.viewZ); tip(g.zoneName(zi));
        }
    }
    float ty = oy + cell * GRID + 4;
    r->text("Зелені точки — ваші люди. Радіо іноді розповідає, де є вцілілі. Клік — перенести камеру.", rc.x + 20, ty, 12, DIM);
    r->text("Місто — багато припасів і зомбі; передмістя — будинки; промзона — інструменти; село — їжа й спокій.", rc.x + 20, ty + 18, 12, DIM);
}

// ------------------------------------------------------------------ довідка і меню
void UI::helpScreen() {
    int W = GetScreenWidth(), H = GetScreenHeight(); Rectangle rc{(float)W / 2 - 400, (float)H / 2 - 290, 800, 580}; panelBox(rc, "Довідка");
    const char* L[] = {
        "ВИ — КЕРІВНИК КОЛОНІЇ. Починаєте з однієї людини; шукайте вцілілих (жовті мітки) і вербуйте їх.",
        "ЛКМ — вибрати людину / рамка виділення    Shift+ЛКМ — додати до вибраних    2×ЛКМ — взяти керування",
        "ПКМ — наказ: по землі — іти; по будинку — обшукати; по вцілілому — вербувати",
        "Ctrl+1..9 — призначити загін    1..9 — вибрати загін    Enter — керувати вибраним    G — повернутись до керівника",
        "WASD / краї екрана / середня кнопка — камера (у керівника)    [ ] — поверх    колесо — масштаб    Space — пауза    F2/F3/F4 — швидкість",
        "Коли керуєте людиною: WASD — рух, ЛКМ — удар/постріл, E — взаємодія, V — барикада, F — ліхтарик, R — перезарядка, Z — сон, Ctrl — крастися, Shift — біг",
        "I — інвентар (будь-якої людини БЕЗ керування, ПКМ по людині в списку)    C — крафт    B — будівництво    Tab — колонія    M — мапа    F5/F9 — збереження",
        "",
        "Одяг: куртки, жилети, рукавички, шоломи зменшують шанс укусу. Журнали (крафт) — імпровізована броня на руки, ноги й груди.",
        "Вода з крана на якийсь день може стати заражена: слухайте радіо, кип'ятіть воду (казан+вогнище) або використовуйте таблетки.",
        "Один заражений у колонії небезпечний усім: після смерті він перетворюється на зомбі. Перев'язуйте рани, не пускайте ШІ пити сиру воду.",
        "Зомбі чують шум. Орди приходять із відстані. Світ — сітка зон 4×4 (чанки 96×96); радіо підкаже, де вцілілі.",
        "Свої текстури: покладіть PNG у assets/textures/ (grass, road, brick, wood, …) — вони замінять згенеровані.",
    };
    float y = rc.y + 46; for (auto* s : L) { r->text(s, rc.x + 16, y, 14, TXT); y += 28; }
    r->text("F1 — закрити", rc.x + 16, rc.y + rc.height - 28, 14, DIM);
}
int UI::title() {
    int W = GetScreenWidth(), H = GetScreenHeight(); int res = 0;
    DrawRectangle(0, 0, W, H, C(10, 12, 14));
    for (int i = 0; i < 14; i++) { int bw = 60 + (i * 37) % 50, bh = 80 + (i * 53) % 160; DrawRectangle(i * (W / 13), H - 40 - bh, bw, bh + 40, C(18 + i % 3 * 3, 20, 24)); }
    const char* t = "ЗОНА ВИЖИВАННЯ"; float tw = r->textW(t, 56); r->text(t, W / 2 - tw / 2, H / 2 - 190, 56, C(230, 210, 140));
    const char* s = "Керуйте колонією вцілілих у мертвому місті — і беріть під контроль кожного з них"; r->text(s, W / 2 - r->textW(s, 20) / 2, H / 2 - 120, 20, DIM);
    float bx = W / 2 - 130, by = H / 2 - 50;
    if (btn({bx, by, 260, 44}, "Нова гра", true, C(60, 90, 60))) res = 1;
    if (btn({bx, by + 56, 260, 44}, "Продовжити (збереження)", hasSave, C(60, 80, 100))) res = 2;
    if (btn({bx, by + 112, 260, 44}, "Вийти", true, C(100, 60, 60))) res = 3;
    r->text("Isometric 2.5D · C++17 · raylib", W / 2 - 110, H - 40, 15, DIM);
    return res;
}
int UI::occupation(int& chosen) {
    int W = GetScreenWidth(); int res = 0;
    DrawRectangle(0, 0, W, GetScreenHeight(), C(10, 12, 14));
    r->text("Професія першого вцілілого", W / 2 - 200, 60, 32, C(230, 210, 140));
    float y = 140;
    for (int o = 0; o < OCC_COUNT; o++) {
        Rectangle rc{(float)W / 2 - 330, y, 660, 66}; bool sel = chosen == o;
        DrawRectangleRec(rc, sel ? C(48, 70, 52) : C(28, 32, 36)); DrawRectangleLinesEx(rc, 1, sel ? C(170, 240, 170) : EDGE);
        r->text(occName(o), rc.x + 16, rc.y + 8, 24, TXT); r->text(occDesc(o), rc.x + 16, rc.y + 38, 16, DIM);
        if (over(rc) && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) chosen = o;
        y += 76;
    }
    if (btn({(float)W / 2 - 200, y + 20, 190, 44}, "Почати", true, C(60, 100, 60))) res = 1;
    if (btn({(float)W / 2 + 10, y + 20, 190, 44}, "Назад", true, C(90, 60, 60))) res = 2;
    return res;
}
int UI::pause() {
    int W = GetScreenWidth(), H = GetScreenHeight(); int res = 0;
    DrawRectangle(0, 0, W, H, C(0, 0, 0, 150));
    Rectangle rc{(float)W / 2 - 160, (float)H / 2 - 150, 320, 300}; panelBox(rc, "Пауза");
    float y = rc.y + 52;
    if (btn({rc.x + 30, y, 260, 40}, "Продовжити")) res = 1;
    y += 50;
    if (btn({rc.x + 30, y, 260, 40}, "Зберегти (F5)")) res = 2;
    y += 50;
    if (btn({rc.x + 30, y, 260, 40}, "Завантажити (F9)", hasSave)) res = 3;
    y += 50;
    if (btn({rc.x + 30, y, 260, 40}, "У головне меню", true, C(100, 60, 60))) res = 4;
    return res;
}
bool UI::over_screen(const Game& g) {
    int W = GetScreenWidth(), H = GetScreenHeight();
    DrawRectangle(0, 0, W, H, C(60, 0, 0, 170));
    r->text("КОЛОНІЯ ЗАГИНУЛА", W / 2 - 230, H / 2 - 130, 52, C(240, 90, 80));
    char b[160]; snprintf(b, sizeof b, "Колонія протрималася: %s    Вбито зомбі: %d", g.clockStr().c_str(), g.kills);
    r->text(b, W / 2 - r->textW(b, 20) / 2, H / 2 - 50, 20, TXT);
    return btn({(float)W / 2 - 110, (float)H / 2 + 10, 220, 44}, "У головне меню", true, C(90, 60, 60));
}
