#pragma once

#include "core/game_iface.h"

namespace fragfest {

struct Vec {
    float x, y;
    constexpr Vec(float x = 0, float y = 0) : x(x), y(y) {}
};

enum class Surface : uint8_t { Catwalk, Crate, Press };
enum class Weapon : uint8_t { Rifle, Sniper, Shotgun, Pistol, Knife };

struct WeaponSpec {
    const char* label;
    uint8_t magazine, damage, interval, reload, life;
    int speed, viewWidth, sightLength;
};

Weapon weaponAt(int score);
const WeaponSpec& weaponSpec(Weapon weapon);

struct Block {
    int left, top, right, bottom;
    Surface kind;
};

class Game final : public arcade::IGame {
public:
    static constexpr int kWidth = 640, kFloor = 121, kCeiling = 31;
    static constexpr int kHalfBody = 5, kBodyHeight = 17, kShoulder = 11, kCrouchDrop = 5;
    static constexpr int kHealth = 100, kWinScore = 5, kKnifeReach = 20, kRifleMagazine = 16;
    static constexpr int kRecoilTicks = 6, kImpactTicks = 9;
    static constexpr int kRespawn = 180, kShield = 54, kSettle = 90;
    // At most six rifle rounds per player, plus rounds carried over across a weapon change.
    static constexpr int kMaxBullets = 16;
    static constexpr float kRunSpeed = 105;
    static constexpr int kBlastRadius = 38, kBlastTicks = 22, kBombFuse = 84, kBombCooldown = 36;
    static constexpr int kMaxBombs = 2 * ((kBombFuse + kBlastTicks + kBombCooldown - 1) / kBombCooldown);
    static constexpr int kPickupPoints = 8, kBurgerPeriod = 1200, kMedkitPeriod = 600;

    enum Event : uint8_t {
        Shot = 1, Jump = 2, SteelHit = 4, BodyHit = 8,
        Knockout = 16, Ready = 32, Explosion = 64, Finish = 128,
    };

    struct Fighter {
        Vec feet;
        Vec aim{1, 0};
        Vec velocity;
        int8_t facing = 1;
        bool grounded = true, crouched = false, holdingBurger = false;
        uint8_t health = kHealth, ammo = kRifleMagazine, reload = 0, dead = 0;
        uint8_t shield = 0, flash = 0, hurt = 0;
        uint32_t burgers = 1;
        int height() const { return kBodyHeight - (crouched ? kCrouchDrop : 0); }
        Vec shoulder() const { return {feet.x, feet.y - kShoulder + (crouched ? kCrouchDrop : 0)}; }
    };

    struct Bullet {
        Vec pos;
        Vec direction;
        uint8_t life = 0;
        uint8_t owner = 0;
        Weapon weapon = Weapon::Rifle;
    };

    struct Impact {
        Vec pos;
        uint8_t ticks;
        bool body, head;
        Impact(Vec pos = {}, uint8_t ticks = 0, bool body = false, bool head = false)
            : pos(pos), ticks(ticks), body(body), head(head) {}
    };

    struct Bomb {
        Vec pos, velocity;
        uint8_t ticks = 0, owner = 0;
        bool grounded = false;
    };

    static const Block blocks[17];
    static const Vec burgerPoints[kPickupPoints], medkitPoints[kPickupPoints];

    Fighter fighters[2];
    Bullet bullets[kMaxBullets];
    Bomb bombs[kMaxBombs];
    uint32_t burgersAt[kPickupPoints] = {}, medkitsAt[kPickupPoints] = {};
    Impact impact;
    uint8_t score[2] = {};

    void begin(arcade::Mode mode, uint32_t seed) override;
    void prime(const PadInput in[2]) override;
    uint32_t step(float dt, const PadInput in[2]) override;
    arcade::MatchPhase phase() const override { return phase_; }
    bool idle(int local) const override { return fighters[local].dead != 0; }
    void encode(arcade::Writer& writer) const override;
    bool decode(arcade::Reader& reader) override;
    void localInput(int local, const PadInput& input) override;
    void draw(int local, const arcade::DrawCtx& ctx) override;
    void sfx(uint32_t events) override;
    int winner() const;
    static float sightDistance(const Fighter& fighter, Weapon weapon);
    Vec medkitPosition(int point) const;

private:
    static void aimFromPad(Fighter& fighter, const PadInput& input);
    void place(int i, Vec feet, int8_t facing, uint8_t shield);
    void respawn(int i);
    uint32_t move(Fighter& fighter, int stickX, bool crouch, bool jump, float dt);
    bool fire(int i);
    void throwBurger(int i);
    bool updatePickups();
    uint32_t resolveCombat(float dt);

    arcade::Mode mode_ = arcade::Mode::Solo;
    arcade::MatchPhase phase_ = arcade::MatchPhase::Playing;
    uint32_t random_ = 1;
    uint32_t pickupRandom_ = 1;
    uint32_t spreadRandom_[2] = {};
    uint8_t settle_ = 0;
    uint8_t lastA_[2] = {}, lastB_[2] = {}, lastReload_[2] = {}, fireWait_[2] = {}, jumpBuffer_[2] = {};
    uint8_t spread_[2] = {}, throwWait_[2] = {};
    uint16_t pickupClock_ = 0;
    bool suppressFire_[2] = {}, suppressBurger_[2] = {}, jumpHeld_[2] = {}, knifeSwing_[2] = {};
    PadInput localPad_;
    int viewLocal_ = 0;
    float viewWidth_ = 240;
    uint32_t lastDrawMs_ = 0;
};

}  // namespace fragfest

extern const arcade::GameInfo kFragFestInfo;

namespace fragfest_view {
void drawCard(int x, int y, int w, int h, uint32_t ms);
void drawLobby(uint32_t ms);
}
