// Тіло людини: потреби, рани, інфекція, вода, одяг, інвентар, крафт, будівництво.
#include "game.h"

static const BuildDef BDEFS[BK_COUNT] = {
    {"Стіна", {{I_PLANK, 2}, {I_NAILS, 4}}, 6, "Міцна дерев'яна стіна. Зомбі можуть її зламати."},
    {"Двері", {{I_PLANK, 3}, {I_NAILS, 6}}, 8, "Двері, які можна замикати зсередини (Shift+E)."},
    {"Скриня", {{I_PLANK, 4}, {I_NAILS, 8}}, 8, "Спільний склад колонії."},
    {"Ліжко", {{I_PLANK, 3}, {I_RAG, 4}}, 8, "Швидше відновлює сили."},
    {"Грядка", {{I_PLANK, 1}}, 4, "Вирощування овочів із насіння."},
    {"Вогнище", {{I_LOG, 2}}, 5, "Готування їжі, кип'ятіння води. Світить і гріє."},
    {"Бочка з водою", {{I_PLANK, 3}, {I_NAILS, 4}}, 6, "Збирає дощову воду (її треба кип'ятити)."},
    {"Стіл", {{I_PLANK, 3}, {I_NAILS, 4}}, 6, "Меблі для обстановки."},
    {"Полиця", {{I_PLANK, 3}, {I_NAILS, 6}}, 7, "Ще одна комора для речей."},
};
const BuildDef& buildDef(int k) { return BDEFS[k]; }

const std::vector<Recipe>& recipes() {
    static const std::vector<Recipe> R = {
        {"Бинт із ганчірок", {{I_RAG, 2}}, I_BANDAGE, 1, SK_FIRSTAID, 0, false, I_NONE, 3, "Зупиняє кровотечу. Ганчірки можна здобути з одягу й простирадл."},
        {"Ганчірки з простирадла", {{I_SHEET, 1}}, I_RAG, 5, SK_TAILORING, 0, false, I_NONE, 4, "Простирадла — найкращий запас тканини."},
        {"Журнальні наручі", {{I_MAGAZINE, 4}, {I_RAG, 3}}, I_MAGFORE, 1, SK_TAILORING, 0, false, I_NONE, 8, "Журнали, зв'язані ганчіркою, під рукави. Гасять до 55% укусів."},
        {"Журнальні наголінники", {{I_MAGAZINE, 6}, {I_RAG, 4}}, I_MAGSHIN, 1, SK_TAILORING, 0, false, I_NONE, 10, "Захищають ноги — найчастіше кусають саме їх."},
        {"Журнальний нагрудник", {{I_MAGAZINE, 8}, {I_RAG, 5}}, I_MAGCHEST, 1, SK_TAILORING, 1, false, I_NONE, 14, "Саморобна броня для тулуба."},
        {"Дошки (3)", {{I_LOG, 1}}, I_PLANK, 3, SK_CARPENTRY, 0, false, I_SAW, 5, ""},
        {"Бита", {{I_PLANK, 2}, {I_NAILS, 4}}, I_BAT, 1, SK_CARPENTRY, 1, false, I_HAMMER, 6, ""},
        {"Бита з цвяхами", {{I_BAT, 1}, {I_NAILS, 8}}, I_SPIKEBAT, 1, SK_CARPENTRY, 2, false, I_HAMMER, 7, "Сильніша зброя ближнього бою."},
        {"Закип'ятити воду", {{I_WATER_RAW, 1}}, I_WATER, 1, SK_COOKING, 0, true, I_POT, 6, "Безпечна вода. Вбиває вірус і бактерії. Потрібні каструля та вогнище."},
        {"Знезаразити таблеткою", {{I_WATER_RAW, 1}, {I_PURITAB, 1}}, I_WATER, 1, SK_COOKING, 0, false, I_NONE, 4, "Швидко очищає воду без вогню."},
        {"Страва з консерви", {{I_BEANS, 1}, {I_BREAD, 1}}, I_MEAL, 1, SK_COOKING, 0, true, I_NONE, 6, ""},
        {"Овочева страва", {{I_VEG, 3}}, I_MEAL, 1, SK_COOKING, 0, true, I_NONE, 6, ""},
        {"Суп", {{I_VEG, 2}, {I_WATER, 1}}, I_SOUP, 1, SK_COOKING, 1, true, I_POT, 8, "Ситно й втамовує спрагу."},
        {"Аптечка", {{I_BANDAGE, 3}, {I_PILLS, 1}}, I_FIRSTAID, 1, SK_FIRSTAID, 2, false, I_NONE, 5, ""},
    };
    return R;
}

// ------------------------------------------------------------------ рани й шкода
static int pickPart(Rng& r) {
    static const float W[BP_COUNT] = {8, 30, 22, 10, 18, 12};
    float t = r.f() * 100.f;
    for (int i = 0; i < BP_COUNT; i++) { if (t < W[i]) return i; t -= W[i]; }
    return BP_TORSO;
}
void Game::addWound(Player& p, int part, int kind) {
    Wound w; w.part = (uint8_t)part; w.kind = (uint8_t)kind; p.wounds.push_back(w);
}
void Game::hitPerson(Player& p, Zombie& z, float dmg) {
    if (!p.alive) return;
    bool avatar = &p == &pl;
    float chance = z.type == Z_RUNNER ? .66f : .55f;
    if (p.moving && p.sprint) chance -= .15f;
    if (p.sleeping) chance = 1.f;
    if (!rng.chance(chance)) { snd(SFX_SWING, z.pos, z.z, .4f); return; }
    int part = pickPart(rng);
    float q = rng.f(); int kind = q < (z.type == Z_BRUTE ? .12f : .20f) ? W_BITE : (q < .6f ? W_SCRATCH : W_LACER);
    if (rng.f() < p.protection(part, kind == W_BITE)) {
        say(p.name + ": одяг прийняв удар (" + partName(part) + ").");
        snd(SFX_HIT, p.pos, p.z, .6f); return;
    }
    addWound(p, part, kind);
    float h = (kind == W_SCRATCH ? 3.f + dmg * .15f : kind == W_LACER ? 7.f + dmg * .3f : 9.f + dmg * .3f) * (part == BP_HEAD ? 1.5f : 1.f);
    p.hp -= h; p.hitFlash = .3f; p.sleeping = false;
    if (avatar) cancelAction();
    snd(SFX_HURT, p.pos, p.z, 1.f);
    say(p.name + ": " + woundName(kind) + " (" + partName(part) + ")" + (kind == W_BITE ? " — УКУС!" : "."));
    if (kind == W_BITE && !p.infected && rng.chance(.65f)) { p.infected = true; p.infHours = rng.f(30, 54); say(p.name + " відчуває жар... Вірус у крові."); }
    if (p.hp <= 0) killPerson(p, "загинув: його розірвали зомбі.");
}
void Game::drinkRaw(Player& p, bool tainted, float amount) {
    p.water = std::min(100.f, p.water + amount);
    if (tainted) {
        if (!p.infected && rng.chance(.85f)) { p.infected = true; p.infHours = rng.f(30, 50); }
    } else if (rng.chance(.3f)) { p.sick += rng.f(6, 14); say(p.name + ": нудота від сирої води."); }
}
void Game::killPerson(Player& p, const char* why) {
    if (!p.alive) return;
    if (&p == &pl && controlled >= 0) {
        int idx = controlled; release();
        finishDeath(cols[idx], why); return;
    }
    finishDeath(static_cast<Colonist&>(p), why);
}
void Game::finishDeath(Colonist& c, const char* why) {
    if (!c.alive) return;
    c.alive = false; c.sleeping = false; say(c.name + " " + why);
    int x = ftile(c.pos.x), y = ftile(c.pos.y);
    if (inMap(x, y, c.z)) {
        int fi = world.furnIndexAt(x, y, c.z);
        if (fi < 0 || world.furn[fi].kind == F_PILE) {
            if (fi < 0) { fi = world.addFurn(F_PILE, x, y, c.z, false); world.furn[fi].searched = true; }
            Furn& f = world.furn[fi];
            for (auto& it : c.inv.items) f.inv.add(it.id, it.n, it.ammo);
            if (c.held.id != I_NONE) f.inv.add(c.held.id, 1, c.held.ammo);
            for (int s = 1; s < SL_COUNT; s++) if (c.worn[s].id != I_NONE) f.inv.add(c.worn[s].id, 1, 0);
        }
    }
    c.inv.items.clear(); c.held = Item(); for (auto& w : c.worn) w = Item();
    if (c.infected) { say(c.name + " перетворюється на зомбі!"); turnQ_.push_back({c.pos, c.z}); }
    c.infected = false;
}

// ------------------------------------------------------------------ потреби та стан тіла
void Game::tickBody(Player& p, float gm, bool avatar) {
    if (!p.alive) return;
    float sf = p.sleeping ? .35f : 1.f;
    p.food -= (avatar ? .040f : .030f) * gm * sf; p.water -= (avatar ? .075f : .055f) * gm * sf;
    if (p.sleeping) p.energy += (avatar ? (sleepBed_ ? .30f : .18f) : .25f) * gm; else p.energy -= (avatar ? .075f : .05f) * gm;
    p.food = std::max(0.f, p.food); p.water = std::max(0.f, p.water); p.energy = clampv(p.energy, 0.f, 100.f);
    if (p.food <= 0) p.hp -= .03f * gm;
    if (p.water <= 0) p.hp -= .08f * gm;
    if (p.energy <= 0 && !p.sleeping) p.hp -= .02f * gm;
    // рани
    bool bleeding = false, badWound = false; float rate = 0;
    for (auto& w : p.wounds) {
        float aging = gm * (w.bandaged ? 1.6f : 1.f);
        w.age += aging;
        if (w.bandaged) { w.bandT -= gm; if (w.bandT <= 0) { w.bandaged = false; w.dirty = true; say(p.name + ": пов'язка забруднилась."); } }
        float dur = w.kind == W_SCRATCH ? 60.f : w.kind == W_LACER ? 200.f : 260.f;
        if (!w.bandaged && w.age < dur) { bleeding = true; rate += w.kind == W_SCRATCH ? .05f : w.kind == W_LACER ? .12f : .16f; }
        if (!w.infected && !w.bandaged && w.age > 90 && rng.chance((w.dirty ? .0002f : .00004f) * gm)) { w.infected = true; say(p.name + ": рана загноїлась!"); }
        if (w.infected) { badWound = true; p.hp -= .012f * gm; p.energy -= .02f * gm; }
    }
    p.wounds.erase(std::remove_if(p.wounds.begin(), p.wounds.end(), [](const Wound& w) {
        float heal = w.kind == W_SCRATCH ? 2160.f : w.kind == W_LACER ? 5760.f : 12000.f; return w.age > heal && !w.infected; }), p.wounds.end());
    p.bleeding = bleeding; p.hp -= rate * gm;
    if (!bleeding && !badWound && p.food > 30 && p.water > 30 && p.hp < 100 && p.cold < 50) p.hp = std::min(100.f, p.hp + .04f * gm * (p.sleeping ? 2.f : 1.f));
    // інфекція вірусом
    if (p.infected) {
        p.infHours -= gm / 60.f;
        if (p.infHours < 12 && rng.chance(.0005f * gm)) p.hp -= 2;
        if (p.infHours <= 0) { killPerson(p, "помер від інфекції."); return; }
    }
    if (p.sick > 0) { p.sick -= gm / 60.f; p.energy -= .03f * gm; p.water -= .02f * gm; p.hp -= .004f * gm; }
    // холод і мокрий одяг
    int tx = ftile(p.pos.x), ty = ftile(p.pos.y);
    bool indoor = inMap(tx, ty, p.z) && world.indoor(tx, ty, p.z);
    bool nearFire = false;
    for (int fi : fireCache_) { const Furn& f = world.furn[fi]; if (f.z == p.z && dist(Vec2(f.x + .5f, f.y + .5f), p.pos) < 4.f) { nearFire = true; break; } }
    float temp = ambientTemp() + (indoor ? 6.f : 0.f) + (nearFire ? 10.f : 0.f);
    if (raining && !indoor && p.z == 0) p.wet = std::min(100.f, p.wet + .6f * gm);
    else p.wet = std::max(0.f, p.wet - .25f * gm * (indoor ? 1.5f : 1.f) * (nearFire ? 3.f : 1.f));
    float eff = temp + p.warmth() * 1.2f - p.wet * .12f;
    float target = eff < 12.f ? std::min(100.f, (12.f - eff) * 4.f) : 0.f;
    p.cold += (target - p.cold) * .01f * gm; p.cold = clampv(p.cold, 0.f, 100.f);
    if (p.cold > 60) p.hp -= (p.cold - 60) * .0006f * gm;
    if (avatar && p.light) {
        p.battery -= .55f * gm;
        if (p.battery <= 0) {
            if (p.inv.take(I_BATTERY, 1)) { p.battery = 100; say("Батарейку в ліхтарику замінено."); }
            else { p.light = false; p.battery = 0; say("Ліхтарик розрядився."); }
        }
    }
    if (p.sleeping && avatar) {
        if (p.energy >= 100) wakeUp(p, "Ви виспались.");
        else if (p.food < 8 || p.water < 8) wakeUp(p, "Ви прокинулись від голоду й спраги.");
    }
    if (p.hp <= 0) {
        std::string who = p.water <= 0 ? "помер від зневоднення." : p.food <= 0 ? "помер з голоду." : p.bleeding ? "стік кров'ю." : p.cold > 80 ? "замерз." : "загинув.";
        killPerson(p, who.c_str());
    }
}
std::vector<Moodle> Game::moodles(const Player& p) const {
    std::vector<Moodle> m;
    auto lv = [](float v, float a, float b, float c) { return v < c ? 3 : v < b ? 2 : v < a ? 1 : 0; };
    int s;
    if ((s = lv(p.food, 35, 20, 8))) m.push_back({"Голодний", s});
    if ((s = lv(p.water, 35, 20, 8))) m.push_back({"Спрага", s});
    if ((s = lv(p.energy, 40, 22, 10))) m.push_back({"Втомлений", s});
    if ((s = lv(p.endur, 40, 25, 10))) m.push_back({"Задишка", s});
    if ((s = lv(p.hp, 60, 40, 22))) m.push_back({"Поранений", s});
    if (p.bleeding) m.push_back({"Кровотеча", 3});
    if (p.infected && p.infHours < 30) m.push_back({p.infHours < 18 ? "Гарячка (вірус?)" : "Лихоманка", p.infHours < 18 ? 3 : 2});
    for (auto& w : p.wounds) if (w.infected) { m.push_back({"Рана загноїлась", 2}); break; }
    if (p.sick > 0) m.push_back({"Нудота", 1});
    if (p.cold > 25) m.push_back({p.cold > 60 ? "Переохолодження" : "Холодно", p.cold > 60 ? 3 : p.cold > 40 ? 2 : 1});
    if (p.wet > 30) m.push_back({"Мокрий", p.wet > 70 ? 2 : 1});
    if (p.inv.weight() + idef(p.held.id).weight > carryCap(p)) m.push_back({"Перевантаження", 2});
    return m;
}

// ------------------------------------------------------------------ інвентар (для будь-якої людини)
void Game::applyUse(Player& p, int idx) {
    Item it = p.inv.items[idx]; const ItemDef& d = idef(it.id);
    bool av = &p == &pl;
    switch (d.type) {
        case IT_FOOD: case IT_DRINK: {
            if (it.id == I_WATER_RAW) { drinkRaw(p, it.ammo == 1, d.water); p.inv.removeAt(idx, 1); p.inv.add(I_BOTTLE, 1); snd(SFX_EAT, p.pos, p.z, .6f); break; }
            float f = d.food * (it.id == I_MEAL || it.id == I_SOUP ? 1 + .08f * p.sk[SK_COOKING] : 1.f);
            p.food = std::min(100.f, p.food + f); p.water = std::min(100.f, p.water + d.water);
            p.inv.removeAt(idx, 1); snd(SFX_EAT, p.pos, p.z, .7f);
            if (it.id == I_WATER) p.inv.add(I_BOTTLE, 1);
            break;
        }
        case IT_MED: {
            if (it.id == I_BANDAGE || it.id == I_FIRSTAID) {
                int best = -1;
                for (size_t i = 0; i < p.wounds.size(); i++) if (!p.wounds[i].bandaged && (best < 0 || p.wounds[i].kind > p.wounds[best].kind)) best = (int)i;
                if (best < 0) { if (it.id == I_BANDAGE) { say("Немає ран, які потребують пов'язки."); break; } }
                else bandageWound(p, best, it.id);
                if (it.id == I_FIRSTAID) { p.hp = std::min(100.f, p.hp + d.heal * (1 + .08f * p.sk[SK_FIRSTAID])); for (auto& w : p.wounds) if (!w.bandaged) { w.bandaged = true; w.bandT = 1440; w.dirty = false; } p.inv.removeAt(idx, 1); }
                gainSkill(p, SK_FIRSTAID, 6); snd(SFX_EAT, p.pos, p.z, .5f);
            } else if (it.id == I_ANTISEPTIC) {
                int best = -1;
                for (size_t i = 0; i < p.wounds.size(); i++) if (p.wounds[i].dirty || p.wounds[i].infected || !p.wounds[i].bandaged) { best = (int)i; break; }
                if (best < 0) { say("Немає ран для обробки."); break; }
                p.wounds[best].dirty = false; if (p.wounds[best].infected && rng.chance(.6f + .05f * p.sk[SK_FIRSTAID])) p.wounds[best].infected = false;
                p.inv.removeAt(idx, 1); gainSkill(p, SK_FIRSTAID, 4); say(p.name + ": рану оброблено антисептиком.");
            } else if (it.id == I_ANTIBIO) {
                bool any = false; for (auto& w : p.wounds) if (w.infected) { w.infected = false; any = true; }
                p.sick = 0; p.inv.removeAt(idx, 1); say(any ? p.name + ": антибіотики допомогли проти нагноєння. На вірус вони не діють." : p.name + ": антибіотики прийнято.");
            } else { p.hp = std::min(100.f, p.hp + d.heal); p.inv.removeAt(idx, 1); snd(SFX_EAT, p.pos, p.z, .5f); }
            break;
        }
        case IT_CLOTH: wearItem(p, idx); break;
        case IT_MELEE: case IT_GUN: equipItem(p, idx); break;
        case IT_AMMO: if (av) reload(); break;
        case IT_TOOL: if (it.id == I_FLASHLIGHT && av) toggleLight(); break;
        case IT_SEED: if (av) say("Посадіть насіння на грядці."); break;
        default: break;
    }
}
void Game::useItem(Player& p, int idx) {
    if (idx < 0 || idx >= (int)p.inv.items.size() || !p.alive) return;
    if (&p == &pl && act.kind != A_NONE) return;
    applyUse(p, idx);
}
void Game::bandageWound(Player& p, int wi, ItemId with) {
    if (wi < 0 || wi >= (int)p.wounds.size()) return;
    Wound& w = p.wounds[wi];
    if (with == I_BANDAGE || with == I_RAG) {
        if (!p.inv.take(with, 1) && with != I_BANDAGE) return;
        w.bandaged = true; w.bandT = (with == I_BANDAGE ? 1440.f : 480.f) * (1 + .06f * p.sk[SK_FIRSTAID]); if (with == I_BANDAGE) w.dirty = false;
    } else if (with == I_FIRSTAID) { w.bandaged = true; w.bandT = 1440; w.dirty = false; }
}
void Game::wearItem(Player& p, int idx) {
    if (idx < 0 || idx >= (int)p.inv.items.size()) return;
    Item it = p.inv.items[idx]; const ItemDef& d = idef(it.id);
    if (d.type != IT_CLOTH || d.slot == SL_NONE) return;
    p.inv.removeAt(idx, 1);
    if (p.worn[d.slot].id != I_NONE) p.inv.add(p.worn[d.slot].id, 1, 0);
    p.worn[d.slot] = {it.id, 1, 0};
    snd(SFX_PICK, p.pos, p.z, .3f);
}
void Game::takeOff(Player& p, int s) {
    if (s <= 0 || s >= SL_COUNT || p.worn[s].id == I_NONE) return;
    p.inv.add(p.worn[s].id, 1, 0); p.worn[s] = Item();
}
void Game::ripItem(Player& p, int idx) {
    if (idx < 0 || idx >= (int)p.inv.items.size()) return;
    Item it = p.inv.items[idx]; const ItemDef& d = idef(it.id);
    int n = 0;
    if (it.id == I_SHEET) n = 5;
    else if (d.type == IT_CLOTH) n = d.slot == SL_JACKET || d.slot == SL_PANTS ? 4 : d.slot == SL_SHIRT ? 3 : 2;
    if (n == 0 || d.bite >= 50) return;
    p.inv.removeAt(idx, 1); p.inv.add(I_RAG, n); gainSkill(p, SK_TAILORING, 2);
    say(p.name + ": роздерто на ганчірки (×" + std::to_string(n) + ").");
}
void Game::equipItem(Player& p, int idx) {
    if (idx < 0 || idx >= (int)p.inv.items.size()) return;
    Item it = p.inv.items[idx]; ItemType t = idef(it.id).type;
    if (t != IT_MELEE && t != IT_GUN) return;
    p.inv.removeAt(idx, 1);
    if (p.held.id != I_NONE) p.inv.add(p.held.id, 1, p.held.ammo);
    p.held = it; p.held.n = 1; if (&p == &pl) cancelAction();
}
void Game::unequip(Player& p) { if (p.held.id != I_NONE) { p.inv.add(p.held.id, 1, p.held.ammo); p.held = Item{I_NONE, 0, 0}; } }
void Game::dropItem(Player& p, int idx) {
    if (idx < 0 || idx >= (int)p.inv.items.size()) return;
    int x = ftile(p.pos.x), y = ftile(p.pos.y);
    int fi = world.furnIndexAt(x, y, p.z);
    if (fi >= 0 && world.furn[fi].kind != F_PILE) { say("Тут немає місця."); return; }
    if (fi < 0) { fi = world.addFurn(F_PILE, x, y, p.z, false); world.furn[fi].searched = true; }
    Item it = p.inv.items[idx];
    world.furn[fi].inv.add(it.id, it.n, it.ammo); p.inv.removeAt(idx, it.n);
}
void Game::giveItem(Player& from, int idx, Player& to) {
    if (idx < 0 || idx >= (int)from.inv.items.size() || &from == &to) return;
    Item it = from.inv.items[idx]; from.inv.removeAt(idx, it.n); to.inv.add(it.id, it.n, it.ammo);
    say(from.name + " → " + to.name + ": " + idef(it.id).name);
}
void Game::autoEquip(Player& p) {
    // одяг
    for (int i = (int)p.inv.items.size() - 1; i >= 0; i--) {
        const ItemDef& d = idef(p.inv.items[i].id);
        if (d.type != IT_CLOTH || d.slot == SL_NONE) continue;
        const Item& cur = p.worn[d.slot];
        if (cur.id == I_NONE || (d.bite + d.scratch) > (idef(cur.id).bite + idef(cur.id).scratch) + 5) wearItem(p, i);
    }
    // зброя
    auto score = [&](const Item& it) {
        const ItemDef& d = idef(it.id); if (d.type != IT_MELEE && d.type != IT_GUN) return 0.f;
        float s = (d.dmgMin + d.dmgMax) * .5f;
        if (d.type == IT_GUN) { if (it.ammo <= 0 && p.inv.count(d.ammoItem) <= 0) return 0.f; s += 100; }
        return s;
    };
    int bi = -1; float bs = score(p.held);
    for (size_t i = 0; i < p.inv.items.size(); i++) { float s = score(p.inv.items[i]); if (s > bs + 1) { bs = s; bi = (int)i; } }
    if (bi >= 0) equipItem(p, bi);
    if (p.held.id != I_NONE && idef(p.held.id).type == IT_GUN) {
        const ItemDef& d = idef(p.held.id); int need = d.ammoCap - p.held.ammo, t = std::min(need, p.inv.count(d.ammoItem));
        if (t > 0) { p.inv.take(d.ammoItem, t); p.held.ammo += t; }
    }
}
void Game::takeFrom(int fi, int ii) {
    if (fi < 0 || fi >= (int)world.furn.size() || controlled < 0) return;
    Furn& f = world.furn[fi]; if (!f.alive || ii < 0 || ii >= (int)f.inv.items.size()) return;
    if (dist(Vec2(f.x + .5f, f.y + .5f), pl.pos) > 3.2f || f.z != pl.z) return;
    Item it = f.inv.items[ii]; f.inv.removeAt(ii, it.n); pl.inv.add(it.id, it.n, it.ammo);
    snd(SFX_PICK, pl.pos, pl.z, .5f);
    if (f.kind == F_PILE && f.inv.empty()) { world.removeFurn(fi); if (openContainer == fi) openContainer = -1; }
}
void Game::takeAll(int fi) {
    if (fi < 0 || fi >= (int)world.furn.size()) return;
    while (fi >= 0 && fi < (int)world.furn.size() && world.furn[fi].alive && !world.furn[fi].inv.empty()) {
        size_t before = world.furn[fi].inv.items.size(); takeFrom(fi, 0);
        if (!world.furn[fi].alive || (world.furn[fi].inv.items.size() == before)) break;
    }
}
void Game::putTo(int fi, int ii) {
    if (fi < 0 || fi >= (int)world.furn.size() || ii < 0 || ii >= (int)pl.inv.items.size() || controlled < 0) return;
    Furn& f = world.furn[fi]; if (!f.alive || !furnIsContainer(f.kind)) return;
    if (dist(Vec2(f.x + .5f, f.y + .5f), pl.pos) > 3.2f || f.z != pl.z) return;
    Item it = pl.inv.items[ii]; f.inv.add(it.id, it.n, it.ammo); pl.inv.removeAt(ii, it.n); snd(SFX_PICK, pl.pos, pl.z, .5f);
}

// ------------------------------------------------------------------ крафт
bool Game::nearFire() const {
    if (controlled < 0) return false;
    for (int fi : fireCache_) { const Furn& f = world.furn[fi]; if (f.alive && f.z == pl.z && dist(Vec2(f.x + .5f, f.y + .5f), pl.pos) < 3.2f) return true; }
    return false;
}
bool Game::canCraft(int r) const {
    const auto& R = recipes(); if (r < 0 || r >= (int)R.size() || controlled < 0) return false;
    const Recipe& rc = R[r];
    if (pl.sk[rc.skill] < rc.minLevel) return false;
    if (rc.needFire && !nearFire()) return false;
    if (rc.tool != I_NONE && !pl.inv.count(rc.tool)) return false;
    for (auto& in : rc.in) if (pl.inv.count(in.first) < in.second) return false;
    return true;
}
void Game::craft(int r) {
    if (!pl.alive || act.kind != A_NONE || pl.sleeping || controlled < 0) return;
    if (!canCraft(r)) { say("Не вистачає матеріалів, інструмента, вогню або навички."); return; }
    startAction(A_CRAFT, recipes()[r].time * (recipes()[r].skill == SK_TAILORING ? 1.f / (1 + .08f * pl.sk[SK_TAILORING]) : 1.f), r);
}

// ------------------------------------------------------------------ склад і будівництво
std::vector<int> Game::storageCrates() const {
    std::vector<int> v;
    for (int i : crateCache_) if (i < (int)world.furn.size() && world.furn[i].alive && world.furn[i].kind == F_CRATE) v.push_back(i);
    return v;
}
int Game::storageCount(ItemId id) const { int n = 0; for (int i : storageCrates()) n += world.furn[i].inv.count(id); return n; }
int Game::storageFood() const {
    int n = 0;
    for (int i : storageCrates()) for (auto& it : world.furn[i].inv.items) if (idef(it.id).food > 0 && it.id != I_WATER_RAW) n += it.n;
    return n;
}
int Game::storageDrink() const {
    int n = 0;
    for (int i : storageCrates()) for (auto& it : world.furn[i].inv.items) if (idef(it.id).water > 0) n += it.n;
    return n;
}
bool Game::hasMaterial(ItemId id, int n) const { return (controlled >= 0 ? pl.inv.count(id) : 0) + storageCount(id) >= n; }
int Game::takeMaterial(ItemId id, int n) {
    int got = 0, t = controlled >= 0 ? std::min(n, pl.inv.count(id)) : 0;
    if (t > 0) { pl.inv.take(id, t); got += t; }
    for (int i : storageCrates()) {
        if (got >= n) break;
        int c = std::min(n - got, world.furn[i].inv.count(id));
        if (c > 0) { world.furn[i].inv.take(id, c); got += c; }
    }
    return got;
}
bool Game::blueprintSpotOk(BuildKind k, int x, int y, int z, std::string* why) const {
    auto no = [&](const char* s) { if (why) *why = s; return false; };
    if (!inMap(x, y, z)) return no("Поза картою");
    if (!inBase({x + .5f, y + .5f})) return no("Поза межами бази");
    const Tile& t = world.at(x, y, z);
    if (k == BK_FARM) { if (t.kind != TK_GRASS || (t.flags & TF_INDOOR)) return no("Грядка — тільки на траві"); }
    else if (!(t.kind == TK_GRASS || t.kind == TK_SIDEWALK || t.kind == TK_FLOOR_W || t.kind == TK_FLOOR_T || t.kind == TK_FLOOR_C)) return no("Тут не можна будувати");
    if (world.furnIndexAt(x, y, z) >= 0) return no("Місце зайняте");
    for (auto& b : bps) if (b.alive && b.x == x && b.y == y && b.z == z) return no("Тут уже є план");
    if (controlled >= 0 && k != BK_DOOR && k != BK_FARM && k != BK_FIRE && ftile(pl.pos.x) == x && ftile(pl.pos.y) == y && pl.z == z) return no("Ви стоїте на цьому місці");
    return true;
}
bool Game::placeBlueprint(BuildKind k, int x, int y) {
    std::string why;
    if (!blueprintSpotOk(k, x, y, viewZ, &why)) { say(why); return false; }
    const BuildDef& d = buildDef(k);
    for (auto& c : d.cost) if (!hasMaterial(c.first, c.second)) { say(std::string("Не вистачає: ") + idef(c.first).name + " ×" + std::to_string(c.second)); return false; }
    for (auto& c : d.cost) takeMaterial(c.first, c.second);
    Blueprint b; b.kind = k; b.x = (int16_t)x; b.y = (int16_t)y; b.z = (int8_t)viewZ; bps.push_back(b);
    return true;
}
void Game::cancelBlueprint(int idx) {
    if (idx < 0 || idx >= (int)bps.size() || !bps[idx].alive) return;
    auto cr = storageCrates();
    for (auto& c : buildDef(bps[idx].kind).cost) { if (!cr.empty()) world.furn[cr[0]].inv.add(c.first, c.second); else if (controlled >= 0) pl.inv.add(c.first, c.second); }
    bps[idx].alive = false;
}
void Game::completeBlueprint(Blueprint& b) {
    b.alive = false;
    Tile& t = world.at(b.x, b.y, b.z);
    switch (b.kind) {
        case BK_WALL: t.kind = TK_WALL; t.hp = 180; t.barr = 0; t.flags = (t.flags & TF_INDOOR) | TF_BUILT; break;
        case BK_DOOR: t.kind = TK_DOOR; t.hp = 120; t.barr = 0; t.flags = (t.flags & TF_INDOOR) | TF_BUILT; break;
        case BK_CRATE: { int i = world.addFurn(F_CRATE, b.x, b.y, b.z, true); world.furn[i].searched = true; cacheT_ = 0; break; }
        case BK_SHELF: { int i = world.addFurn(F_SHELF, b.x, b.y, b.z, true); world.furn[i].searched = true; break; }
        case BK_TABLE: world.addFurn(F_TABLE, b.x, b.y, b.z, true); break;
        case BK_BED: world.addFurn(F_BED, b.x, b.y, b.z, true); break;
        case BK_FARM: world.addFurn(F_FARM, b.x, b.y, b.z, true); break;
        case BK_FIRE: world.addFurn(F_FIRE, b.x, b.y, b.z, true); cacheT_ = 0; break;
        case BK_BARREL: { int i = world.addFurn(F_BARREL, b.x, b.y, b.z, true); world.furn[i].stage = 1; break; }
        default: break;
    }
    snd(SFX_WOOD, {b.x + .5f, b.y + .5f}, b.z, .8f); makeNoise({b.x + .5f, b.y + .5f}, b.z, 9);
}
