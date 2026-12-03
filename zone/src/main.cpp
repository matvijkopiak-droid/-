// Зона виживання — точка входу: вікно raylib, цикл, ввід, збереження.
#include "ui.h"
#include "audio.h"
#include "textures.h"
#include <ctime>
#include <fstream>
#include <functional>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#ifdef __EMSCRIPTEN__
static const char* SAVE_FILE = "/saves/zone_save.dat";   // IDBFS: зберігається в браузері
static void syncSaves() { EM_ASM(FS.syncfs(false, function(e) {});); }
#else
static const char* SAVE_FILE = "zone_save.dat";
static void syncSaves() {}
#endif
static bool fileExists(const std::string& p) { std::ifstream f(p, std::ios::binary); return (bool)f; }

static Font loadFont() {
    std::vector<int> cp;
    for (int c = 32; c < 127; c++) cp.push_back(c);
    for (int c = 0xA0; c <= 0xFF; c++) cp.push_back(c);
    for (int c = 0x400; c <= 0x4FF; c++) cp.push_back(c);
    for (int c : {0x2014, 0x2013, 0x2026, 0x2019, 0x00D7, 0x2022, 0x2116}) cp.push_back(c);
    const char* cands[] = {"assets/DejaVuSans.ttf", "../assets/DejaVuSans.ttf", "../../assets/DejaVuSans.ttf", "DejaVuSans.ttf"};
    for (auto* c : cands) if (fileExists(c)) {
        Font f = LoadFontEx(c, 24, cp.data(), (int)cp.size());
        SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
        return f;
    }
    return Font{};
}

int main() {
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
#ifdef __EMSCRIPTEN__
    EM_ASM(try { FS.mkdir('/saves'); } catch (e) {} FS.mount(IDBFS, {}, '/saves'); FS.syncfs(true, function(e) {}););
#endif
    InitWindow(1280, 720, "Зона виживання");
    SetExitKey(KEY_NULL);
    SetTargetFPS(60);
    InitAudioDevice();
    texInit();
    Audio audio; audio.init();
    Game* gp = new Game(); Game& g = *gp;
    Renderer rend; rend.font = loadFont();
    UI ui; ui.r = &rend;
    Screen screen = SC_TITLE; int occ = 0; int prevSpeed = 1;
    bool quit = false, pauseFrame = false;
    bool boxing = false; Vector2 boxA{0, 0}; Vector2 panLast{0, 0}; float lastWorldClickT = -10; int lastWorldClickCid = -1;

    auto resetUi = [&]() { ui.panel = PN_NONE; ui.buildSel = -1; ui.help = false; ui.ctxOpen = false; ui.invOwner = -1; boxing = false; };
    auto startNew = [&]() {
        g.newGame((uint32_t)time(nullptr), (Occupation)occ, "Виживший");
        rend.snapCamera(g); rend.zoom = rend.zoomTarget = 1.f; resetUi(); screen = SC_PLAY;
    };
    auto doLoad = [&]() {
        if (g.load(SAVE_FILE)) { rend.snapCamera(g); screen = SC_PLAY; resetUi(); ui.tip("Гру завантажено"); }
        else ui.tip("Не вдалося завантажити");
    };
    auto doSave = [&]() { if (g.save(SAVE_FILE)) { syncSaves(); ui.tip("Гру збережено"); } else ui.tip("Помилка збереження"); };

    std::function<void()> frame = [&]() {
        float dt = GetFrameTime(); ui.begin(); ui.hasSave = fileExists(SAVE_FILE);
        if (screen == SC_PLAY) {
            Vec2 mw = rend.screenToWorld(g, GetMousePosition());
            bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL), shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
            bool god = g.controlled < 0;
            // ---- ввід
            if (IsKeyPressed(KEY_ESCAPE)) {
                if (ui.ctxOpen) ui.ctxOpen = false;
                else if (ui.help) ui.help = false;
                else if (ui.buildSel >= 0) ui.buildSel = -1;
                else if (ui.panel != PN_NONE) ui.panel = PN_NONE;
                else if (g.openContainer >= 0) g.openContainer = -1;
                else if (!g.sel.empty() && god) g.clearSel();
                else { screen = SC_PAUSE; pauseFrame = true; }
            }
            auto toggle = [&](Panel p) { ui.panel = ui.panel == p ? PN_NONE : p; ui.buildSel = -1; ui.ctxOpen = false; if (p == PN_INV) ui.invOwner = -1; };
            if (IsKeyPressed(KEY_I)) toggle(PN_INV);
            if (IsKeyPressed(KEY_C)) toggle(PN_CRAFT);
            if (IsKeyPressed(KEY_B)) toggle(PN_BUILD);
            if (IsKeyPressed(KEY_TAB)) toggle(PN_COLONY);
            if (IsKeyPressed(KEY_M)) toggle(PN_MAP);
            if (IsKeyPressed(KEY_F1)) ui.help = !ui.help;
            if (IsKeyPressed(KEY_F5)) doSave();
            if (IsKeyPressed(KEY_F9)) doLoad();
            if (IsKeyPressed(KEY_SPACE)) { if (g.speedIdx == 0) g.speedIdx = prevSpeed ? prevSpeed : 1; else { prevSpeed = g.speedIdx; g.speedIdx = 0; } }
            if (IsKeyPressed(KEY_F2)) g.speedIdx = 1;
            if (IsKeyPressed(KEY_F3)) g.speedIdx = 2;
            if (IsKeyPressed(KEY_F4)) g.speedIdx = 3;
            // загони: Ctrl+цифра — призначити, цифра — вибрати
            for (int d = 1; d <= 9; d++) if (IsKeyPressed(KEY_ZERO + d)) { if (ctrl) { g.assignSquad(d); ui.tip("Загін " + std::to_string(d)); } else { g.selectSquad(d); if (god) ui.snapCam = true; } }
            if (IsKeyPressed(KEY_ENTER) && !g.sel.empty()) { g.possess(g.sel[0]); ui.snapCam = true; }
            if (IsKeyPressed(KEY_G) && !god) { g.release(); ui.tip("Режим керівника"); }
            float wheel = GetMouseWheelMove();
            if (wheel != 0 && !ui.mouseOnUI()) rend.zoomTarget = clampv(rend.zoomTarget + wheel * .1f, .45f, 1.8f);
            if (IsKeyPressed(KEY_EQUAL)) rend.zoomTarget = std::min(1.8f, rend.zoomTarget + .1f);
            if (IsKeyPressed(KEY_MINUS)) rend.zoomTarget = std::max(.45f, rend.zoomTarget - .1f);
            if (god) {
                if (IsKeyPressed(KEY_LEFT_BRACKET)) g.viewZ = std::max(0, g.viewZ - 1);
                if (IsKeyPressed(KEY_RIGHT_BRACKET)) g.viewZ = std::min(LEVELS - 1, g.viewZ + 1);
            }

            float kx = (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT) ? 1.f : 0.f) - (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT) ? 1.f : 0.f);
            float ky = (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN) ? 1.f : 0.f) - (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP) ? 1.f : 0.f);
            Vector2 mp = GetMousePosition();
            if (god) {
                // камера керівника: WASD, краї екрана, середня кнопка
                int W = GetScreenWidth(), H = GetScreenHeight();
                if (!ui.mouseOnUI()) {
                    if (mp.x < 4) kx -= 1; if (mp.x > W - 5) kx += 1; if (mp.y < 4) ky -= 1; if (mp.y > H - 5) ky += 1;
                }
                float sp = 720.f / rend.zoom * dt;
                rend.camX += kx * sp; rend.camY += ky * sp * .6f;
                if (IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) { rend.camX -= (mp.x - panLast.x) / rend.zoom; rend.camY -= (mp.y - panLast.y) / rend.zoom; }
                panLast = mp;
                if (ui.snapCam) rend.snapCamera(g);
            } else {
                Vec2 dir((kx + ky) * .5f, (ky - kx) * .5f); dir = dir.norm();
                if (g.pl.sleeping && (kx != 0 || ky != 0)) g.wake();
                g.setMove(dir, shift, ctrl);
                g.setAim(mw);
                if (IsKeyPressed(KEY_E)) g.interact(shift);
                if (IsKeyPressed(KEY_V)) g.barricade(shift);
                if (IsKeyPressed(KEY_F)) g.toggleLight();
                if (IsKeyPressed(KEY_R)) g.reload();
                if (IsKeyPressed(KEY_Z)) { if (g.pl.sleeping) g.wake(); else g.trySleep(); }
            }
            // будівництво: привид + розміщення (працює в будь-якому режимі)
            rend.ghost = false;
            bool onUI = ui.mouseOnUI() || ui.help;
            if (ui.buildSel >= 0) {
                int gx = ftile(mw.x), gy = ftile(mw.y);
                rend.ghost = true; rend.ghostKind = (BuildKind)ui.buildSel; rend.ghostX = gx; rend.ghostY = gy;
                rend.ghostOk = g.blueprintSpotOk(rend.ghostKind, gx, gy, g.viewZ);
                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !onUI) g.placeBlueprint(rend.ghostKind, gx, gy);
                if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) ui.buildSel = -1;
            } else {
                // ПКМ — накази вибраним (не тим, ким керуємо)
                if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && !onUI && !g.sel.empty()) {
                    int si = g.pickSurvivor(mw, g.viewZ);
                    int tx = ftile(mw.x), ty = ftile(mw.y);
                    if (si >= 0) { g.orderRecruit(si); ui.tip("Іти до вцілілого"); }
                    else if (inMap(tx, ty, g.viewZ) && g.world.at(tx, ty, g.viewZ).bld >= 0) { g.orderScav(g.world.at(tx, ty, g.viewZ).bld); ui.tip("Обшукати будинок"); }
                    else g.orderMove(mw, g.viewZ);
                }
                if (god) {
                    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !onUI) { boxing = true; boxA = mp; }
                    if (boxing && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
                        boxing = false;
                        float dx = mp.x - boxA.x, dy = mp.y - boxA.y;
                        if (dx * dx + dy * dy < 36) {
                            int cid = g.pickPerson(mw, g.viewZ);
                            if (cid >= 0) {
                                if (cid == lastWorldClickCid && rend.time - lastWorldClickT < .4f) { g.possess(cid); ui.snapCam = true; }
                                else g.select(cid, shift);
                                lastWorldClickCid = cid; lastWorldClickT = rend.time;
                            } else if (!shift) g.clearSel();
                        } else {
                            Rectangle bx{std::min(mp.x, boxA.x), std::min(mp.y, boxA.y), std::fabs(dx), std::fabs(dy)};
                            if (!shift) g.clearSel();
                            for (auto& c : g.cols) {
                                const Player& p = c.inControl ? g.pl : static_cast<const Player&>(c);
                                if (!p.alive || p.z != g.viewZ) continue;
                                Vector2 sp = rend.P(p.pos.x, p.pos.y, p.z * LV);
                                if (sp.x >= bx.x && sp.x <= bx.x + bx.width && sp.y - 14 >= bx.y && sp.y - 14 <= bx.y + bx.height) g.select(c.cid, true);
                            }
                        }
                    }
                } else if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && !onUI) g.attack(mw);
            }
            if (!god) boxing = false;
            // ---- оновлення
            g.update(dt);
            rend.update(g, dt);
            Vec2 lp = g.focusPos(); int lz = g.viewZ;
            for (auto& e : g.sounds) audio.play(e, lp, lz);
            g.sounds.clear();
            if (g.gameOver) screen = SC_OVER;
        }
        // ---- малювання
        BeginDrawing();
        ClearBackground(Color{8, 9, 12, 255});
        switch (screen) {
            case SC_TITLE: { int r = ui.title(); if (r == 1) screen = SC_OCC; else if (r == 2) doLoad(); else if (r == 3) quit = true; break; }
            case SC_OCC: { int r = ui.occupation(occ); if (r == 1) startNew(); else if (r == 2) screen = SC_TITLE; break; }
            case SC_PLAY: case SC_PAUSE: case SC_OVER: {
                rend.draw(g);
                if (screen == SC_PLAY) {
                    if (boxing) {
                        Vector2 mp = GetMousePosition(); Rectangle bx{std::min(mp.x, boxA.x), std::min(mp.y, boxA.y), std::fabs(mp.x - boxA.x), std::fabs(mp.y - boxA.y)};
                        DrawRectangleRec(bx, Color{120, 220, 130, 40}); DrawRectangleLinesEx(bx, 1, Color{140, 240, 150, 220});
                    }
                    ui.hud(g);
                    if (g.openContainer >= 0) ui.container(g);
                    if (ui.panel == PN_INV) ui.inventory(g);
                    if (ui.panel == PN_CRAFT) ui.craft(g);
                    if (ui.panel == PN_BUILD) ui.build(g);
                    if (ui.panel == PN_COLONY) ui.colony(g);
                    if (ui.panel == PN_MAP) ui.worldMap(g);
                    if (ui.help) ui.helpScreen();
                    if (ui.snapCam && g.controlled < 0) rend.snapCamera(g);
                    if (g.controlled >= 0 && g.openContainer >= 0 && ui.panel == PN_NONE) ui.panel = PN_INV;
                } else if (screen == SC_PAUSE) {
                    ui.hud(g);
                    int r = ui.pause();
                    if (r == 1 || (!pauseFrame && IsKeyPressed(KEY_ESCAPE))) screen = SC_PLAY;
                    else if (r == 2) doSave();
                    else if (r == 3) doLoad();
                    else if (r == 4) screen = SC_TITLE;
                } else {
                    if (ui.over_screen(g)) screen = SC_TITLE;
                }
                break;
            }
        }
        pauseFrame = false;
        EndDrawing();
    };
#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop_arg([](void* f) { (*static_cast<std::function<void()>*>(f))(); }, &frame, 0, 1);
#else
    while (!WindowShouldClose() && !quit) frame();
#endif
    audio.shutdown(); CloseAudioDevice(); CloseWindow();
    delete gp;
    return 0;
}
