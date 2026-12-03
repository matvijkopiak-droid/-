#include "game.h"

const char* jobName(int j) {
    static const char* n[J_COUNT] = {"Відпочивати", "Іти до точки", "Йти за героєм", "Охороняти пост", "Збирати припаси", "Працювати на грядках", "Будувати", "Носити й кип'ятити воду"};
    return n[j];
}
const char* woundName(int k) {
    static const char* n[] = {"Подряпина", "Рвана рана", "Укус"};
    return n[k];
}
std::string Game::clockStr() const {
    int m = (int)std::fmod(minutes, 1440.0), h = m / 60, mm = m % 60;
    char b[64]; snprintf(b, sizeof b, "День %d, %02d:%02d", day(), h, mm);
    return b;
}
float Game::darkness() const {
    float h = hour();
    if (h >= 7 && h <= 19) return 0;
    if (h > 19 && h < 21.5f) return (h - 19) / 2.5f;
    if (h >= 21.5f || h < 5) return 1;
    return 1 - (h - 5) / 2.f;
}
float Game::ambientTemp() const { return 10.f + 7.f * std::sin((hour() - 9.f) / 24.f * 2 * PI_F) - (raining ? 4.f : 0.f); }
void Game::say(const std::string& s) { log.push_back(s); while (log.size() > 80) log.pop_front(); }
void Game::snd(Sfx id, Vec2 p, int z, float vol) { if (sounds.size() < 64) sounds.push_back({id, p, z, vol}); }
Vec2 Game::aimDir(Vec2 aim) const {
    Vec2 d = aim - pl.pos;
    if (d.len() < 0.05f) return {std::cos(pl.face), std::sin(pl.face)};
    return d.norm();
}
void Game::gainSkill(Player& p, int s, float xp) {
    if (s < 0 || s >= SK_COUNT) return;
    if (p.sk.addXp(s, xp) && (&p == &pl)) { say(std::string("Навичка підвищена: ") + skillName(s) + " " + std::to_string(p.sk[s])); snd(SFX_LEVELUP, p.pos, p.z, .8f); }
}
std::string Game::zoneName(int zi) const {
    char b[96]; snprintf(b, sizeof b, "Зона %c%d — %s", 'A' + zi % GRID, zi / GRID + 1, zoneKindName(world.zoneKind[zi]));
    return b;
}

// ------------------------------------------------------------------ люди
Player* Game::person(int cid) {
    if (cid < 0) return nullptr;
    if (controlled >= 0 && pl.id == cid && pl.alive) return &pl;
    for (auto& c : cols) if (!c.inControl && c.alive && c.cid == cid) return &c;
    return nullptr;
}
Colonist* Game::slot(int cid) { for (auto& c : cols) if (c.cid == cid) return &c; return nullptr; }
std::vector<Player*> Game::alivePeople() {
    std::vector<Player*> v;
    if (controlled >= 0 && pl.alive) v.push_back(&pl);
    for (auto& c : cols) if (!c.inControl && c.alive) v.push_back(&c);
    return v;
}
std::vector<int> Game::peopleIds() const {
    std::vector<int> v;
    for (auto& c : cols) if (c.inControl ? pl.alive : c.alive) v.push_back(c.cid);
    return v;
}
int Game::livingCount() const { return (int)peopleIds().size(); }
int Game::primary() const {
    if (controlled >= 0) return cols[controlled].cid;
    for (int id : sel) if (const_cast<Game*>(this)->person(id)) return id;
    auto ids = peopleIds(); return ids.empty() ? -1 : ids[0];
}
Vec2 Game::focusPos() const { const Player* p = person(primary()); return p ? p->pos : baseCenter; }
void Game::select(int cid, bool add) {
    if (!add) sel.clear();
    if (!isSel(cid)) sel.push_back(cid);
    if (Player* p = person(cid)) { if (controlled < 0) viewZ = p->z; }
}
bool Game::possess(int cid) {
    Colonist* s = slot(cid);
    if (!s || (!s->alive && !s->inControl)) return false;
    if (s->inControl) return true;
    if (controlled >= 0) release();
    s = slot(cid);
    int idx = (int)(s - &cols[0]);
    std::swap(static_cast<Player&>(*s), pl);
    s->inControl = true; controlled = idx;
    s->path.clear(); s->pi = 0;
    moveIn_ = {0, 0}; act = Action(); pl.sleeping = false; openContainer = -1;
    viewZ = pl.z; sel.clear(); sel.push_back(cid);
    say("Ви керуєте: " + pl.name + ".");
    return true;
}
void Game::release() {
    if (controlled < 0) return;
    Colonist& s = cols[controlled];
    std::swap(static_cast<Player&>(s), pl);
    s.inControl = false; controlled = -1; act = Action(); moveIn_ = {0, 0}; s.path.clear(); s.pi = 0; s.state = 0; s.targetFurn = -1;
    s.job = J_IDLE; openContainer = -1;
    if (s.alive) say("Ви більше не керуєте безпосередньо: " + s.name + " діє сам.");
}
int Game::pickPerson(Vec2 w, int z) const {
    int best = -1; float bd = .75f;
    for (auto& c : cols) {
        const Player& p = c.inControl ? pl : static_cast<const Player&>(c);
        if (!p.alive || p.z != z) continue;
        float d = dist(p.pos, w); if (d < bd) { bd = d; best = c.cid; }
    }
    return best;
}
int Game::pickSurvivor(Vec2 w, int z) const {
    int best = -1; float bd = .9f;
    for (size_t i = 0; i < survivors.size(); i++) { if (survivors[i].z != z) continue; float d = dist(survivors[i].pos, w); if (d < bd) { bd = d; best = (int)i; } }
    return best;
}
void Game::assignSquad(int n) { for (int id : sel) if (Colonist* c = slot(id)) c->squad = n; }
void Game::selectSquad(int n) {
    std::vector<int> v;
    for (auto& c : cols) if (c.squad == n && (c.inControl ? pl.alive : c.alive)) v.push_back(c.cid);
    if (v.empty()) return;
    sel = v; if (Player* p = person(v[0])) if (controlled < 0) viewZ = p->z;
}
void Game::orderMove(Vec2 p, int z) {
    int k = 0;
    for (int id : sel) { Colonist* c = slot(id); if (!c || c->inControl || !c->alive) continue;
        c->job = J_MOVE; c->post = p + Vec2((k % 3 - 1) * .8f, (k / 3 % 3 - 1) * .8f); c->postZ = z; c->path.clear(); c->pi = 0; c->state = 0; c->targetSrv = -1; k++; }
}
void Game::orderScav(int bld) {
    for (int id : sel) { Colonist* c = slot(id); if (!c || c->inControl || !c->alive) continue; c->job = J_SCAV; c->scavBld = bld; c->targetFurn = -1; c->state = 0; c->path.clear(); c->pi = 0; }
}
void Game::orderJob(Job j) {
    for (int id : sel) {
        Colonist* c = slot(id); if (!c || c->inControl || !c->alive) continue;
        c->job = j; c->path.clear(); c->pi = 0; c->state = 0; c->timer = 0; c->idleT = 0; c->targetFurn = -1; c->targetBp = -1;
        if (j == J_SCAV) c->scavBld = -1;
        if (j == J_GUARD) { c->post = c->pos; c->postZ = c->z; }
    }
}
void Game::orderRecruit(int si) {
    if (si < 0 || si >= (int)survivors.size()) return;
    for (int id : sel) { Colonist* c = slot(id); if (!c || c->inControl || !c->alive) continue;
        c->job = J_MOVE; c->post = survivors[si].pos; c->postZ = survivors[si].z; c->targetSrv = survivors[si].id; c->path.clear(); c->pi = 0; }
}
void Game::setBaseHere() { baseCenter = focusPos(); say("Центр бази перенесено."); }

// ------------------------------------------------------------------ стартовий набір
void Game::giveStarterKit(Player& p, Occupation occ, bool full) {
    p.occ = occ;
    p.worn[SL_SHIRT] = {rng.chance(.5f) ? I_TSHIRT : I_SHIRT, 1, 0};
    p.worn[SL_PANTS] = {I_JEANS, 1, 0};
    p.worn[SL_SHOES] = {rng.chance(.7f) ? I_SNEAKERS : I_BOOTS, 1, 0};
    p.hair = (uint8_t)rng.range(0, 4); p.skin = (uint8_t)rng.range(0, 3);
    p.held = {I_BAT, 1, 0};
    if (full) { p.inv.add(I_BEANS, 1); p.inv.add(I_BREAD, 1); p.inv.add(I_WATER, 1); p.inv.add(I_RAG, 2); }
    else if (rng.chance(.6f)) p.inv.add(rng.chance(.5f) ? I_BEANS : I_CHIPS, 1);
    switch (occ) {
        case OCC_POLICE: p.held = {I_PISTOL, 1, 15}; p.inv.add(I_AMMO9, 15); p.inv.add(I_BAT); p.worn[SL_VEST] = {I_VEST, 1, 0}; p.sk.lvl[SK_FIREARM] = 2; p.sk.lvl[SK_STRENGTH] = 1; break;
        case OCC_CARPENTER: p.inv.add(I_HAMMER); p.inv.add(I_SAW); if (full) { p.inv.add(I_PLANK, 6); p.inv.add(I_NAILS, 20); } p.sk.lvl[SK_CARPENTRY] = 3; p.sk.lvl[SK_STRENGTH] = 1; break;
        case OCC_NURSE: p.inv.add(I_FIRSTAID); p.inv.add(I_BANDAGE, 4); p.inv.add(I_PILLS, 2); p.inv.add(I_ANTISEPTIC); p.sk.lvl[SK_FIRSTAID] = 3; p.sk.lvl[SK_COOKING] = 1; break;
        case OCC_FARMER: p.held = {I_AXE, 1, 0}; p.inv.add(I_SEEDS, 6); p.worn[SL_HANDS] = {I_GLOVES, 1, 0}; p.sk.lvl[SK_FARMING] = 3; p.sk.lvl[SK_FORAGING] = 1; break;
        case OCC_BURGLAR: p.held = {I_KNIFE, 1, 0}; p.inv.add(I_FLASHLIGHT); p.inv.add(I_BATTERY, 2); p.worn[SL_HANDS] = {I_GLOVES, 1, 0}; p.sk.lvl[SK_LIGHTFOOT] = 3; p.sk.lvl[SK_SNEAK] = 2; break;
        default: break;
    }
    if (!full) for (int s : {SK_FORAGING, SK_CARPENTRY, SK_FARMING, SK_BLUNT, SK_BLADE, SK_FIRSTAID}) if (rng.chance(.5f)) p.sk.lvl[s] = std::max(p.sk.lvl[s], rng.range(1, 3));
}

// ------------------------------------------------------------------ нова гра
void Game::newGame(uint32_t sd, Occupation occ, const std::string& name) {
    seed = sd; rng = Rng(sd * 7u + 13u);
    world.generate(sd);
    zs.clear(); cols.clear(); survivors.clear(); bps.clear(); log.clear(); sounds.clear(); sel.clear(); turnQ_.clear(); pendingRecruit_.clear();
    vis.assign(MAPW * MAPH, 0);
    pl = Player(); pl.alive = false; pl.id = -1; controlled = -1;
    minutes = 8 * 60; speedIdx = 1; gameOver = false; act = Action(); hover = Interact();
    openContainer = -1; kills = 0; nextHordeDay = 3; nextId = 1; heliDone = false; hordeAnnounced = false;
    acc_ = 0; visT_ = 0; spawnT_ = 0; moveIn_ = {0, 0}; cacheT_ = 0; radioT_ = 0;
    tapTainted = false; waterSafeOnly = false; raining = false; rainLeft = 0; taintDay = rng.range(6, 10);
    rumorMask = 0; exploredMask = 0; for (int& c : zoneCount) c = 0;
    // перший колоніст
    Colonist c; c.cid = c.id = nextId++; c.name = name.empty() ? "Виживший" : name; c.pos = world.playerSpawn; c.z = 0;
    giveStarterKit(c, occ, true); c.post = c.pos; c.wander = c.pos; c.job = J_IDLE;
    cols.push_back(c);
    sel.push_back(c.cid); viewZ = 0; baseCenter = c.pos; baseRadius = 16;
    // спільна скриня у стартовому будинку
    {
        const Building& sb = world.buildings[world.startBuilding];
        for (int tries = 0; tries < 200; tries++) {
            int x = rng.range(sb.x + 1, sb.x + sb.w - 2), y = rng.range(sb.y + 1, sb.y + sb.h - 2);
            if (world.blocks(x, y, 0) || world.furnIndexAt(x, y, 0) >= 0 || world.at(x, y, 0).kind == TK_STAIR_UP) continue;
            if (dist(Vec2(x + .5f, y + .5f), c.pos) < 1.2f) continue;
            bool nearDoor = false;
            for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) if (world.at(x + dx, y + dy, 0).kind == TK_DOOR) nearDoor = true;
            if (nearDoor) continue;
            int fi = world.addFurn(F_CRATE, x, y, 0, true); Furn& f = world.furn[fi]; f.searched = true;
            f.inv.add(I_PLANK, 6); f.inv.add(I_NAILS, 24); f.inv.add(I_HAMMER); f.inv.add(I_SAW); f.inv.add(I_BEANS, 3); f.inv.add(I_WATER, 2); f.inv.add(I_RAG, 4); f.inv.add(I_BANDAGE, 2);
            f.inv.add(I_BOTTLE, 2); f.inv.add(I_POT); f.inv.add(I_SEEDS, 3);
            break;
        }
    }
    static const char* NAMES[] = {"Олег", "Марія", "Тарас", "Ірина", "Андрій", "Софія", "Максим", "Олена", "Дмитро", "Катерина", "Богдан", "Наталя", "Роман", "Оксана", "Юрій", "Леся"};
    for (size_t i = 0; i < world.survivorSpots.size(); i++) {
        Survivor s; s.id = nextId++; s.name = NAMES[(i * 7 + sd) % 16];
        s.pos = {world.survivorSpots[i].x + .5f, world.survivorSpots[i].y + .5f}; s.z = world.survivorSpots[i].z;
        int r = rng.range(0, 5); s.weapon = r < 3 ? I_BAT : (r < 5 ? I_KNIFE : I_PISTOL); s.ammo = s.weapon == I_PISTOL ? 10 : 0;
        s.occ = rng.range(0, OCC_COUNT - 1);
        survivors.push_back(s);
    }
    // зомбі за зонами
    static const int CAP[4] = {75, 50, 40, 28};
    int guard = 0, total = 0, want = 0;
    for (int zi = 0; zi < GRID * GRID; zi++) want += zi == world.startZone ? 34 : CAP[world.zoneKind[zi]];
    while (total < want && guard++ < 60000) {
        bool out = rng.chance(.55f);
        const auto& L = out ? world.outdoorTiles : world.indoorTiles;
        if (L.empty()) continue;
        PNode n = rng.pick(L);
        int zi = zoneOf({n.x + .5f, n.y + .5f}); int cap = zi == world.startZone ? 34 : CAP[world.zoneKind[zi]];
        if (zoneCount[zi] >= cap) continue;
        if (dist(Vec2(n.x + .5f, n.y + .5f), c.pos) < 26) continue;
        zoneCount[zi]++; total++;
        spawnZombie(n.x, n.y, n.z, false);
    }
    exploredMask |= 1u << world.startZone;
    updateVisibility(); updateHover(); refreshCache();
    say("Ви — керівник колонії. Вона починається з однієї людини: " + c.name + ".");
    say("Шукайте вцілілих по мапі (M), набирайте їх у загони й давайте накази. ПКМ — наказ, Enter — взяти під контроль.");
    say("F1 — довідка. Радіо іноді повідомляє, де чути живих.");
}

// ------------------------------------------------------------------ рух
bool Game::moveEntity(Vec2& pos, int z, Vec2 d, float r) {
    auto freeAt = [&](float x, float y) {
        return !world.blocks(ftile(x - r), ftile(y - r), z) && !world.blocks(ftile(x + r), ftile(y - r), z) &&
               !world.blocks(ftile(x - r), ftile(y + r), z) && !world.blocks(ftile(x + r), ftile(y + r), z);
    };
    bool moved = false;
    if (!freeAt(pos.x, pos.y)) { pos += d; return true; }
    if (d.x != 0 && freeAt(pos.x + d.x, pos.y)) { pos.x += d.x; moved = true; }
    if (d.y != 0 && freeAt(pos.x, pos.y + d.y)) { pos.y += d.y; moved = true; }
    return moved;
}
void Game::tryStairs(Vec2& pos, int& z, int& lx, int& ly) {
    int tx = ftile(pos.x), ty = ftile(pos.y);
    if (!inMap(tx, ty, z)) return;
    if (lx != tx || ly != ty) { lx = ly = -1; }
    uint8_t k = world.at(tx, ty, z).kind;
    if (lx == -1) {
        if (k == TK_STAIR_UP && z + 1 < LEVELS) { z++; lx = tx; ly = ty; }
        else if (k == TK_STAIR_DOWN && z > 0) { z--; lx = tx; ly = ty; }
    }
}
bool Game::tryOpenDoor(int x, int y, int z, bool byZombie) {
    if (!inMap(x, y, z)) return false;
    Tile& t = world.at(x, y, z);
    if (t.kind != TK_DOOR || (t.flags & (TF_OPEN | TF_BROKEN)) || (t.flags & TF_LOCKED) || t.barr > 0) return false;
    t.flags |= TF_OPEN;
    snd(SFX_DOOR, {x + .5f, y + .5f}, z, .7f);
    makeNoise({x + .5f, y + .5f}, z, byZombie ? 3.f : 4.f);
    return true;
}
void Game::setMove(Vec2 dir, bool sprint, bool sneak) { moveIn_ = dir.len() > 1 ? dir.norm() : dir; wantSprint_ = sprint; wantSneak_ = sneak; }
void Game::setAim(Vec2 p) { aimPos_ = p; Vec2 d = p - pl.pos; if (d.len() > 0.15f && pl.alive && !pl.sleeping) pl.face = std::atan2(d.y, d.x); }
float Game::carryCap(const Player& p) const { return 12 + 1.5f * p.sk[SK_STRENGTH] + (p.worn[SL_BACK].id == I_BACKPACK ? 8.f : 0.f); }

void Game::updatePlayer(float dt) {
    Player& p = pl; if (!p.alive || controlled < 0) return;
    p.atkCd = std::max(0.f, p.atkCd - dt); p.hitFlash = std::max(0.f, p.hitFlash - dt);
    bool want = moveIn_.len() > 0.01f && !p.sleeping;
    if (want && act.kind != A_NONE) cancelAction();
    p.moving = false; p.sprint = false;
    bool busy = act.kind != A_NONE || p.sleeping;
    float wt = p.inv.weight() + idef(p.held.id).weight;
    if (want && !busy) {
        bool sprint = wantSprint_ && !wantSneak_ && p.endur > 3 && p.energy > 8;
        p.sneak = wantSneak_ && !sprint;
        float sp = p.sneak ? 1.5f : (sprint ? 5.2f * (1 + .03f * p.sk[SK_SPRINT]) : 3.0f);
        float cap = carryCap(); if (wt > cap) sp *= std::max(.55f, cap / wt);
        if (p.hp < 25) sp *= .8f;
        if (p.energy < 10) sp *= .85f;
        Vec2 d = moveIn_ * (sp * dt);
        Vec2 probe = p.pos + moveIn_.norm() * .5f;
        tryOpenDoor(ftile(probe.x), ftile(probe.y), p.z, false);
        if (moveEntity(p.pos, p.z, d, .28f)) {
            p.moving = true; p.sprint = sprint;
            tryStairs(p.pos, p.z, p.lockX, p.lockY);
            p.stepT -= dt;
            if (p.stepT <= 0) {
                p.stepT = sprint ? .28f : (p.sneak ? .55f : .4f);
                float rad = sprint ? 14.f : (p.sneak ? 2.f : 7.f);
                rad *= (1 - .05f * p.sk[SK_LIGHTFOOT]);
                makeNoise(p.pos, p.z, rad); noiseR = rad; noiseShow = .6f;
                snd(SFX_STEP, p.pos, p.z, p.sneak ? .25f : .6f);
            }
            if (sprint) { p.endur -= 12 * (1 - .04f * p.sk[SK_SPRINT]) * dt; gainSkill(SK_SPRINT, .5f * dt); gainSkill(SK_FITNESS, .2f * dt); }
            else if (p.sneak) { gainSkill(SK_SNEAK, .25f * dt); gainSkill(SK_LIGHTFOOT, .1f * dt); }
            else { gainSkill(SK_FITNESS, .08f * dt); gainSkill(SK_LIGHTFOOT, .05f * dt); }
        }
    } else p.sneak = wantSneak_;
    if (!p.sprint) p.endur += (p.moving ? 3.f : 9.f) * (1 + .06f * p.sk[SK_FITNESS]) * dt;
    p.endur = clampv(p.endur, 0.f, 100.f);
    viewZ = p.z;
}

// ------------------------------------------------------------------ дії героя
void Game::startAction(ActKind k, float dur, int a, int b, int x, int y, int z) {
    act = Action(); act.kind = k; act.dur = std::max(.2f, dur); act.a = a; act.b = b; act.x = x; act.y = y; act.z = z;
}
void Game::cancelAction() { act = Action(); }
void Game::updateAction(float dt) {
    if (act.kind == A_NONE || !pl.alive) return;
    act.t += dt;
    if (act.t >= act.dur) finishAction();
}
void Game::finishAction() {
    Action a = act; act = Action();
    switch (a.kind) {
        case A_SEARCH: {
            if (a.a < 0 || a.a >= (int)world.furn.size()) break;
            world.furn[a.a].searched = true; openContainer = a.a;
            gainSkill(SK_FORAGING, 4); snd(SFX_PICK, pl.pos, pl.z, .6f); makeNoise(pl.pos, pl.z, 4);
            break;
        }
        case A_BUILD: {
            if (a.a < 0 || a.a >= (int)bps.size() || !bps[a.a].alive) break;
            completeBlueprint(bps[a.a]); gainSkill(SK_CARPENTRY, 10);
            break;
        }
        case A_BARRICADE: {
            Tile& t = world.at(a.x, a.y, a.z);
            if (a.b == 0) {
                if (t.barr < 4 && pl.inv.count(I_PLANK) >= 1 && pl.inv.count(I_NAILS) >= 2) {
                    pl.inv.take(I_PLANK, 1); pl.inv.take(I_NAILS, 2);
                    t.barr++; t.bhp = (uint8_t)std::min(250, 60 + 14 * pl.sk[SK_CARPENTRY]);
                    gainSkill(SK_CARPENTRY, 6); snd(SFX_WOOD, {a.x + .5f, a.y + .5f}, a.z); makeNoise({a.x + .5f, a.y + .5f}, a.z, 8);
                }
            } else if (t.barr > 0) { t.barr--; pl.inv.add(I_PLANK, 1); snd(SFX_WOOD, {a.x + .5f, a.y + .5f}, a.z); }
            break;
        }
        case A_RELOAD: {
            if (pl.held.id == I_NONE || idef(pl.held.id).type != IT_GUN) break;
            const ItemDef& d = idef(pl.held.id);
            int need = d.ammoCap - pl.held.ammo, have = pl.inv.count(d.ammoItem), t = std::min(need, have);
            if (t > 0) { pl.inv.take(d.ammoItem, t); pl.held.ammo += t; snd(SFX_CLICK, pl.pos, pl.z, .8f); }
            break;
        }
        case A_CRAFT: {
            const auto& R = recipes(); if (a.a < 0 || a.a >= (int)R.size()) break;
            const Recipe& r = R[a.a]; if (!canCraft(a.a)) break;
            for (auto& in : r.in) pl.inv.take(in.first, in.second);
            int n = r.outN; if (r.skill == SK_COOKING && pl.sk[SK_COOKING] >= 3 && (r.out == I_MEAL || r.out == I_SOUP)) n++;
            pl.inv.add(r.out, n); gainSkill(r.skill, 8); say(std::string("Створено: ") + r.name);
            snd(SFX_PICK, pl.pos, pl.z, .6f);
            break;
        }
        case A_CHOP: {
            Tile& t = world.at(a.x, a.y, a.z);
            if (t.kind == TK_TREE) { t.kind = TK_GRASS; pl.inv.add(I_LOG, 2 + (pl.sk[SK_STRENGTH] >= 3 ? 1 : 0)); gainSkill(SK_STRENGTH, 6); gainSkill(SK_FITNESS, 3); snd(SFX_WOOD, pl.pos, pl.z); makeNoise(pl.pos, pl.z, 10); }
            break;
        }
        case A_FARM: {
            if (a.a < 0 || a.a >= (int)world.furn.size()) break;
            Furn& f = world.furn[a.a]; if (!f.alive) break;
            if (a.b == 0 && f.stage == 0) {
                if (takeMaterial(I_SEEDS, 1) > 0) { f.stage = 1; f.timer = 0; gainSkill(SK_FARMING, 5); say("Насіння посаджено."); }
            } else if (a.b == 1 && f.stage == 3) {
                int n = 2 + pl.sk[SK_FARMING] / 2 + rng.range(0, 2);
                pl.inv.add(I_VEG, n); if (rng.chance(.6f)) pl.inv.add(I_SEEDS, 1);
                f.stage = 0; f.timer = 0; gainSkill(SK_FARMING, 12); say("Зібрано врожай: овочі ×" + std::to_string(n));
            }
            break;
        }
        default: break;
    }
}

// ------------------------------------------------------------------ наведення та взаємодія
void Game::updateHover() {
    hover = Interact();
    if (!pl.alive || pl.sleeping || controlled < 0) return;
    int px = ftile(pl.pos.x), py = ftile(pl.pos.y), z = pl.z;
    Vec2 fd(std::cos(pl.face), std::sin(pl.face));
    float best = 1e9f;
    auto consider = [&](IntKind k, int idx, int x, int y, const std::string& label, float bias) {
        Vec2 c(x + .5f, y + .5f); float d = dist(pl.pos, c);
        if (d > 1.9f) return;
        Vec2 dir = (c - pl.pos).norm();
        float score = d - .45f * (dir.x * fd.x + dir.y * fd.y) + bias;
        if (score < best) { best = score; hover.kind = k; hover.idx = idx; hover.x = x; hover.y = y; hover.z = z; hover.label = label; }
    };
    for (int dy = -2; dy <= 2; dy++)
        for (int dx = -2; dx <= 2; dx++) {
            int x = px + dx, y = py + dy; if (!inMap(x, y, z)) continue;
            const Tile& t = world.at(x, y, z);
            if (t.kind == TK_DOOR) {
                std::string l = t.barr > 0 ? "Двері (забарикадовано)" : (t.flags & TF_BROKEN) ? "Зламані двері" : (t.flags & TF_OPEN) ? "Зачинити двері" : (t.flags & TF_LOCKED) ? "Двері зачинено" : "Відчинити двері";
                consider(IK_DOOR, -1, x, y, l, 0);
            } else if (t.kind == TK_WINDOW) {
                std::string l = t.barr > 0 ? "Вікно (забарикадовано)" : (t.flags & TF_BROKEN) ? "Розбите вікно" : (t.flags & TF_OPEN) ? "Зачинити вікно" : "Відчинити вікно";
                consider(IK_WINDOW, -1, x, y, l, .1f);
            } else if (t.kind == TK_TREE) consider(IK_TREE, -1, x, y, "Зрубати дерево (потрібна сокира)", .5f);
            int fi = world.furnIndexAt(x, y, z);
            if (fi >= 0 && world.furn[fi].alive) {
                const Furn& f = world.furn[fi]; std::string n = furnName(f.kind); std::string l;
                if (furnIsContainer(f.kind)) l = (f.searched || f.built || f.kind == F_PILE) ? "Відкрити: " + n : "Обшукати: " + n;
                else if (f.kind == F_BED) l = "Спати";
                else if (f.kind == F_FARM) l = f.stage == 0 ? "Посадити насіння" : f.stage == 3 ? "Зібрати врожай" : "";
                else if (f.kind == F_BARREL) l = "Напитися з бочки (сира вода)   [Shift+E] налити в пляшку";
                else if (f.kind == F_SINK) l = "Напитися з крана (сира вода)   [Shift+E] налити в пляшку";
                if (!l.empty()) consider(IK_FURN, fi, x, y, l, 0);
            }
        }
    for (size_t i = 0; i < bps.size(); i++) {
        const Blueprint& b = bps[i]; if (!b.alive || b.z != z) continue;
        if (std::abs(b.x - px) <= 2 && std::abs(b.y - py) <= 2) consider(IK_BLUEPRINT, (int)i, b.x, b.y, std::string("Будувати: ") + buildDef(b.kind).name, -.2f);
    }
    for (size_t i = 0; i < survivors.size(); i++) {
        const Survivor& s = survivors[i]; if (s.z != z) continue;
        if (dist(s.pos, pl.pos) < 2.2f) consider(IK_SURVIVOR, (int)i, ftile(s.pos.x), ftile(s.pos.y), "Запросити до колонії: " + s.name, -.8f);
    }
}
void Game::interact(bool alt) {
    if (!pl.alive || pl.sleeping || act.kind != A_NONE || controlled < 0) return;
    int forage = pl.sk[SK_FORAGING];
    switch (hover.kind) {
        case IK_FURN: {
            Furn& f = world.furn[hover.idx];
            if (furnIsContainer(f.kind)) {
                if (f.searched || f.built || f.kind == F_PILE) { openContainer = hover.idx; snd(SFX_PICK, pl.pos, pl.z, .4f); }
                else startAction(A_SEARCH, 2.4f / (1 + .1f * forage), hover.idx);
            } else if (f.kind == F_BED) trySleep();
            else if (f.kind == F_FARM) {
                if (f.stage == 0) { if (hasMaterial(I_SEEDS, 1)) startAction(A_FARM, 3.f, hover.idx, 0); else say("Потрібне насіння."); }
                else if (f.stage == 3) startAction(A_FARM, 2.5f, hover.idx, 1);
            } else if (f.kind == F_BARREL || f.kind == F_SINK) {
                bool sink = f.kind == F_SINK;
                if (sink && day() >= WATER_CUTOFF_DAY) { say("З крана більше не тече вода."); break; }
                if (!sink && f.stage == 0) { say("Бочка порожня."); break; }
                if (alt) {
                    if (!pl.inv.take(I_BOTTLE, 1)) { say("Потрібна порожня пляшка."); break; }
                    pl.inv.add(I_WATER_RAW, 1, (sink && tapTainted) ? 1 : 0);
                    if (!sink) f.stage--;
                    say("Налито сиру воду. Її варто закип'ятити або знезаразити."); snd(SFX_EAT, pl.pos, pl.z, .6f);
                } else {
                    if (!sink) f.stage--;
                    drinkRaw(pl, sink && tapTainted, 35); snd(SFX_EAT, pl.pos, pl.z, .6f);
                }
            }
            break;
        }
        case IK_DOOR: {
            Tile& t = world.at(hover.x, hover.y, hover.z);
            if (t.barr > 0) { say("Забарикадовано. Shift+V — зняти."); break; }
            if (alt) {
                if ((t.flags & TF_BUILT) || world.indoor(ftile(pl.pos.x), ftile(pl.pos.y), pl.z)) {
                    t.flags ^= TF_LOCKED; t.flags &= ~TF_OPEN; say((t.flags & TF_LOCKED) ? "Двері замкнено." : "Двері відімкнено.");
                    snd(SFX_CLICK, {hover.x + .5f, hover.y + .5f}, hover.z, .7f);
                }
                break;
            }
            if (t.flags & TF_BROKEN) break;
            if (t.flags & TF_LOCKED) {
                if (world.indoor(ftile(pl.pos.x), ftile(pl.pos.y), pl.z)) { t.flags &= ~TF_LOCKED; say("Двері відімкнено."); }
                else say("Зачинено. Виламайте (удари) або шукайте інший вхід.");
                break;
            }
            t.flags ^= TF_OPEN; snd(SFX_DOOR, {hover.x + .5f, hover.y + .5f}, hover.z, .8f); makeNoise({hover.x + .5f, hover.y + .5f}, hover.z, 3);
            break;
        }
        case IK_WINDOW: {
            Tile& t = world.at(hover.x, hover.y, hover.z);
            if (t.barr > 0) { say("Забарикадовано. Shift+V — зняти."); break; }
            if (t.flags & TF_BROKEN) break;
            t.flags ^= TF_OPEN; snd(SFX_DOOR, {hover.x + .5f, hover.y + .5f}, hover.z, .5f);
            break;
        }
        case IK_BLUEPRINT: {
            Blueprint& b = bps[hover.idx];
            if (b.kind != BK_FARM && b.kind != BK_FIRE && !pl.inv.count(I_HAMMER)) { say("Потрібен молоток."); break; }
            startAction(A_BUILD, buildDef(b.kind).time / (1 + .12f * pl.sk[SK_CARPENTRY]), hover.idx);
            break;
        }
        case IK_SURVIVOR: recruit(hover.idx); break;
        case IK_TREE: {
            if (pl.held.id != I_AXE && !pl.inv.count(I_AXE)) { say("Потрібна сокира."); break; }
            startAction(A_CHOP, 6.f / (1 + .1f * pl.sk[SK_STRENGTH]), -1, -1, hover.x, hover.y, hover.z);
            break;
        }
        default: break;
    }
}
void Game::barricade(bool remove) {
    if (!pl.alive || pl.sleeping || act.kind != A_NONE || controlled < 0) return;
    if (hover.kind != IK_DOOR && hover.kind != IK_WINDOW) { say("Підійдіть до вікна або дверей."); return; }
    Tile& t = world.at(hover.x, hover.y, hover.z);
    if (remove) { if (t.barr == 0) return; startAction(A_BARRICADE, 2.f, -1, 1, hover.x, hover.y, hover.z); return; }
    if (t.barr >= 4) { say("Максимум 4 дошки."); return; }
    if (!pl.inv.count(I_HAMMER)) { say("Потрібен молоток."); return; }
    if (pl.inv.count(I_PLANK) < 1 || pl.inv.count(I_NAILS) < 2) { say("Потрібні дошка та 2 цвяхи."); return; }
    startAction(A_BARRICADE, 3.f / (1 + .1f * pl.sk[SK_CARPENTRY]), -1, 0, hover.x, hover.y, hover.z);
}
void Game::toggleLight() {
    if (controlled < 0) return;
    if (!pl.inv.count(I_FLASHLIGHT)) { say("У вас немає ліхтарика."); return; }
    if (!pl.light && pl.battery <= 0 && !pl.inv.count(I_BATTERY)) { say("Немає батарейок."); return; }
    if (!pl.light && pl.battery <= 0) { pl.inv.take(I_BATTERY, 1); pl.battery = 100; }
    pl.light = !pl.light; snd(SFX_CLICK, pl.pos, pl.z, .5f);
}
void Game::reload() {
    if (!pl.alive || act.kind != A_NONE || pl.sleeping || controlled < 0) return;
    if (pl.held.id == I_NONE || idef(pl.held.id).type != IT_GUN) return;
    const ItemDef& d = idef(pl.held.id);
    if (pl.held.ammo >= d.ammoCap) return;
    if (pl.inv.count(d.ammoItem) <= 0) { say("Немає набоїв."); return; }
    startAction(A_RELOAD, std::max(.8f, 2.2f - .15f * pl.sk[SK_FIREARM]));
}
void Game::trySleep() {
    if (!pl.alive || pl.sleeping || controlled < 0) return;
    if (pl.energy > 85) { say("Ви не хочете спати."); return; }
    for (auto& z : zs) if (z.alive && z.active && z.z == pl.z && z.st != ZS_IDLE && dist(z.pos, pl.pos) < 16) { say("Занадто небезпечно спати: зомбі поруч."); return; }
    sleepBed_ = false;
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
        int fi = world.furnIndexAt(ftile(pl.pos.x) + dx, ftile(pl.pos.y) + dy, pl.z);
        if (fi >= 0 && world.furn[fi].alive && world.furn[fi].kind == F_BED) sleepBed_ = true;
    }
    pl.sleeping = true; act = Action(); say(sleepBed_ ? "Ви лягли спати." : "Ви лягли спати просто на підлозі.");
}
void Game::wakeUp(Player& p, const char* why) {
    if (!p.sleeping) return;
    p.sleeping = false; if (&p == &pl) say(why);
}

// ------------------------------------------------------------------ кеші та основний цикл
void Game::refreshCache() {
    crateCache_.clear(); fireCache_.clear();
    for (size_t i = 0; i < world.furn.size(); i++) {
        const Furn& f = world.furn[i]; if (!f.alive) continue;
        if (f.kind == F_CRATE && f.built && inBase({f.x + .5f, f.y + .5f})) crateCache_.push_back((int)i);
        else if (f.kind == F_FIRE) fireCache_.push_back((int)i);
    }
}
void Game::updateVisibility() {
    float d = darkness();
    vis.assign(MAPW * MAPH, 0);
    for (Player* p : alivePeople()) {
        int r = (int)std::round(lerpf(17.f, 7.f, d));
        if (p->light) r = std::max(r, 13);
        world.computeVisible(ftile(p->pos.x), ftile(p->pos.y), p->z, r, p->z == viewZ ? &vis : nullptr);
        exploredMask |= 1u << zoneOf(p->pos);
    }
}
void Game::update(float dt) {
    if (gameOver || speedIdx == 0) return;
    float scale = (controlled >= 0 && pl.sleeping) ? 12.f : (speedIdx == 1 ? 1.f : speedIdx == 2 ? 2.f : 4.f);
    acc_ += std::min(dt, .1f) * scale;
    int n = 0;
    while (acc_ >= SIM_STEP && n < 60) { acc_ -= SIM_STEP; step(SIM_STEP); n++; if (gameOver) break; }
}
void Game::step(float dt) {
    float gm = dt * MIN_PER_SEC;
    minutes += gm; pathBudget_ = 14; noiseShow = std::max(0.f, noiseShow - dt);
    cacheT_ -= dt; if (cacheT_ <= 0) { cacheT_ = .5f; refreshCache(); }
    updatePlayer(dt); updateAction(dt);
    for (Player* p : alivePeople()) tickBody(*p, gm, p == &pl);
    updateZombies(dt); updateColonists(dt); updateFarms(gm); updateEvents(dt);
    // перетворення заражених
    for (auto& q : turnQ_) { spawnZombie(ftile(q.first.x), ftile(q.first.y), q.second, false); zs.back().active = true; zs.back().st = ZS_ALERT; zs.back().goal = baseCenter; zs.back().goalZ = 0; }
    turnQ_.clear();
    // вцілілі, яких знайшли
    for (int sid : pendingRecruit_) for (size_t i = 0; i < survivors.size(); i++) if (survivors[i].id == sid) { recruit((int)i); break; }
    pendingRecruit_.clear();
    visT_ += dt;
    if (visT_ >= .1f) { visT_ = 0; updateVisibility(); updateHover(); }
    if (controlled < 0) {
        cols.erase(std::remove_if(cols.begin(), cols.end(), [&](const Colonist& c) { return !c.alive && !c.inControl; }), cols.end());
        sel.erase(std::remove_if(sel.begin(), sel.end(), [&](int id) { return !person(id); }), sel.end());
    }
    if (livingCount() == 0 && !gameOver) { gameOver = true; say("Усі загинули. Колонії більше немає."); }
}
