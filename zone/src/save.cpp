#include "game.h"
#include <fstream>

namespace {
struct W {
    std::ofstream o;
    template <class T> void p(const T& v) { o.write((const char*)&v, sizeof(T)); }
    void s(const std::string& s) { uint32_t n = (uint32_t)s.size(); p(n); o.write(s.data(), n); }
    void item(const Item& it) { p((uint8_t)it.id); p((int32_t)it.n); p((int32_t)it.ammo); }
    void inv(const Inventory& i) { uint32_t n = (uint32_t)i.items.size(); p(n); for (auto& it : i.items) item(it); }
};
struct R {
    std::ifstream i; bool ok = true;
    template <class T> void g(T& v) { i.read((char*)&v, sizeof(T)); if (!i) ok = false; }
    std::string s() { uint32_t n = 0; g(n); if (!ok || n > 4096) { ok = false; return ""; } std::string r(n, ' '); i.read(&r[0], n); if (!i) ok = false; return r; }
    Item item() { uint8_t id = 0; int32_t n = 0, a = 0; g(id); g(n); g(a); if (id >= I_COUNT) { ok = false; id = 0; } return {(ItemId)id, n, a}; }
    void inv(Inventory& v) {
        uint32_t n = 0; g(n); v.items.clear(); if (!ok || n > 8000) { ok = false; return; }
        for (uint32_t k = 0; k < n; k++) { Item it = item(); if (!ok) return; v.items.push_back(it); }
    }
};
const uint32_t MAGIC = 0x5A4F4E33;   // ZON3

void putPlayer(W& w, const Player& p) {
    w.s(p.name); w.p((uint8_t)p.occ); w.p(p.pos); w.p(p.z); w.p(p.face); w.p(p.hp); w.p(p.food); w.p(p.water); w.p(p.energy); w.p(p.endur);
    w.p(p.bleeding); w.p(p.infected); w.p(p.light); w.p(p.alive); w.p(p.sleeping); w.p(p.infHours); w.p(p.battery); w.p(p.wet); w.p(p.cold); w.p(p.sick);
    w.p(p.id); w.p(p.hair); w.p(p.skin);
    w.inv(p.inv); w.item(p.held); for (int s = 0; s < SL_COUNT; s++) w.item(p.worn[s]);
    for (int i = 0; i < SK_COUNT; i++) { w.p((int32_t)p.sk.lvl[i]); w.p(p.sk.xp[i]); }
    uint32_t nw = (uint32_t)p.wounds.size(); w.p(nw);
    for (auto& x : p.wounds) { w.p(x.part); w.p(x.kind); w.p(x.bandaged); w.p(x.dirty); w.p(x.infected); w.p(x.age); w.p(x.bandT); }
}
bool getPlayer(R& r, Player& p) {
    p.name = r.s(); uint8_t u; r.g(u); p.occ = (Occupation)std::min<int>(u, OCC_COUNT - 1);
    r.g(p.pos); r.g(p.z); r.g(p.face); r.g(p.hp); r.g(p.food); r.g(p.water); r.g(p.energy); r.g(p.endur);
    r.g(p.bleeding); r.g(p.infected); r.g(p.light); r.g(p.alive); r.g(p.sleeping); r.g(p.infHours); r.g(p.battery); r.g(p.wet); r.g(p.cold); r.g(p.sick);
    r.g(p.id); r.g(p.hair); r.g(p.skin);
    r.inv(p.inv); p.held = r.item(); for (int s = 0; s < SL_COUNT; s++) p.worn[s] = r.item();
    for (int i = 0; i < SK_COUNT; i++) { int32_t l; r.g(l); p.sk.lvl[i] = l; r.g(p.sk.xp[i]); }
    uint32_t nw; r.g(nw); if (!r.ok || nw > 64) return false;
    for (uint32_t k = 0; k < nw; k++) { Wound x; r.g(x.part); r.g(x.kind); r.g(x.bandaged); r.g(x.dirty); r.g(x.infected); r.g(x.age); r.g(x.bandT); p.wounds.push_back(x); }
    return r.ok;
}
}

bool Game::save(const std::string& path) const {
    W w; w.o.open(path, std::ios::binary); if (!w.o) return false;
    w.p(MAGIC); w.p(seed); w.p(minutes); w.p(speedIdx); w.p(kills); w.p(nextHordeDay); w.p(nextId); w.p(heliDone); w.p(hordeAnnounced);
    w.p(baseCenter); w.p(baseRadius); w.p(tapTainted); w.p(waterSafeOnly); w.p(raining); w.p(taintDay); w.p(rainLeft); w.p(rumorMask); w.p(exploredMask); w.p(radioT_);
    w.p(controlled >= 0 ? cols[controlled].cid : -1);
    // тайли: лише зміни відносно початкової генерації
    std::vector<uint32_t> diff;
    for (size_t i = 0; i < world.tiles.size(); i++) if (std::memcmp(&world.tiles[i], &world.tiles0[i], sizeof(Tile)) != 0) diff.push_back((uint32_t)i);
    uint32_t nd = (uint32_t)diff.size(); w.p(nd); for (uint32_t i : diff) { w.p(i); w.p(world.tiles[i]); }
    // туман війни: RLE
    {
        std::vector<std::pair<uint8_t, uint32_t>> runs;
        for (uint8_t v : world.seen) { if (!runs.empty() && runs.back().first == v) runs.back().second++; else runs.push_back({v, 1}); }
        uint32_t nr = (uint32_t)runs.size(); w.p(nr); for (auto& r : runs) { w.p(r.first); w.p(r.second); }
    }
    uint32_t nf = (uint32_t)world.furn.size(); w.p(nf);
    for (auto& f : world.furn) { w.p((uint8_t)f.kind); w.p(f.x); w.p(f.y); w.p(f.z); w.p(f.alive); w.p(f.searched); w.p(f.built); w.p(f.stage); w.p(f.timer); w.inv(f.inv); }
    uint32_t nz = (uint32_t)zs.size(); w.p(nz);
    for (auto& z : zs) { w.p(z.id); w.p(z.pos); w.p(z.z); w.p(z.face); w.p(z.hp); w.p((uint8_t)z.type); w.p((uint8_t)z.st); w.p(z.goal); w.p(z.goalZ); w.p(z.horde); w.p(z.alive); w.p(z.target); }
    uint32_t nc = (uint32_t)cols.size(); w.p(nc);
    for (auto& c : cols) {
        const Player& body = c.inControl ? pl : static_cast<const Player&>(c);
        w.p(c.cid); putPlayer(w, body); w.p(c.cid); // id перезаписується нижче
        w.p((uint8_t)c.job); w.p(c.post); w.p(c.postZ); w.p(c.squad); w.p(c.scavBld);
    }
    uint32_t nv = (uint32_t)survivors.size(); w.p(nv);
    for (auto& s : survivors) { w.p(s.id); w.s(s.name); w.p(s.pos); w.p(s.z); w.p((uint8_t)s.weapon); w.p(s.ammo); w.p(s.occ); }
    uint32_t nb = (uint32_t)bps.size(); w.p(nb);
    for (auto& b : bps) { w.p((uint8_t)b.kind); w.p(b.x); w.p(b.y); w.p(b.z); w.p(b.progress); w.p(b.alive); }
    return (bool)w.o;
}

bool Game::load(const std::string& path) {
    R r; r.i.open(path, std::ios::binary); if (!r.i) return false;
    uint32_t magic = 0; r.g(magic); if (magic != MAGIC) return false;
    Game* g2p = new Game(); Game& g2 = *g2p; struct Del { Game* p; ~Del() { delete p; } } del{g2p};
    uint32_t sd; r.g(sd);
    g2.world.generate(sd); g2.seed = sd;
    r.g(g2.minutes); r.g(g2.speedIdx); r.g(g2.kills); r.g(g2.nextHordeDay); r.g(g2.nextId); r.g(g2.heliDone); r.g(g2.hordeAnnounced);
    r.g(g2.baseCenter); r.g(g2.baseRadius); r.g(g2.tapTainted); r.g(g2.waterSafeOnly); r.g(g2.raining); r.g(g2.taintDay); r.g(g2.rainLeft); r.g(g2.rumorMask); r.g(g2.exploredMask); r.g(g2.radioT_);
    int ctl; r.g(ctl);
    uint32_t nd; r.g(nd); if (!r.ok || nd > g2.world.tiles.size()) return false;
    for (uint32_t k = 0; k < nd; k++) { uint32_t i; Tile t; r.g(i); r.g(t); if (!r.ok || i >= g2.world.tiles.size()) return false; g2.world.tiles[i] = t; }
    uint32_t nr; r.g(nr); if (!r.ok) return false;
    { size_t pos = 0; for (uint32_t k = 0; k < nr; k++) { uint8_t v; uint32_t n; r.g(v); r.g(n); if (!r.ok || pos + n > g2.world.seen.size()) return false; std::fill(g2.world.seen.begin() + pos, g2.world.seen.begin() + pos + n, v); pos += n; } }
    uint32_t nf; r.g(nf); if (!r.ok || nf > 400000) return false;
    g2.world.furn.clear(); g2.world.furnAt.assign(MAPW * MAPH * LEVELS, -1);
    for (uint32_t k = 0; k < nf; k++) {
        Furn f; uint8_t kd; r.g(kd); r.g(f.x); r.g(f.y); r.g(f.z); r.g(f.alive); r.g(f.searched); r.g(f.built); r.g(f.stage); r.g(f.timer); r.inv(f.inv);
        if (!r.ok || kd > F_PILE || !inMap(f.x, f.y, f.z)) return false;
        f.kind = (FurnKind)kd; g2.world.furn.push_back(f);
        if (f.alive) g2.world.furnAt[tileIdx(f.x, f.y, f.z)] = (int)k;
    }
    uint32_t nz; r.g(nz); if (!r.ok || nz > 20000) return false;
    for (uint32_t k = 0; k < nz; k++) {
        Zombie z; uint8_t ty, st; r.g(z.id); r.g(z.pos); r.g(z.z); r.g(z.face); r.g(z.hp); r.g(ty); r.g(st); r.g(z.goal); r.g(z.goalZ); r.g(z.horde); r.g(z.alive); r.g(z.target);
        z.type = (ZType)std::min<int>(ty, Z_BRUTE); z.st = (ZState)std::min<int>(st, ZS_CHASE); z.lastPos = z.pos; g2.zs.push_back(z);
    }
    uint32_t nc; r.g(nc); if (!r.ok || nc > 500) return false;
    for (uint32_t k = 0; k < nc; k++) {
        Colonist c; int cid; r.g(cid); if (!getPlayer(r, c)) return false; int dummy; r.g(dummy);
        c.cid = cid; c.id = cid; uint8_t jb; r.g(jb); r.g(c.post); r.g(c.postZ); r.g(c.squad); r.g(c.scavBld);
        c.job = (Job)std::min<int>(jb, J_COUNT - 1); c.wander = {-1, -1}; if (!r.ok) return false; g2.cols.push_back(c);
    }
    uint32_t nv; r.g(nv); if (!r.ok || nv > 500) return false;
    for (uint32_t k = 0; k < nv; k++) { Survivor s; uint8_t wp; r.g(s.id); s.name = r.s(); r.g(s.pos); r.g(s.z); r.g(wp); r.g(s.ammo); r.g(s.occ); if (wp >= I_COUNT) return false; s.weapon = (ItemId)wp; g2.survivors.push_back(s); }
    uint32_t nb; r.g(nb); if (!r.ok || nb > 20000) return false;
    for (uint32_t k = 0; k < nb; k++) { Blueprint b; uint8_t kd; r.g(kd); r.g(b.x); r.g(b.y); r.g(b.z); r.g(b.progress); r.g(b.alive); b.kind = (BuildKind)std::min<int>(kd, BK_COUNT - 1); g2.bps.push_back(b); }
    if (!r.ok) return false;
    world = std::move(g2.world); zs = std::move(g2.zs); cols = std::move(g2.cols); survivors = std::move(g2.survivors); bps = std::move(g2.bps);
    seed = g2.seed; minutes = g2.minutes; speedIdx = g2.speedIdx == 0 ? 1 : g2.speedIdx; kills = g2.kills; nextHordeDay = g2.nextHordeDay; nextId = g2.nextId;
    heliDone = g2.heliDone; hordeAnnounced = g2.hordeAnnounced; baseCenter = g2.baseCenter; baseRadius = g2.baseRadius;
    tapTainted = g2.tapTainted; waterSafeOnly = g2.waterSafeOnly; raining = g2.raining; taintDay = g2.taintDay; rainLeft = g2.rainLeft;
    rumorMask = g2.rumorMask; exploredMask = g2.exploredMask; radioT_ = g2.radioT_;
    pl = Player(); pl.alive = false; pl.id = -1; controlled = -1; sel.clear();
    log.clear(); sounds.clear(); gameOver = false; act = Action(); hover = Interact(); openContainer = -1; acc_ = 0; moveIn_ = {0, 0};
    for (int& c : zoneCount) c = 0;
    rng = Rng(seed * 7u + (uint32_t)minutes);
    turnQ_.clear(); pendingRecruit_.clear(); cacheT_ = 0;
    if (cols.empty()) return false;
    sel.push_back(ctl >= 0 && slot(ctl) ? ctl : cols[0].cid); viewZ = person(sel[0]) ? person(sel[0])->z : 0;
    refreshCache(); updateVisibility(); updateHover(); say("Гру завантажено.");
    return true;
}
