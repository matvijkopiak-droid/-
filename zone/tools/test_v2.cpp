#include "../src/game.h"
#include <cstdio>
#include <chrono>
struct GameTest {
    static void hit(Game& g, Player& p, int n) { Zombie z; z.pos = p.pos; z.z = p.z; for (int i = 0; i < n; i++) g.hitPerson(p, z, 12); }
    static void drink(Game& g, Player& p, bool t) { g.drinkRaw(p, t, 30); }
    static void killTurn(Game& g, Player& p) { g.killPerson(p, "test"); }
    static size_t turnQ(Game& g) { return g.turnQ_.size(); }
};
int main() {
    auto t0 = std::chrono::steady_clock::now();
    Game g; g.newGame(12345, OCC_POLICE, "Тест");
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    printf("map %dx%d  gen+init %.0f ms  zombies %zu survivors %zu buildings %zu furn %zu startZone %d (%s)\n", MAPW, MAPH, ms, g.zs.size(), g.survivors.size(), g.world.buildings.size(), g.world.furn.size(), g.world.startZone, g.zoneName(g.world.startZone).c_str());
    printf("cols %zu ghost %d sel %zu crates %zu\n", g.cols.size(), g.ghost(), g.sel.size(), g.storageCrates().size());
    for (int i = 0; i < 20 * 60; i++) g.update(0.05f);
    // possess + sprint
    g.possess(g.cols[0].cid);
    printf("possessed: %d name %s alive %d\n", g.controlled, g.pl.name.c_str(), g.pl.alive);
    for (int i = 0; i < 20 * 20; i++) { g.setMove({1, 0}, true, false); g.update(0.05f); }
    g.setMove({0, 0}, false, false);
    // армор з журналів
    g.pl.inv.add(I_MAGAZINE, 20); g.pl.inv.add(I_RAG, 20);
    for (int r = 0; r < (int)recipes().size(); r++) if (std::string(recipes()[r].name).find("Журнальні") != std::string::npos || std::string(recipes()[r].name).find("Журнальний") != std::string::npos) {
        g.craft(r); for (int i = 0; i < 20 * 20; i++) g.update(0.05f);
    }
    for (size_t i = g.pl.inv.items.size(); i-- > 0;) if (idef(g.pl.inv.items[i].id).type == IT_CLOTH) g.wearItem(g.pl, (int)i);
    printf("armor: legs bite %.0f%% arms %.0f%% torso %.0f%% head %.0f%%\n", g.pl.protection(BP_LEGS, true) * 100, g.pl.protection(BP_ARMS, true) * 100, g.pl.protection(BP_TORSO, true) * 100, g.pl.protection(BP_HEAD, true) * 100);
    // удари зомбі
    g.pl.hp = 100; GameTest::hit(g, g.pl, 5);
    printf("wounds %zu hp %.0f infected %d bleeding %d\n", g.pl.wounds.size(), g.pl.hp, g.pl.infected, g.pl.bleeding);
    for (size_t i = 0; i < g.pl.inv.items.size(); i++) if (g.pl.inv.items[i].id == I_RAG) { g.pl.inv.add(I_BANDAGE, 3); break; }
    for (int k = 0; k < 4; k++) for (size_t i = 0; i < g.pl.inv.items.size(); i++) if (g.pl.inv.items[i].id == I_BANDAGE) { g.useItem(g.pl, (int)i); break; }
    printf("after bandage: bleeding %d bandaged %d\n", g.pl.bleeding, (int)std::count_if(g.pl.wounds.begin(), g.pl.wounds.end(), [](const Wound& w) { return w.bandaged; }));
    g.release();
    printf("cols after release %zu\n", g.cols.size()); if (g.cols.empty()) { printf("all dead (gameOver %d)\n", g.gameOver); return 0; }
    printf("released: ghost %d col0 alive %d hp %.0f\n", g.ghost(), g.cols[0].alive, g.cols[0].hp);
    // рекрутинг: вибрати, наказ до вцілілого
    Survivor s = g.survivors[0];
    g.cols[0].pos = s.pos + Vec2(3, 0); g.cols[0].z = s.z; g.cols[0].hp = 100; for (auto& z : g.zs) if (dist(z.pos, s.pos) < 30) z.alive = false;
    g.sel = {g.cols[0].cid}; g.orderRecruit(0);
    for (int i = 0; i < 20 * 60; i++) g.update(0.05f);
    printf("after recruit order: cols %zu survivors %zu\n", g.cols.size(), g.survivors.size());
    if (g.cols.empty()) { for (auto& l : g.log) printf("LOG: %s\n", l.c_str()); return 1; }
    // скарб-обшук будинку у стартовій зоні
    for (auto& c : g.cols) { c.pos = g.baseCenter; c.z = 0; }
    int b0 = g.world.startBuilding; g.sel.clear(); for (auto& c : g.cols) g.sel.push_back(c.cid);
    for (size_t i = 0; i < g.world.buildings.size(); i++) if ((int)i != b0 && dist(Vec2(g.world.buildings[i].x, g.world.buildings[i].y), g.baseCenter) < 40) { g.orderScav((int)i); printf("scav building %zu (%s)\n", i, g.world.buildings[i].name.c_str()); break; }
    for (int i = 0; i < 20 * 300; i++) g.update(0.05f);
    int cr = g.storageCrates().empty() ? -1 : g.storageCrates()[0];
    printf("after scav: crate items %zu | colonists alive %zu | statuses:", cr >= 0 ? g.world.furn[cr].inv.items.size() : 0, g.cols.size());
    for (auto& c : g.cols) printf(" '%s'", c.status.c_str()); printf("\n");
    // забруднена вода
    g.tapTainted = true; Player* p0 = g.person(g.cols[0].cid);
    GameTest::drink(g, *p0, true);
    printf("tainted drink -> infected %d infHours %.0f\n", p0->infected, p0->infHours);
    p0->infHours = .5f; GameTest::killTurn(g, *p0);
    printf("dead: zombies queue %zu alive %d\n", GameTest::turnQ(g), g.cols[0].alive);
    // save/load
    bool sv = g.save("/tmp/zone_v2.sav"); Game h; bool ld = h.load("/tmp/zone_v2.sav");
    printf("save %d load %d cols %zu/%zu zs %zu/%zu furn %zu/%zu\n", sv, ld, g.cols.size(), h.cols.size(), g.zs.size(), h.zs.size(), g.world.furn.size(), h.world.furn.size());
    long sz = 0; { FILE* f = fopen("/tmp/zone_v2.sav", "rb"); fseek(f, 0, SEEK_END); sz = ftell(f); fclose(f); } printf("save size %ld KB\n", sz / 1024);
    auto t1 = std::chrono::steady_clock::now();
    for (int i = 0; i < 20 * 60 * 30 && !h.gameOver; i++) h.update(0.05f);
    double ms2 = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t1).count();
    printf("long run 30 min: %s gameOver %d zombies %zu cols %zu kills %d (%.0f ms, %.2f ms/step)\n", h.clockStr().c_str(), h.gameOver, h.zs.size(), h.cols.size(), h.kills, ms2, ms2 / (20 * 60 * 30));
    return 0;
}
