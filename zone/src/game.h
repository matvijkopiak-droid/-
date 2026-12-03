// Симуляція гри: керівник колонії («бог») + будь-яка людина, якою можна взяти керування (як у Project Zomboid).
#pragma once
#include "world.h"

constexpr float SIM_STEP = 0.05f;      // крок симуляції, секунд
constexpr float MIN_PER_SEC = 2.0f;    // ігрових хвилин за секунду
constexpr int WATER_CUTOFF_DAY = 14;   // день, коли відключають воду

enum Sfx : uint8_t { SFX_STEP, SFX_SWING, SFX_HIT, SFX_PISTOL, SFX_SHOTGUN, SFX_RIFLE, SFX_GROAN, SFX_ZDIE, SFX_DOOR, SFX_GLASS, SFX_WOOD,
                     SFX_PICK, SFX_CLICK, SFX_HURT, SFX_HELI, SFX_LEVELUP, SFX_EAT, SFX_COUNT };
struct SndEvt { Sfx id; Vec2 pos; int z; float vol; };

// ---------------------------------------------------------------- тіло людини
enum WoundKind : uint8_t { W_SCRATCH, W_LACER, W_BITE };
const char* woundName(int k);
struct Wound {
    uint8_t part = 0, kind = W_SCRATCH;
    bool bandaged = false, dirty = false, infected = false;
    float age = 0;     // хвилин відтоді, як отримано
    float bandT = 0;   // скільки хвилин ще діє пов'язка
};

struct Player {
    std::string name = "Гравець"; Occupation occ = OCC_POLICE;
    Vec2 pos; int z = 0; float face = 0;
    float hp = 100, food = 85, water = 85, energy = 90, endur = 100;
    bool bleeding = false, infected = false, light = false, alive = true, sprint = false, sneak = false, moving = false, sleeping = false;
    float infHours = 48, atkCd = 0, stepT = 0, battery = 100, hitFlash = 0;
    float wet = 0, cold = 0, sick = 0;     // мокрий, переохолодження, нудота/хвороба (години)
    Inventory inv; Item held;               // held — зброя в руках
    Item worn[SL_COUNT];                    // одяг за слотами
    Skills sk;
    std::vector<Wound> wounds;
    int lockX = -1, lockY = -1;
    int id = -1;
    uint8_t hair = 0, skin = 0;             // вигляд
    float warmth() const { float w = 0; for (int s = 1; s < SL_COUNT; s++) if (worn[s].id != I_NONE) w += idef(worn[s].id).warm; return w; }
    // захист частини тіла (0..1) від укусу/подряпини
    float protection(int part, bool bite) const {
        float pass = 1.f;
        for (int s = 1; s < SL_COUNT; s++) {
            if (worn[s].id == I_NONE || !(slotParts(s) & (1 << part))) continue;
            const ItemDef& d = idef(worn[s].id); pass *= 1.f - (bite ? d.bite : d.scratch) / 100.f;
        }
        return 1.f - pass;
    }
};

struct Moodle { std::string text; int sev; };   // sev 1..3, 0 = добре

// ---------------------------------------------------------------- зомбі
enum ZType : uint8_t { Z_WALKER, Z_RUNNER, Z_BRUTE };
enum ZState : uint8_t { ZS_IDLE, ZS_WANDER, ZS_ALERT, ZS_CHASE };
struct Zombie {
    int id = 0;
    Vec2 pos; int z = 0; float face = 0;
    float hp = 60; ZType type = Z_WALKER; ZState st = ZS_IDLE;
    Vec2 goal; int goalZ = 0;
    std::vector<PNode> path; int pi = 0;
    float repathT = 0, atkCd = 0, stun = 0, bashCd = 0, openT = 0, groanT = 0, idleT = 0, senseT = 0, lostT = 0, stuckT = 0, searchT = 0;
    bool horde = false, alive = true, active = false;
    int target = -1;               // id людини
    int lockX = -1, lockY = -1;
    Vec2 lastPos;
};

// ---------------------------------------------------------------- колонія
enum Job : uint8_t { J_IDLE, J_MOVE, J_FOLLOW, J_GUARD, J_SCAV, J_FARM, J_BUILD, J_WATER, J_COUNT };
const char* jobName(int j);
struct Colonist : Player {
    int cid = 0;                       // постійний id (Player::id підміняється під час керування)
    bool inControl = false;            // цією людиною зараз керує гравець (тіло — у Game::pl)
    Job job = J_IDLE; Vec2 post; int postZ = 0;
    int squad = 0;                     // 0 — без загону, 1..9
    int scavBld = -1;                  // будинок для обшуку (-1 — автоматично)
    std::vector<PNode> path; int pi = 0;
    float repathT = 0, atkCd2 = 0, timer = 0, idleT = 0, searchT = 0, careT = 0;
    int state = 0, targetFurn = -1, targetBp = -1, targetSrv = -1;
    Vec2 wander{-1, -1};
    bool fleeing = false;
    std::string status;
};
struct Survivor { int id = 0; std::string name; Vec2 pos; int z = 0; ItemId weapon = I_BAT; int ammo = 0; int occ = 0; };

enum BuildKind : uint8_t { BK_WALL, BK_DOOR, BK_CRATE, BK_BED, BK_FARM, BK_FIRE, BK_BARREL, BK_TABLE, BK_SHELF, BK_COUNT };
struct BuildDef { const char* name; std::vector<std::pair<ItemId, int>> cost; float time; const char* desc; };
const BuildDef& buildDef(int k);
struct Blueprint { BuildKind kind = BK_WALL; int16_t x = 0, y = 0; int8_t z = 0; float progress = 0; bool alive = true; };

struct Recipe { const char* name; std::vector<std::pair<ItemId, int>> in; ItemId out; int outN; SkillId skill; int minLevel; bool needFire; ItemId tool; float time; const char* hint; };
const std::vector<Recipe>& recipes();

enum ActKind : uint8_t { A_NONE, A_SEARCH, A_BUILD, A_BARRICADE, A_UNBARRICADE, A_RELOAD, A_CRAFT, A_SLEEP, A_CHOP, A_FARM };
struct Action { ActKind kind = A_NONE; float t = 0, dur = 0; int a = -1, b = -1, x = 0, y = 0, z = 0; };

enum IntKind : uint8_t { IK_NONE, IK_FURN, IK_DOOR, IK_WINDOW, IK_BLUEPRINT, IK_SURVIVOR, IK_TREE };
struct Interact { IntKind kind = IK_NONE; int idx = -1; int x = 0, y = 0, z = 0; std::string label; };

class Game {
public:
    World world;
    Player pl;                         // тіло, яким зараз керує гравець (або «привид» у режимі керівника)
    int controlled = -1;               // індекс слота colonist, чиє тіло в pl; -1 — режим керівника
    std::vector<Zombie> zs;
    std::vector<Colonist> cols;
    std::vector<Survivor> survivors;
    std::vector<Blueprint> bps;
    std::vector<int> sel;              // вибрані люди (cid)
    std::deque<std::string> log;
    std::vector<SndEvt> sounds;
    std::vector<uint8_t> vis;
    Vec2 baseCenter{20, 20}; float baseRadius = 16;
    double minutes = 8 * 60;
    int speedIdx = 1;   // 0 пауза, 1 = ×1, 2 = ×2, 3 = ×4
    bool gameOver = false;
    uint32_t seed = 1;
    Action act;
    Interact hover;
    int openContainer = -1;
    int kills = 0, nextHordeDay = 3, nextId = 1;
    bool heliDone = false, hordeAnnounced = false;
    Rng rng{1};
    float noiseR = 0, noiseShow = 0;
    // фокус камери / поверх, який показуємо
    int viewZ = 0;
    // вода, погода, чутки
    bool tapTainted = false, waterSafeOnly = false, raining = false;
    int taintDay = 8; float rainLeft = 0;
    uint32_t rumorMask = 0;            // зони, про які говорило радіо (виживші)
    uint32_t exploredMask = 0;
    int zoneCount[GRID * GRID] = {};

    void spawnZombieTest(int dummy) { (void)dummy; for (int k = 0; k < 4; k++) { spawnZombie(ftile(pl.pos.x) + 3 + k, ftile(pl.pos.y) + 2 - k, pl.z, false); zs.back().active = true; } }
    void newGame(uint32_t seed, Occupation occ, const std::string& name);
    void update(float dt);

    // час
    int day() const { return (int)(minutes / 1440.0) + 1; }
    float hour() const { return (float)std::fmod(minutes / 60.0, 24.0); }
    std::string clockStr() const;
    bool isNight() const { float h = hour(); return h >= 21 || h < 5.5f; }
    float darkness() const;

    // ---- люди, керування
    bool ghost() const { return controlled < 0; }
    Player* person(int cid);                 // тіло людини (pl, якщо нею керують)
    const Player* person(int cid) const { return const_cast<Game*>(this)->person(cid); }
    Colonist* slot(int cid);                 // слот колоніста (дані ШІ)
    bool possess(int cid);
    void release();
    void select(int cid, bool add);
    void clearSel() { sel.clear(); }
    bool isSel(int cid) const { return std::find(sel.begin(), sel.end(), cid) != sel.end(); }
    int primary() const;                     // головна людина: та, кого контролюємо, або перша вибрана
    int pickPerson(Vec2 w, int z) const;     // людина під курсором
    int pickSurvivor(Vec2 w, int z) const;
    Vec2 focusPos() const;
    int livingCount() const;
    std::vector<int> peopleIds() const;      // усі живі колоністи (cid)
    void assignSquad(int n);                 // вибраних -> загін
    void selectSquad(int n);
    // накази
    void orderMove(Vec2 p, int z);
    void orderScav(int bld);
    void orderJob(Job j);
    void orderRecruit(int survivorIdx);
    void setBaseHere();

    // керування героєм
    void setMove(Vec2 dir, bool sprint, bool sneak);
    void attack(Vec2 aim);
    void interact(bool alt = false);
    void setAim(Vec2 worldPos);
    void trySleep();
    void wake() { wakeUp(pl, "Ви прокинулись."); }
    void barricade(bool remove);
    void toggleLight();
    void reload();
    void cancelAction();
    void takeFrom(int furnIdx, int itemIdx);
    void putTo(int furnIdx, int itemIdx);
    void takeAll(int furnIdx);
    bool canCraft(int r) const;
    bool nearFire() const;
    void craft(int r);
    bool placeBlueprint(BuildKind k, int x, int y);
    void cancelBlueprint(int idx);
    bool blueprintSpotOk(BuildKind k, int x, int y, int z, std::string* why = nullptr) const;

    // інвентар будь-якої людини (працює і без керування нею)
    void useItem(Player& p, int idx);
    void wearItem(Player& p, int idx);
    void takeOff(Player& p, int slot);
    void equipItem(Player& p, int idx);
    void unequip(Player& p);
    void dropItem(Player& p, int idx);
    void giveItem(Player& from, int idx, Player& to);
    void ripItem(Player& p, int idx);                 // роздерти одяг на ганчірки
    void bandageWound(Player& p, int wi, ItemId with);
    void autoEquip(Player& p);
    float carryCap(const Player& p) const;
    float carryCap() const { return carryCap(pl); }
    std::vector<Moodle> moodles(const Player& p) const;
    std::vector<Moodle> moodles() const { return moodles(pl); }

    // запити
    const std::vector<int>& fireList() const { return fireCache_; }
    std::vector<int> storageCrates() const;
    int storageCount(ItemId id) const;
    int storageFood() const;
    int storageDrink() const;
    bool hasMaterial(ItemId id, int n) const;
    bool inBase(Vec2 p) const { return dist(p, baseCenter) <= baseRadius; }
    void say(const std::string& s);
    void snd(Sfx id, Vec2 p, int z, float vol = 1.f);
    void makeNoise(Vec2 p, int z, float radius);
    Vec2 aimDir(Vec2 aim) const;
    int zoneOf(Vec2 p) const { return clampv(ftile(p.y) / ZONE, 0, GRID - 1) * GRID + clampv(ftile(p.x) / ZONE, 0, GRID - 1); }
    std::string zoneName(int zi) const;
    float ambientTemp() const;

    // збереження
    bool save(const std::string& path) const;
    bool load(const std::string& path);

private:
    friend struct GameTest;
    Vec2 moveIn_{0, 0}, aimPos_{0, 0};
    bool wantSprint_ = false, wantSneak_ = false, sleepBed_ = false;
    float noiseNow_ = 0, zTick_ = 0;
    float acc_ = 0, visT_ = 0, spawnT_ = 0, noiseCool_ = 0, cacheT_ = 0, radioT_ = 0;
    std::vector<PNode> tmpPath_;
    int pathBudget_ = 0;
    std::vector<int> crateCache_, fireCache_;
    std::vector<int> pendingRecruit_;
    std::vector<std::pair<Vec2, int>> turnQ_;   // заражені, що перетворюються на зомбі

    void step(float dt);
    void tickBody(Player& p, float gm, bool avatar);
    void updatePlayer(float dt);
    void updateAction(float dt);
    void updateHover();
    void updateVisibility();
    void updateZombies(float dt);
    void updateZombie(Zombie& z, float dt);
    void updateColonists(float dt);
    void updateColonist(Colonist& c, float dt);
    void updateFarms(float dt);
    void updateEvents(float dt);
    void refreshCache();
    void spawnZombie(int x, int y, int z, bool horde);
    void spawnHorde();
    bool moveEntity(Vec2& pos, int z, Vec2 delta, float radius);
    void tryStairs(Vec2& pos, int& z, int& lx, int& ly);
    void bashTile(int x, int y, int z, float dmg, bool byZombie);
    void hitPerson(Player& p, Zombie& z, float dmg);
    void addWound(Player& p, int part, int kind);
    void killPerson(Player& p, const char* why);
    void finishDeath(Colonist& c, const char* why);
    void drinkRaw(Player& p, bool tainted, float amount);
    void zombieDamage(Zombie& z, float dmg, Vec2 from, float knock, int attacker);
    void shootRay(Player& by, Vec2 from, Vec2 dir, int z, float range, float dmg, int pierce, float spread);
    void finishAction();
    void startAction(ActKind k, float dur, int a = -1, int b = -1, int x = 0, int y = 0, int z = 0);
    bool followPath(std::vector<PNode>& path, int& pi, Vec2& pos, int& z, float speed, float dt, int& lx, int& ly, float radius, float& face, bool zombie, bool* blockedByStruct, PNode* blockTile);
    bool pathTo(std::vector<PNode>& path, int& pi, Vec2 from, int fz, Vec2 to, int tz, int mode, int maxNodes = 8000);
    void gainSkill(Player& p, int s, float xp);
    void gainSkill(int s, float xp) { gainSkill(pl, s, xp); }
    int takeMaterial(ItemId id, int n);
    void completeBlueprint(Blueprint& b);
    void recruit(int survivorIdx);
    void colEatDrink(Colonist& c);
    bool colGoTo(Colonist& c, Vec2 target, int tz, float stop, float speed, float dt);
    bool tryOpenDoor(int x, int y, int z, bool byZombie);
    void wakeUp(Player& p, const char* why);
    void applyUse(Player& p, int idx);
    void giveStarterKit(Player& p, Occupation occ, bool full);
    std::vector<Player*> alivePeople();
};
