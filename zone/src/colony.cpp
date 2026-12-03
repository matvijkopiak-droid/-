// ШІ колонії: накази, роботи, бій, харчування, лікування.
#include "game.h"

void Game::recruit(int si) {
    if (si < 0 || si >= (int)survivors.size()) return;
    Survivor s = survivors[si]; survivors.erase(survivors.begin() + si);
    Colonist c; c.cid = c.id = s.id; c.name = s.name; c.pos = s.pos; c.z = s.z; c.post = s.pos; c.postZ = s.z; c.wander = s.pos;
    giveStarterKit(c, (Occupation)clampv(s.occ, 0, (int)OCC_COUNT - 1), false);
    if (s.weapon != I_BAT) { c.inv.add(s.weapon, 1, s.ammo); }
    if (s.weapon == I_PISTOL) c.inv.add(I_AMMO9, 8);
    c.food = rng.f(55, 85); c.water = rng.f(55, 85); c.energy = rng.f(60, 90);
    autoEquip(c);
    cols.push_back(c);
    say("Вцілілий " + s.name + " приєднався до колонії! (" + occName(c.occ) + ")"); snd(SFX_LEVELUP, s.pos, s.z, .8f);
}

// ------------------------------------------------------------------ рух колоніста
bool Game::colGoTo(Colonist& c, Vec2 target, int tz, float stop, float speed, float dt) {
    if (c.z == tz && dist(c.pos, target) <= stop) { c.path.clear(); c.pi = 0; return true; }
    c.repathT -= dt;
    if (dist(c.wander, target) > .6f || c.wander.x < 0 || (c.pi >= (int)c.path.size() && c.repathT <= 0) || c.repathT < -3) {
        if (c.repathT <= 0) {
            c.wander = target; c.repathT = 1.2f;
            pathTo(c.path, c.pi, c.pos, c.z, target, tz, PM_HUMAN, 9000);
        }
    }
    if (c.pi < (int)c.path.size()) {
        float dummy = c.face; bool before = c.moving;
        followPath(c.path, c.pi, c.pos, c.z, speed, dt, c.lockX, c.lockY, .28f, dummy, false, nullptr, nullptr);
        c.face = dummy; tryStairs(c.pos, c.z, c.lockX, c.lockY); c.moving = true; (void)before;
    }
    return c.z == tz && dist(c.pos, target) <= stop;
}

// чи є сенс їсти/пити: повертає true, якщо людина зайнята цим
static bool isDrinkRaw(ItemId id) { return id == I_WATER_RAW; }
void Game::colEatDrink(Colonist& c) {
    bool hungry = c.food < 50, thirsty = c.water < 50;
    if (!hungry && !thirsty) return;
    auto pickFrom = [&](Inventory& inv) -> bool {
        int bi = -1; float bs = 0;
        for (size_t i = 0; i < inv.items.size(); i++) {
            const ItemDef& d = idef(inv.items[i].id);
            if (d.type != IT_FOOD && d.type != IT_DRINK) continue;
            if (isDrinkRaw(inv.items[i].id) && waterSafeOnly) continue;
            float need = (hungry ? d.food : 0) + (thirsty ? d.water * 1.2f : 0);
            if (isDrinkRaw(inv.items[i].id)) need *= .7f;
            if (need > bs) { bs = need; bi = (int)i; }
        }
        if (bi < 0) return false;
        Item it = inv.items[bi];
        if (&inv != &c.inv) { inv.removeAt(bi, 1); c.inv.add(it.id, 1, it.ammo); }
        for (int k = (int)c.inv.items.size() - 1; k >= 0; k--) if (c.inv.items[k].id == it.id) { applyUse(c, k); break; }
        return true;
    };
    if (pickFrom(c.inv)) return;
    for (int i : storageCrates()) if (pickFrom(world.furn[i].inv)) return;
}

static bool isFightWeapon(const Player& p) { return p.held.id != I_NONE; }

// ------------------------------------------------------------------ окремий колоніст
void Game::updateColonist(Colonist& c, float dt) {
    c.atkCd = std::max(0.f, c.atkCd - dt); c.hitFlash = std::max(0.f, c.hitFlash - dt);
    c.moving = false;
    // найближча загроза
    Zombie* th = nullptr; float td = 1e9f;
    for (auto& z : zs) {
        if (!z.alive || z.z != c.z) continue;
        float d = dist(z.pos, c.pos);
        if (d < td && d < 9 && world.los(c.pos.x, c.pos.y, z.pos.x, z.pos.y, c.z)) { td = d; th = &z; }
    }
    if (c.sleeping) {
        if (th || c.energy >= 95 || (!isNight() && c.energy > 60)) { c.sleeping = false; }
        else { c.status = "спить"; return; }
    }
    // догляд за собою
    c.careT -= dt;
    if (c.careT <= 0) {
        c.careT = 2.f;
        if (!th) autoEquip(c);
        for (size_t i = 0; i < c.wounds.size(); i++) {
            Wound& w = c.wounds[i];
            if (!w.bandaged) { if (c.inv.count(I_BANDAGE)) bandageWound(c, (int)i, I_BANDAGE); else if (c.inv.count(I_RAG) && w.kind != W_SCRATCH) bandageWound(c, (int)i, I_RAG); }
        }
        for (size_t i = 0; i < c.inv.items.size(); i++) {
            ItemId id = c.inv.items[i].id; bool dirty = false, inf = false;
            for (auto& w : c.wounds) { dirty |= w.dirty; inf |= w.infected; }
            if ((id == I_ANTISEPTIC && (dirty || inf)) || (id == I_ANTIBIO && inf) || (id == I_PILLS && c.hp < 50)) { applyUse(c, (int)i); break; }
        }
        colEatDrink(c);
    }
    // їжа/вода: якщо хочеться пити, а напоїв немає — до джерела (сира вода, ризик!)
    if (!th && c.water < 30 && !waterSafeOnly) {
        bool has = false;
        for (auto& it : c.inv.items) if (idef(it.id).water > 0) has = true;
        if (!has && storageDrink() == 0) {
            int best = -1; float bd = 1e9f;
            for (size_t i = 0; i < world.furn.size(); i++) {
                const Furn& f = world.furn[i];
                if (!f.alive || f.z != c.z) continue;
                bool src = (f.kind == F_SINK && day() < WATER_CUTOFF_DAY) || (f.kind == F_BARREL && f.stage > 0);
                if (!src) continue;
                float d = dist(Vec2(f.x + .5f, f.y + .5f), c.pos); if (d < bd && d < 60) { bd = d; best = (int)i; }
            }
            if (best >= 0) {
                Furn& f = world.furn[best]; c.status = "іде пити сиру воду";
                if (colGoTo(c, {f.x + .5f, f.y + .5f}, f.z, 1.5f, 3.2f, dt)) {
                    bool sink = f.kind == F_SINK; if (!sink) f.stage--;
                    drinkRaw(c, sink && tapTainted, 40); snd(SFX_EAT, c.pos, c.z, .5f);
                }
                return;
            }
        }
    }
    if (th) {
        c.fleeing = c.hp < 30;
        if (c.fleeing) {
            Vec2 away = (c.pos - th->pos).norm();
            Vec2 target = baseCenter; if (dist(c.pos, baseCenter) < 4) target = c.pos + away * 6;
            colGoTo(c, target, c.z, 1.f, 3.2f, dt); c.status = "тікає"; return;
        }
        c.status = "бореться";
        if (c.held.id != I_NONE && idef(c.held.id).type == IT_GUN && c.held.ammo <= 0) autoEquip(c);
        const ItemDef& d = idef(c.held.id);
        Vec2 dir = (th->pos - c.pos).norm(); c.face = std::atan2(dir.y, dir.x);
        if (c.held.id != I_NONE && d.type == IT_GUN && c.held.ammo > 0 && td < d.range) {
            if (c.atkCd <= 0) {
                c.atkCd = d.cd + .3f; c.held.ammo--;
                if (c.held.id == I_SHOTGUN) { for (int i = 0; i < 6; i++) shootRay(c, c.pos, dir, c.z, d.range, d.dmgMin / 3.f + rng.f(0, (d.dmgMax - d.dmgMin) / 3.f), 0, .22f); }
                else shootRay(c, c.pos, dir, c.z, d.range, rng.f(d.dmgMin, d.dmgMax), c.held.id == I_RIFLE ? 2 : 0, std::max(.03f, .09f - .008f * c.sk[SK_FIREARM]));
                snd(c.held.id == I_PISTOL ? SFX_PISTOL : c.held.id == I_SHOTGUN ? SFX_SHOTGUN : SFX_RIFLE, c.pos, c.z, 1.f);
                makeNoise(c.pos, c.z, d.noise);
            }
            return;
        }
        float reach = (isFightWeapon(c) && d.type == IT_MELEE) ? d.range : 1.2f;
        if (td > reach * .8f) { colGoTo(c, th->pos, c.z, reach * .7f, 3.0f, dt); }
        else if (c.atkCd <= 0) {
            c.atkCd = std::max(.5f, d.cd);
            int sk = d.skill == SK_BLADE ? c.sk[SK_BLADE] : c.sk[SK_BLUNT];
            if (rng.chance(.55f + .05f * sk)) zombieDamage(*th, rng.f(std::max(5.f, d.dmgMin), std::max(9.f, d.dmgMax)) * (1 + .04f * c.sk[SK_STRENGTH]), c.pos, .45f, c.id);
            gainSkill(c, d.skill == SK_BLADE ? SK_BLADE : SK_BLUNT, 1.5f);
            snd(SFX_SWING, c.pos, c.z, .5f);
        }
        return;
    }
    c.fleeing = false;
    // знайшли вцілілого?
    for (auto& s : survivors) if (s.z == c.z && dist(s.pos, c.pos) < 2.6f) {
        bool queued = std::find(pendingRecruit_.begin(), pendingRecruit_.end(), s.id) != pendingRecruit_.end();
        if (!queued) { pendingRecruit_.push_back(s.id); say(c.name + " знайшов вцілілого: " + s.name + "!"); }
    }
    // сон
    if (c.job != J_GUARD && ((isNight() && c.energy < 70 && inBase(c.pos)) || c.energy < 15)) { c.sleeping = true; c.status = "спить"; return; }
    switch (c.job) {
        case J_IDLE: c.status = c.status == "на місці" ? c.status : "відпочиває"; break;
        case J_MOVE: {
            c.status = "іде до точки";
            if (colGoTo(c, c.post, c.postZ, 1.2f, 3.0f, dt)) { c.job = J_IDLE; c.status = "на місці"; c.targetSrv = -1; }
            break;
        }
        case J_FOLLOW: {
            c.status = "іде за героєм";
            if (controlled >= 0 && pl.alive && (dist(c.pos, pl.pos) > 3.2f || c.z != pl.z)) colGoTo(c, pl.pos, pl.z, 2.4f, pl.sprint ? 4.6f : 3.0f, dt);
            break;
        }
        case J_GUARD: {
            c.status = "на посту";
            if (c.z != c.postZ || dist(c.pos, c.post) > 1.5f) colGoTo(c, c.post, c.postZ, 1.0f, 3.0f, dt);
            break;
        }
        case J_BUILD: {
            Blueprint* b = (c.targetBp >= 0 && c.targetBp < (int)bps.size() && bps[c.targetBp].alive) ? &bps[c.targetBp] : nullptr;
            if (!b) { c.targetBp = -1; float bd = 1e9f; for (size_t i = 0; i < bps.size(); i++) if (bps[i].alive) { float d = dist(Vec2(bps[i].x + .5f, bps[i].y + .5f), c.pos); if (d < bd) { bd = d; c.targetBp = (int)i; } } if (c.targetBp >= 0) b = &bps[c.targetBp]; }
            if (!b) { c.status = "немає чого будувати"; break; }
            c.status = "будує";
            Vec2 t(b->x + .5f, b->y + .5f);
            if (colGoTo(c, t, b->z, 1.6f, 3.0f, dt)) {
                b->progress += dt * (.6f + .15f * c.sk[SK_CARPENTRY]);
                if (b->progress >= buildDef(b->kind).time) { completeBlueprint(*b); c.targetBp = -1; gainSkill(c, SK_CARPENTRY, 10); }
            }
            break;
        }
        case J_FARM: {
            Furn* f = (c.targetFurn >= 0 && c.targetFurn < (int)world.furn.size() && world.furn[c.targetFurn].alive) ? &world.furn[c.targetFurn] : nullptr;
            if (f && !(f->kind == F_FARM && (f->stage == 0 || f->stage == 3))) { f = nullptr; c.targetFurn = -1; }
            c.searchT -= dt;
            if (!f && c.searchT <= 0) {
                c.searchT = 1.5f; float bd = 1e9f; bool seeds = hasMaterial(I_SEEDS, 1);
                for (size_t i = 0; i < world.furn.size(); i++) {
                    Furn& g = world.furn[i];
                    if (!g.alive || g.kind != F_FARM || !(g.stage == 3 || (g.stage == 0 && seeds))) continue;
                    float d = dist(Vec2(g.x + .5f, g.y + .5f), c.pos); if (d < bd) { bd = d; c.targetFurn = (int)i; }
                }
                if (c.targetFurn >= 0) f = &world.furn[c.targetFurn];
            }
            if (!f) { c.status = "грядки не потребують роботи"; break; }
            c.status = "працює на грядці";
            Vec2 t(f->x + .5f, f->y + .5f);
            if (colGoTo(c, t, f->z, 1.3f, 3.0f, dt)) {
                c.timer += dt;
                if (c.timer > 3.5f) {
                    c.timer = 0;
                    if (f->stage == 0) { if (takeMaterial(I_SEEDS, 1) > 0) { f->stage = 1; f->timer = 0; } }
                    else if (f->stage == 3) {
                        int n = 2 + c.sk[SK_FARMING] / 2 + rng.range(0, 2);
                        auto cr = storageCrates();
                        Inventory& dst = cr.empty() ? c.inv : world.furn[cr[0]].inv;
                        dst.add(I_VEG, n); if (rng.chance(.6f)) dst.add(I_SEEDS, 1);
                        f->stage = 0; f->timer = 0; gainSkill(c, SK_FARMING, 12);
                    }
                    c.targetFurn = -1;
                }
            }
            break;
        }
        case J_WATER: {
            auto crates = storageCrates();
            if (crates.empty()) { c.status = "потрібна скриня на базі"; break; }
            if (storageDrink() >= 10 + 3 * livingCount() && c.inv.count(I_WATER_RAW) == 0) { c.status = "води достатньо"; break; }
            Furn& cr = world.furn[crates[0]]; Vec2 crp(cr.x + .5f, cr.y + .5f);
            auto toCrate = [&]() { return colGoTo(c, crp, cr.z, 1.6f, 3.0f, dt); };
            if (c.inv.count(I_WATER) > 0) {   // здати чисту воду
                c.status = "несе чисту воду на склад";
                if (toCrate()) { int n = c.inv.count(I_WATER); c.inv.take(I_WATER, n); cr.inv.add(I_WATER, n); }
                break;
            }
            if (c.inv.count(I_WATER_RAW) > 0) {   // кип'ятити
                if (!c.inv.count(I_POT)) {
                    int have = storageCount(I_POT);
                    if (!have) { c.status = "потрібна каструля"; break; }
                    c.status = "іде по каструлю";
                    if (toCrate()) for (int i : crates) if (world.furn[i].inv.take(I_POT, 1)) { c.inv.add(I_POT, 1); break; }
                    break;
                }
                int fire = -1; float bd = 1e9f;
                for (int fi : fireCache_) { const Furn& f = world.furn[fi]; if (!f.alive || !inBase({f.x + .5f, f.y + .5f})) continue; float d = dist(Vec2(f.x + .5f, f.y + .5f), c.pos); if (d < bd) { bd = d; fire = fi; } }
                if (fire < 0) { c.status = "потрібне вогнище на базі"; break; }
                const Furn& f = world.furn[fire]; c.status = "кип'ятить воду";
                if (colGoTo(c, {f.x + .5f, f.y + .5f}, f.z, 2.2f, 3.0f, dt)) {
                    c.timer += dt;
                    if (c.timer > 5.f) { c.timer = 0; if (c.inv.take(I_WATER_RAW, 1)) { c.inv.add(I_WATER, 1); gainSkill(c, SK_COOKING, 3); } }
                }
                break;
            }
            // набрати сиру воду
            if (!c.inv.count(I_BOTTLE)) {
                if (!storageCount(I_BOTTLE)) { c.status = "немає порожніх пляшок"; break; }
                c.status = "іде по пляшки";
                if (toCrate()) { int n = 0; for (int i : crates) while (n < 4 && world.furn[i].inv.take(I_BOTTLE, 1)) { c.inv.add(I_BOTTLE, 1); n++; } }
                break;
            }
            int best = -1; float bd = 1e9f;
            for (size_t i = 0; i < world.furn.size(); i++) {
                const Furn& f = world.furn[i];
                if (!f.alive || f.z != c.z) continue;
                bool src = (f.kind == F_SINK && day() < WATER_CUTOFF_DAY) || (f.kind == F_BARREL && f.stage > 0);
                if (!src || !inBase({f.x + .5f, f.y + .5f}) ) continue;
                float d = dist(Vec2(f.x + .5f, f.y + .5f), c.pos); if (d < bd) { bd = d; best = (int)i; }
            }
            if (best < 0) { c.status = "немає джерела води на базі"; break; }
            Furn& f = world.furn[best]; c.status = "набирає воду";
            if (colGoTo(c, {f.x + .5f, f.y + .5f}, f.z, 1.5f, 3.0f, dt)) {
                c.timer += dt;
                if (c.timer > 2.f) { c.timer = 0; bool sink = f.kind == F_SINK; if (c.inv.take(I_BOTTLE, 1)) { c.inv.add(I_WATER_RAW, 1, (sink && tapTainted) ? 1 : 0); if (!sink) f.stage--; } }
            }
            break;
        }
        case J_SCAV: {
            auto crates = storageCrates();
            float cw = c.inv.weight(), cap = carryCap(c);
            bool full = cw > cap - 3.f;
            // повернутися здати здобич
            if (c.state == 2 || full) {
                if (crates.empty()) { c.status = full ? "немає скрині — повний рюкзак" : "немає скрині для здачі"; c.state = 0; break; }
                Furn& cr = world.furn[crates[0]];
                c.status = "несе здобич на базу";
                if (colGoTo(c, {cr.x + .5f, cr.y + .5f}, cr.z, 1.6f, 3.0f, dt)) {
                    ItemId keep = (c.held.id != I_NONE && idef(c.held.id).type == IT_GUN) ? idef(c.held.id).ammoItem : I_NONE;
                    std::vector<Item> stay;
                    for (auto& it : c.inv.items) { if (it.id == keep || it.id == I_HAMMER) stay.push_back(it); else cr.inv.add(it.id, it.n, it.ammo); }
                    c.inv.items = stay; c.state = 0; c.targetFurn = -1; gainSkill(c, SK_FORAGING, 3);
                    if (c.scavBld >= 0 && c.timer < 0) { c.job = J_IDLE; c.timer = 0; c.status = "будинок обшукано"; }
                }
                break;
            }
            if (c.hp < 50) { c.status = "лікується"; colGoTo(c, baseCenter, 0, 3.f, 3.f, dt); break; }
            Furn* f = (c.targetFurn >= 0 && c.targetFurn < (int)world.furn.size() && world.furn[c.targetFurn].alive && !world.furn[c.targetFurn].searched) ? &world.furn[c.targetFurn] : nullptr;
            c.searchT -= dt;
            if (!f && c.searchT <= 0) {
                c.searchT = 1.2f; c.targetFurn = -1; float bd = 1e9f;
                for (size_t i = 0; i < world.furn.size(); i++) {
                    Furn& g = world.furn[i];
                    if (!g.alive || g.searched || g.built || !furnIsContainer(g.kind) || g.kind == F_PILE || g.inv.empty()) continue;
                    if (c.scavBld >= 0) { if (world.at(g.x, g.y, g.z).bld != c.scavBld) continue; }
                    else { Vec2 gc(g.x + .5f, g.y + .5f); if (dist(gc, baseCenter) < 6 || dist(gc, baseCenter) > 70) continue; }
                    float d = dist(Vec2(g.x + .5f, g.y + .5f), c.pos) + std::abs(g.z - c.z) * 8.f;
                    if (d < bd) { bd = d; c.targetFurn = (int)i; }
                }
                if (c.targetFurn >= 0) f = &world.furn[c.targetFurn];
            }
            if (!f) {
                if (c.scavBld >= 0) { c.timer = -1; c.state = 2; c.status = "будинок обшукано"; if (c.inv.empty() || crates.empty()) { c.job = J_IDLE; c.state = 0; c.timer = 0; } }
                else { c.status = c.inv.empty() ? "немає що збирати" : "несе здобич на базу"; if (!c.inv.empty() && !crates.empty()) c.state = 2; }
                break;
            }
            c.status = "шукає припаси";
            Vec2 t(f->x + .5f, f->y + .5f);
            bool near = c.z == f->z && dist(c.pos, t) < 1.9f;
            if (!near) {
                Vec2 best = t; float bd = 1e9f; bool ok = false;
                for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
                    int nx = f->x + dx, ny = f->y + dy; if ((!dx && !dy) || world.blocks(nx, ny, f->z)) continue;
                    float d = dist(Vec2(nx + .5f, ny + .5f), c.pos); if (d < bd) { bd = d; best = {nx + .5f, ny + .5f}; ok = true; }
                }
                if (!ok) { f->searched = true; c.targetFurn = -1; break; }
                colGoTo(c, best, f->z, .5f, 3.0f, dt);
            } else {
                float work = 3.5f / (1 + .12f * c.sk[SK_FORAGING]);
                c.idleT += dt;
                if (c.idleT >= work) {
                    c.idleT = 0; f->searched = true;
                    for (auto& it : f->inv.items) c.inv.add(it.id, it.n, it.ammo);
                    f->inv.items.clear(); c.targetFurn = -1; gainSkill(c, SK_FORAGING, 4);
                    snd(SFX_PICK, c.pos, c.z, .4f);
                }
            }
            break;
        }
        default: break;
    }
}

void Game::updateColonists(float dt) {
    for (auto& c : cols) if (!c.inControl && c.alive) updateColonist(c, dt);
}

// ------------------------------------------------------------------ грядки
void Game::updateFarms(float gm) {
    for (auto& f : world.furn) {
        if (!f.alive || f.kind != F_FARM || f.stage == 0 || f.stage == 3) continue;
        f.timer += gm;
        if (f.stage == 1 && f.timer > 720) f.stage = 2;
        if (f.stage == 2 && f.timer > 2880) f.stage = 3;
    }
}
