#include "games/fragfest/fragfest.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <new>

namespace {

arcade::IGame* create(void* mem, arcade::Arena&) { return new (mem) fragfest::Game(); }

}  // namespace

const arcade::GameInfo kFragFestInfo = {
    "fragfest", 9, 4, sizeof(fragfest::Game), 0, create, 2, false, true,
};

namespace fragfest {
namespace {

constexpr Block mirror(Block b) {
    return {Game::kWidth - b.right, b.top, Game::kWidth - b.left, b.bottom, b.kind};
}

constexpr Block kEntrance{34, 76, 94, 82, Surface::Catwalk};
constexpr Block kLowCrate{106, 98, 133, Game::kFloor, Surface::Crate};
constexpr Block kWalkway{142, 86, 202, 92, Surface::Catwalk};
constexpr Block kUpperDeck{177, 48, 241, 54, Surface::Catwalk};
constexpr Block kHighCrate{215, 91, 246, Game::kFloor, Surface::Crate};
constexpr Block kCentralWalkway{249, 72, 294, 78, Surface::Catwalk};
constexpr Block kWalkwayCrate{272, 58, 286, 72, Surface::Crate};
constexpr Block kPress{300, 95, 340, Game::kFloor, Surface::Press};

constexpr Vec kSpawns[] = {
    {51, Game::kFloor}, {70, kEntrance.top}, {164, kWalkway.top}, {194, kUpperDeck.top},
    {182, Game::kFloor}, {260, kCentralWalkway.top}, {276, Game::kFloor},
};

constexpr WeaponSpec kWeapons[] = {
    // Name, magazine, damage, shot ticks, reload ticks, projectile ticks, speed, view width, sight
    {"RIFLE",  Game::kRifleMagazine, 20, 8, 78, 42, 515, 240, 70},
    {"SNIPER",   5,  50, 53, 98, 48, 710, 320, 110},
    {"SHOTGUN",  6,  20, 34, 90, 16, 480, 200,  40},
    {"PISTOL",   7,  34, 16, 65, 24, 475, 200,  40},
    {"KNIFE",    0, 100, 25,  0,  0,   0, 200,  40},
};
constexpr float kRadians = 0.01745329252f;
constexpr float kAcceleration = 680, kBrake = 960, kAirAcceleration = 480;
constexpr float kGravity = 535, kJumpSpeed = 229, kFallSpeed = 275;
constexpr float kWorldGuard = 6, kCoincident = .001f;
constexpr float kAimDeadZone = 5.f, kAimLimit = 90.f;
constexpr int kMoveDeadZone = 12, kJumpThreshold = 48, kJumpRelease = 28, kCrouchThreshold = -45;
constexpr int kJumpBuffer = 7, kHurt = 12;
constexpr uint8_t kBodyImpact = 0x80;
constexpr uint8_t kHeadImpact = 0x40;
constexpr int kSpreadPerShot = 12;
constexpr int kMaxSpreadCharge = 30;
constexpr float kMaxSpreadRadians = 8 * kRadians;
constexpr float kCrouchSpread = .55f, kCrouchSight = 1.25f;
constexpr float kBombSpeed = 260, kBombGravity = 360, kBombFriction = 180;
constexpr float kBombRadius = 3, kPickupRadius = 10;
constexpr int kBombDamage = 50, kMedkitHeal = 40, kFloatPeriod = 120;
constexpr float kSpawnClearance = 165;

uint32_t nextRandom(uint32_t& state) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

void tick(uint8_t& time) {
    if (time) --time;
}

bool overlaps(float a, float b, float lo, float hi) { return a < hi && b > lo; }

float clamp(float v, float lo, float hi) { return std::max(lo, std::min(v, hi)); }

float approach(float from, float to, float change) {
    return from + clamp(to - from, -change, change);
}

// Return the first contact along the segment, or a number past its end.
float contact(Vec start, Vec delta, const Block& bounds) {
    float enter = 0, exit = 1;
    auto clip = [&](float origin, float speed, float low, float high) {
        if (std::fabs(speed) < kCoincident) return origin >= low && origin <= high;
        float a = (low - origin) / speed;
        float b = (high - origin) / speed;
        enter = std::max(enter, std::min(a, b));
        exit = std::min(exit, std::max(a, b));
        return enter <= exit;
    };
    return clip(start.x, delta.x, bounds.left, bounds.right) &&
           clip(start.y, delta.y, bounds.top, bounds.bottom) ? enter : 2.f;
}

float solidContact(Vec pos, Vec delta) {
    constexpr Block walls[] = {
        {-1, -1, 0, Game::kFloor, Surface::Press},
        {Game::kWidth, -1, Game::kWidth + 1, Game::kFloor, Surface::Press},
        {0, Game::kFloor, Game::kWidth, Game::kFloor + 1, Surface::Press},
        {0, -1, Game::kWidth, 0, Surface::Press},
    };
    float solid = 2;
    for (const Block& wall : walls) solid = std::min(solid, contact(pos, delta, wall));
    const float left = std::min(pos.x, pos.x + delta.x) - kCoincident;
    const float right = std::max(pos.x, pos.x + delta.x) + kCoincident;
    for (const Block& block : Game::blocks) {
        if (block.kind != Surface::Catwalk && overlaps(left, right, block.left, block.right))
            solid = std::min(solid, contact(pos, delta, block));
    }
    return solid;
}

void moveBomb(Game::Bomb& bomb, float dt) {
    if (bomb.grounded) bomb.velocity.x = approach(bomb.velocity.x, 0, kBombFriction * dt);
    const Vec old = bomb.pos;
    const float intendedX = old.x + bomb.velocity.x * dt;
    float x = clamp(intendedX, kBombRadius, Game::kWidth - kBombRadius);
    for (const Block& block : Game::blocks) {
        if (block.kind == Surface::Catwalk ||
            !overlaps(old.y - kBombRadius, old.y + kBombRadius, block.top, block.bottom)) continue;
        if (old.x + kBombRadius <= block.left && x + kBombRadius >= block.left)
            x = std::min(x, block.left - kBombRadius);
        if (old.x - kBombRadius >= block.right && x - kBombRadius <= block.right)
            x = std::max(x, block.right + kBombRadius);
    }
    if (x != intendedX) bomb.velocity.x *= -.4f;

    bomb.velocity.y += kBombGravity * dt;
    float y = old.y + bomb.velocity.y * dt;
    bomb.grounded = false;
    if (bomb.velocity.y >= 0) {
        float landing = Game::kFloor - kBombRadius;
        for (const Block& block : Game::blocks) {
            if (old.y + kBombRadius <= block.top + kCoincident &&
                overlaps(x - kBombRadius, x + kBombRadius, block.left, block.right))
                landing = std::min(landing, block.top - kBombRadius);
        }
        if (y >= landing) {
            y = landing;
            bomb.velocity.y = 0;
            bomb.grounded = true;
        }
    } else {
        float ceiling = kBombRadius;
        for (const Block& block : Game::blocks) {
            if (block.kind != Surface::Catwalk && old.y - kBombRadius >= block.bottom &&
                overlaps(x - kBombRadius, x + kBombRadius, block.left, block.right))
                ceiling = std::max(ceiling, block.bottom + kBombRadius);
        }
        if (y < ceiling) {
            y = ceiling;
            bomb.velocity.y *= -.35f;
        }
    }
    bomb.pos = {x, y};
}

struct TargetHit {
    float time;
    bool head;
};

TargetHit contactFighter(Vec pos, Vec delta, const Game::Fighter& fighter) {
    if (fighter.dead) return {2, false};
    const Vec relative{pos.x - fighter.feet.x, pos.y - fighter.feet.y};
    const int top = -fighter.height(), neck = top + 6;
    const float head = contact(relative, delta, {-4, top, 5, neck, Surface::Catwalk});
    const float body = contact(relative, delta, {-Game::kHalfBody, neck, Game::kHalfBody, 0, Surface::Catwalk});
    return head < body ? TargetHit{head, true} : TargetHit{body, false};
}

Vec rotate(Vec dir, float angle) {
    const float c = std::cos(angle), s = std::sin(angle);
    return {dir.x * c - dir.y * s, dir.x * s + dir.y * c};
}

constexpr float kPositionScale = 16, kDirectionScale = 1000;
constexpr size_t kSnapshotHeader = 20;  // session envelope from net_session
constexpr size_t kStateBytes = 10 + 2 * 22 + Game::kMaxBullets * 5 +
    1 + Game::kMaxBombs * 4 + 2 + 2 * Game::kPickupPoints * 4;
static_assert(kSnapshotHeader + kStateBytes <= arcade::kMaxPacket, "FragFest snapshots must fit ESP-NOW");
static_assert((Game::kWidth + 10) * kPositionScale < 32767 &&
              Game::kWidth * 2 < 2048 && Game::kFloor * 2 < 256, "FragFest coordinates must fit the wire format");
static_assert(Game::kBombFuse <= Game::kSettle && Game::kBombFuse + Game::kBlastTicks < 256,
              "The last live throw must detonate before the result");

void writeVec(arcade::Writer& writer, Vec value, float scale) {
    writer.i16(arcade::q16(value.x, scale));
    writer.i16(arcade::q16(value.y, scale));
}

Vec readVec(arcade::Reader& reader, float scale) {
    return {reader.i16() / scale, reader.i16() / scale};
}

bool validDir(Vec direction) {
    const float squared = direction.x * direction.x + direction.y * direction.y;
    return squared > .996f && squared < 1.004f;
}

bool validPos(Vec pos) {
    return pos.x >= 0 && pos.x <= Game::kWidth && pos.y >= 0 && pos.y <= Game::kFloor;
}

// Half-pixel positions use 11 bits for X and 8 for Y. The projectile type fits beside them.
void writePosition(arcade::Writer& w, Vec pos, uint8_t type) {
    const uint32_t packed = uint32_t(std::lround(pos.x * 2)) |
        (uint32_t(std::lround(pos.y * 2)) << 11) | (uint32_t(type) << 19);
    w.u16(static_cast<uint16_t>(packed));
    w.u8(static_cast<uint8_t>(packed >> 16));
}

Vec readPosition(arcade::Reader& r, uint8_t& type) {
    const uint16_t lo = r.u16();
    const uint32_t packed = lo | (uint32_t(r.u8()) << 16);
    type = static_cast<uint8_t>(packed >> 19);
    return {float(packed & 0x7ff) * .5f, float((packed >> 11) & 0xff) * .5f};
}

void addPickup(uint32_t& count) {
    if (count < UINT32_MAX) ++count;
}

}  // namespace

Weapon weaponAt(int score) { return static_cast<Weapon>(std::min(score, int(Weapon::Knife))); }

const WeaponSpec& weaponSpec(Weapon weapon) { return kWeapons[static_cast<int>(weapon)]; }

const Block Game::blocks[] = {
    kEntrance, kLowCrate, kWalkway, kUpperDeck, kHighCrate, kCentralWalkway,
    {296, 37, 344, 43, Surface::Catwalk}, kPress, {308, 64, 332, 70, Surface::Catwalk},
    mirror(kCentralWalkway), mirror(kHighCrate), mirror(kUpperDeck), mirror(kWalkway),
    mirror(kLowCrate), mirror(kEntrance),
    kWalkwayCrate, mirror(kWalkwayCrate),
};

const Vec Game::burgerPoints[] = {
    {53, kFloor - 6}, {78, kEntrance.top - 6}, {171, kWalkway.top - 6}, {259, kCentralWalkway.top - 6},
    {kWidth - 53, kFloor - 6}, {kWidth - 78, kEntrance.top - 6},
    {kWidth - 171, kWalkway.top - 6}, {kWidth - 259, kCentralWalkway.top - 6},
};

const Vec Game::medkitPoints[] = {
    {27, 97}, {154, 68}, {228, 35}, {278, 95},
    {kWidth - 27, 97}, {kWidth - 154, 68}, {kWidth - 228, 35}, {kWidth - 278, 95},
};

void Game::begin(arcade::Mode mode, uint32_t seed) {
    mode_ = mode;
    const bool p0Right = (seed & 1u) != 0;
    random_ = seed ? seed : 0x6d2b79f5u;
    uint32_t spreadSeed = random_;
    pickupRandom_ = nextRandom(spreadSeed);
    phase_ = arcade::MatchPhase::Playing;
    settle_ = 0;
    impact = {};
    pickupClock_ = 0;
    viewWidth_ = weaponSpec(Weapon::Rifle).viewWidth;
    lastDrawMs_ = 0;
    for (Bullet& bullet : bullets) bullet = {};
    for (Bomb& bomb : bombs) bomb = {};
    for (int i = 0; i < kPickupPoints; ++i) burgersAt[i] = medkitsAt[i] = 0;
    for (int i = 0; i < 2; ++i) {
        const bool right = (i == 0) == p0Right;
        spreadRandom_[i] = nextRandom(spreadSeed);
        score[i] = 0;
        place(i, {right ? kWidth - kSpawns[0].x : kSpawns[0].x, kFloor}, right ? -1 : 1, 0);
    }
    const PadInput neutral[2] = {};
    prime(neutral);
    localPad_ = {};
}

void Game::prime(const PadInput in[2]) {
    for (int i = 0; i < 2; ++i) {
        lastA_[i] = in[i].aCount;
        lastB_[i] = in[i].bCount;
        lastReload_[i] = in[i].jumpCount;
        jumpHeld_[i] = in[i].stickY > kJumpRelease;
        suppressFire_[i] = in[i].a;
        suppressBurger_[i] = in[i].b;
        jumpBuffer_[i] = 0;
    }
}

void Game::place(int i, Vec feet, int8_t facing, uint8_t shield) {
    Fighter& fighter = fighters[i];
    fighter = Fighter{};
    fighter.feet = feet;
    fighter.aim = {static_cast<float>(facing), 0};
    fighter.facing = facing;
    fighter.shield = shield;
    fighter.ammo = weaponSpec(weaponAt(score[i])).magazine;
    knifeSwing_[i] = false;
    fireWait_[i] = jumpBuffer_[i] = spread_[i] = throwWait_[i] = 0;
}

void Game::respawn(int i) {
    const Fighter& foe = fighters[1 - i];
    Vec choices[2 * (sizeof(kSpawns) / sizeof(kSpawns[0]))];
    int count = 0;
    for (Vec spawn : kSpawns) {
        for (int side = 0; side < 2; ++side) {
            Vec candidate{side ? kWidth - spawn.x : spawn.x, spawn.y};
            if (foe.dead || std::fabs(candidate.x - foe.feet.x) >= kSpawnClearance)
                choices[count++] = candidate;
        }
    }
    // The two ends are farther apart than twice the clearance, so at least one point qualifies.
    const Vec spawn = choices[(nextRandom(random_) >> 8) % count];
    place(i, spawn, spawn.x < kWidth / 2 ? 1 : -1, kShield);
}

void Game::aimFromPad(Fighter& fighter, const PadInput& input) {
    if (std::abs(input.stickX) > kMoveDeadZone) fighter.facing = input.stickX > 0 ? 1 : -1;
    // PadInput::aim is already scaled by AIM (3x by default). On StickS3 the right edge raised reads negative.
    const float tilt = std::isfinite(input.aim) ? input.aim : 0;
    const float degrees = clamp((std::fabs(tilt) - kAimDeadZone) * kAimLimit / (kAimLimit - kAimDeadZone), 0, kAimLimit);
    const float angle = -std::copysign(degrees * kRadians, tilt) * fighter.facing;
    fighter.aim = {std::cos(angle) * fighter.facing, -std::sin(angle)};
}

uint32_t Game::move(Fighter& fighter, int stickX, bool crouch, bool jump, float dt) {
    uint32_t events = 0;
    if (crouch && fighter.grounded) {
        fighter.crouched = true;
    } else if (fighter.crouched) {
        fighter.crouched = std::any_of(std::begin(blocks), std::end(blocks), [&](const Block& block) {
            return block.kind != Surface::Catwalk &&
                   overlaps(fighter.feet.x - kHalfBody, fighter.feet.x + kHalfBody, block.left, block.right) &&
                   overlaps(fighter.feet.y - kBodyHeight, fighter.feet.y - fighter.height(), block.top, block.bottom);
        });
    }
    if (jump && fighter.grounded && !fighter.crouched) {
        fighter.velocity.y = -kJumpSpeed;
        fighter.grounded = false;
        events = Jump;
    }

    const float axis = clamp(float(std::abs(stickX) - kMoveDeadZone) / (100 - kMoveDeadZone), 0, 1);
    const float speed = fighter.crouched ? kRunSpeed * .70f : kRunSpeed;
    const float target = std::copysign(speed * axis, float(stickX));
    const float acceleration = fighter.grounded ? (axis ? kAcceleration : kBrake) : kAirAcceleration;
    fighter.velocity.x = approach(fighter.velocity.x, target, acceleration * dt);
    const Vec old = fighter.feet;
    const float nextX = old.x + fighter.velocity.x * dt;
    float x = clamp(nextX, kWorldGuard, kWidth - kWorldGuard);
    for (const Block& block : blocks) {
        if (block.kind == Surface::Catwalk || !overlaps(old.y - fighter.height(), old.y, block.top, block.bottom))
            continue;
        if (x > old.x && old.x + kHalfBody <= block.left && x + kHalfBody >= block.left)
            x = std::min(x, static_cast<float>(block.left - kHalfBody));
        if (x < old.x && old.x - kHalfBody >= block.right && x - kHalfBody <= block.right)
            x = std::max(x, static_cast<float>(block.right + kHalfBody));
    }
    if (x != nextX) fighter.velocity.x = 0;

    fighter.velocity.y = std::min(kFallSpeed, fighter.velocity.y + kGravity * dt);
    float y = old.y + fighter.velocity.y * dt;
    fighter.grounded = false;
    if (fighter.velocity.y >= 0) {
        float landing = kFloor;
        for (const Block& block : blocks) {
            if (old.y <= block.top + kCoincident && overlaps(x - kHalfBody, x + kHalfBody, block.left, block.right))
                landing = std::min(landing, static_cast<float>(block.top));
        }
        if (y >= landing) {
            y = landing;
            fighter.velocity.y = 0;
            fighter.grounded = true;
        }
    } else {
        // The open grate is the only surface that can be jumped through.
        float ceiling = kCeiling;
        for (const Block& block : blocks) {
            if (block.kind != Surface::Catwalk && old.y - fighter.height() >= block.bottom &&
                overlaps(x - kHalfBody, x + kHalfBody, block.left, block.right))
                ceiling = std::max(ceiling, static_cast<float>(block.bottom + fighter.height()));
        }
        if (y < ceiling) {
            y = ceiling;
            fighter.velocity.y = 0;
        }
    }
    fighter.feet = {x, y};
    return events;
}

bool Game::fire(int i) {
    Fighter& fighter = fighters[i];
    if (fireWait_[i] || fighter.reload) return false;
    const Weapon weapon = weaponAt(score[i]);
    const auto& spec = weaponSpec(weapon);
    if (weapon == Weapon::Knife) {
        knifeSwing_[i] = true;
    } else {
        if (!fighter.ammo) return false;
        const int pellets = weapon == Weapon::Shotgun ? 4 : 1;
        Bullet* slots[4];
        int available = 0;
        for (Bullet& bullet : bullets) {
            if (!bullet.life) slots[available++] = &bullet;
            if (available == pellets) break;
        }
        if (available != pellets) return false;
        float spread = 0;
        if (weapon == Weapon::Rifle) {
            if (spread_[i]) {
                const float sample = (nextRandom(spreadRandom_[i]) >> 16) * (2.f / 65535.f) - 1.f;
                const int fullCharge = kMaxSpreadCharge - spec.interval;
                spread = sample * kMaxSpreadRadians * std::min<int>(spread_[i], fullCharge) / fullCharge;
            }
            spread_[i] = std::min(kMaxSpreadCharge, spread_[i] + kSpreadPerShot);
        }
        for (int pellet = 0; pellet < pellets; ++pellet) {
            const float spreadAngle = pellets == 4 ? (pellet * 6 - 9) * kRadians : spread;
            const float angle = spreadAngle * (fighter.crouched ? kCrouchSpread : 1);
            Bullet& bullet = *slots[pellet];
            bullet.pos = fighter.shoulder();
            bullet.direction = rotate(fighter.aim, angle);
            bullet.life = spec.life;
            bullet.owner = static_cast<uint8_t>(i);
            bullet.weapon = weapon;
        }
        if (!--fighter.ammo) fighter.reload = spec.reload;
    }
    fighter.flash = kRecoilTicks;
    fighter.shield = 0;
    fireWait_[i] = spec.interval;
    return true;
}

void Game::throwBurger(int i) {
    Fighter& fighter = fighters[i];
    if (throwWait_[i] || !fighter.burgers) return;
    for (Bomb& bomb : bombs) {
        if (bomb.ticks) continue;
        bomb = {};
        bomb.pos = fighter.shoulder();
        bomb.velocity = {fighter.aim.x * kBombSpeed, fighter.aim.y * kBombSpeed};
        bomb.owner = static_cast<uint8_t>(i);
        bomb.ticks = kBombFuse + kBlastTicks;
        throwWait_[i] = kBombCooldown;
        --fighter.burgers;
        fighter.shield = 0;
        return;
    }
}

Vec Game::medkitPosition(int point) const {
    const Vec anchor = medkitPoints[point];
    const int phase = (pickupClock_ + point * 17) % kFloatPeriod;
    return {anchor.x, anchor.y + 3 * std::sin(phase * (360 * kRadians / kFloatPeriod))};
}

bool Game::updatePickups() {
    if (++pickupClock_ == kBurgerPeriod) {
        pickupClock_ = 0;
        addPickup(burgersAt[(nextRandom(pickupRandom_) >> 8) % kPickupPoints]);
    }
    if (pickupClock_ % kMedkitPeriod == 0)
        addPickup(medkitsAt[(nextRandom(pickupRandom_) >> 8) % kPickupPoints]);

    bool collected = false;
    for (int i = 0; i < kPickupPoints; ++i) {
        if (!burgersAt[i] && !medkitsAt[i]) continue;
        const Vec medkit = medkitPosition(i);
        for (Fighter& fighter : fighters) {
            if (fighter.dead) continue;
            const Vec body{fighter.feet.x, fighter.feet.y - fighter.height() * .5f};
            const auto nearby = [&](Vec point) {
                const float dx = body.x - point.x, dy = body.y - point.y;
                return dx * dx + dy * dy <= kPickupRadius * kPickupRadius;
            };
            if (burgersAt[i] && fighter.burgers < UINT32_MAX && nearby(burgerPoints[i])) {
                --burgersAt[i];
                ++fighter.burgers;
                collected = true;
            }
            if (medkitsAt[i] && fighter.health < kHealth && nearby(medkit)) {
                --medkitsAt[i];
                fighter.health = static_cast<uint8_t>(std::min(kHealth, fighter.health + kMedkitHeal));
                collected = true;
            }
        }
    }
    return collected;
}

uint32_t Game::resolveCombat(float dt) {
    uint32_t events = 0;
    int damage[2] = {};
    bool knifeHit[2] = {};
    const auto record = [&](Vec pos, int target, Weapon weapon, bool hitBody, bool hitHead) {
        const bool damagingHit = hitBody && !fighters[target].shield;
        const bool head = damagingHit && hitHead && weapon != Weapon::Knife;
        impact = {{clamp(pos.x, 0.f, kWidth), clamp(pos.y, 0.f, kFloor)}, kImpactTicks, damagingHit, head};
        if (damagingHit) {
            damage[target] += weaponSpec(weapon).damage * (head ? 2 : 1);
            knifeHit[target] |= weapon == Weapon::Knife;
            events |= BodyHit;
        } else {
            events |= SteelHit;
        }
    };
    for (Bullet& bullet : bullets) {
        if (!bullet.life) continue;
        const float travel = dt * weaponSpec(bullet.weapon).speed;
        const Vec delta{bullet.direction.x * travel, bullet.direction.y * travel};
        const float solid = solidContact(bullet.pos, delta);
        const int target = 1 - bullet.owner;
        const TargetHit hit = contactFighter(bullet.pos, delta, fighters[target]);
        const bool hitBody = hit.time < solid && hit.time <= 1;
        const float fraction = std::min(1.f, std::min(hit.time, solid));
        bullet.pos.x += delta.x * fraction;
        bullet.pos.y += delta.y * fraction;
        --bullet.life;
        if (solid > 1 && !hitBody) continue;
        bullet.life = 0;
        record(bullet.pos, target, bullet.weapon, hitBody, hit.head);
    }
    for (int i = 0; i < 2; ++i) {
        if (!knifeSwing_[i]) continue;
        knifeSwing_[i] = false;
        const Fighter& fighter = fighters[i];
        const Vec origin = fighter.shoulder();
        const int target = 1 - i;
        // The quick slash sweeps either side of the sight line and hits the opponent at most once.
        for (int angle : {0, -19, 19}) {
            const Vec dir = rotate(fighter.aim, angle * kRadians);
            const Vec delta{dir.x * kKnifeReach, dir.y * kKnifeReach};
            const TargetHit hit = contactFighter(origin, delta, fighters[target]);
            if (hit.time > 1 || hit.time >= solidContact(origin, delta)) continue;
            record({origin.x + delta.x * hit.time, origin.y + delta.y * hit.time}, target, Weapon::Knife, true, false);
            break;
        }
    }

    for (Bomb& bomb : bombs) {
        if (!bomb.ticks) continue;
        if (bomb.ticks > kBlastTicks) {
            moveBomb(bomb, dt);
            if (--bomb.ticks != kBlastTicks) continue;
            events |= Explosion;
            for (int i = 0; i < 2; ++i) {
                const Fighter& fighter = fighters[i];
                if (fighter.dead || fighter.shield) continue;
                const Vec delta{fighter.feet.x - bomb.pos.x, fighter.feet.y - fighter.height() * .5f - bomb.pos.y};
                if (delta.x * delta.x + delta.y * delta.y > kBlastRadius * kBlastRadius ||
                    solidContact(bomb.pos, delta) <= 1) continue;
                damage[i] += kBombDamage;
                events |= BodyHit;
            }
        } else {
            --bomb.ticks;
        }
    }

    for (int i = 0; i < 2; ++i) {
        if (!damage[i]) continue;
        Fighter& fighter = fighters[i];
        fighter.hurt = kHurt;
        fighter.health = static_cast<uint8_t>(std::max(0, fighter.health - damage[i]));
        if (fighter.health) continue;
        fighter.dead = kRespawn;
        fighter.reload = 0;
        fighter.flash = 0;
        fighter.holdingBurger = false;
        fighter.burgers = 0;
        fighter.velocity = {};
        events |= Knockout;
    }
    for (int i = 0; i < 2; ++i) {
        const int victim = 1 - i;
        if (!damage[victim] || fighters[victim].health || score[i] == kWinScore) continue;
        if (weaponAt(score[i]) == Weapon::Knife && !knifeHit[victim]) continue;
        const Weapon previous = weaponAt(score[i]++);
        Fighter& fighter = fighters[i];
        fighter.ammo = weaponSpec(weaponAt(score[i])).magazine;
        fighter.reload = spread_[i] = 0;
        if (previous != Weapon::Knife) fighter.flash = 0;
    }
    return events;
}

uint32_t Game::step(float dt, const PadInput in[2]) {
    if (mode_ == arcade::Mode::Client || phase_ == arcade::MatchPhase::MatchEnd || !std::isfinite(dt) || dt <= 0)
        return 0;
    dt = std::min(dt, .05f);
    tick(impact.ticks);
    uint32_t events = 0;
    for (int i = 0; i < 2; ++i) {
        Fighter& fighter = fighters[i];
        const PadInput input = mode_ == arcade::Mode::Solo && i == 1 ? PadInput{} : in[i];
        const bool pressA = input.aCount != lastA_[i];
        const bool pressB = input.bCount != lastB_[i];
        const bool reload = input.jumpCount != lastReload_[i];
        lastA_[i] = input.aCount;
        lastB_[i] = input.bCount;
        lastReload_[i] = input.jumpCount;
        const int stickY = reload ? input.jumpY : input.stickY;
        if (stickY <= kJumpRelease) jumpHeld_[i] = false;
        const bool jump = stickY >= kJumpThreshold && !jumpHeld_[i];
        jumpHeld_[i] |= jump;
        if (!input.a || pressA) suppressFire_[i] = false;
        if (!input.b) suppressBurger_[i] = false;
        tick(fighter.flash);
        tick(fighter.hurt);

        if (fighter.dead) {
            if (phase_ != arcade::MatchPhase::Playing) {
                if (fighter.dead > 1) --fighter.dead;
                continue;
            }
            if (--fighter.dead) continue;
            respawn(i);
            events |= Ready;
        }

        PadInput posture = input;
        if (reload) posture.stickX = input.jumpX;
        aimFromPad(fighter, posture);
        tick(jumpBuffer_[i]);
        if (jump) jumpBuffer_[i] = kJumpBuffer;
        const uint32_t moved = move(fighter, posture.stickX, stickY <= kCrouchThreshold, jumpBuffer_[i] != 0, dt);
        if (moved & Jump) jumpBuffer_[i] = 0;
        events |= moved;
        if (phase_ != arcade::MatchPhase::Playing) continue;
        tick(fighter.shield);
        tick(fireWait_[i]);
        tick(throwWait_[i]);
        const bool wantsThrow = !input.b && (fighter.holdingBurger || pressB) && fighter.burgers && !throwWait_[i];
        fighter.holdingBurger = input.b && fighter.burgers && !throwWait_[i] && !suppressBurger_[i];
        if (wantsThrow) throwBurger(i);
        spread_[i] = std::max(0, int(spread_[i]) - (input.a ? 1 : 2));
        const Weapon weapon = weaponAt(score[i]);
        const auto& spec = weaponSpec(weapon);
        if (fighter.reload && !--fighter.reload) {
            fighter.ammo = spec.magazine;
            events |= Ready;
        }
        if (reload && fighter.ammo < spec.magazine && !fighter.reload) fighter.reload = spec.reload;
        const bool trigger = pressA || (weapon == Weapon::Rifle && input.a);
        if (!suppressFire_[i] && !fighter.holdingBurger && !wantsThrow && trigger && fire(i)) events |= Shot;
    }

    if (phase_ == arcade::MatchPhase::Playing && updatePickups()) events |= Ready;
    events |= resolveCombat(dt);
    if (phase_ == arcade::MatchPhase::RoundEnd) {
        if (!--settle_) {
            phase_ = arcade::MatchPhase::MatchEnd;
            for (Bomb& bomb : bombs) bomb.ticks = 0;
            events |= Finish;
        }
    } else if (std::max(score[0], score[1]) >= kWinScore) {
        phase_ = arcade::MatchPhase::RoundEnd;
        settle_ = kSettle;
        for (Fighter& fighter : fighters) fighter.holdingBurger = false;
    }
    return events;
}

int Game::winner() const {
    if (score[0] == score[1]) return -1;
    return score[0] > score[1] ? 0 : 1;
}

float Game::sightDistance(const Fighter& fighter, Weapon weapon) {
    const float length = weaponSpec(weapon).sightLength * (fighter.crouched ? kCrouchSight : 1);
    const Vec delta{fighter.aim.x * length, fighter.aim.y * length};
    return length * std::min(1.f, solidContact(fighter.shoulder(), delta));
}

void Game::localInput(int local, const PadInput& input) {
    viewLocal_ = local;
    localPad_ = input;
}

void Game::encode(arcade::Writer& w) const {
    w.u8(static_cast<uint8_t>(phase_));
    w.u8(settle_);
    w.u8(score[0]);
    w.u8(score[1]);
    writeVec(w, impact.pos, kPositionScale);
    w.u8(impact.ticks | (impact.body ? kBodyImpact : 0) | (impact.head ? kHeadImpact : 0));
    for (const Fighter& f : fighters) {
        writeVec(w, f.feet, kPositionScale);
        writeVec(w, f.aim, kDirectionScale);
        w.i16(arcade::q16(f.velocity.x, kPositionScale));
        w.u8((f.facing == 1 ? 1 : 0) | (f.grounded ? 2 : 0) | (f.crouched ? 4 : 0) | (f.holdingBurger ? 8 : 0));
        w.u8(f.health);
        w.u8(f.ammo);
        w.u8(f.reload);
        w.u8(f.dead);
        w.u8(f.shield);
        w.u8(f.flash);
        w.u8(f.hurt);
        w.u32(f.burgers);
    }
    uint8_t count = 0;
    for (const Bullet& b : bullets) if (b.life) ++count;
    w.u8(count);
    for (const Bullet& b : bullets) {
        if (!b.life) continue;
        writePosition(w, b.pos, b.owner | (static_cast<uint8_t>(b.weapon) << 1));
        const float angle = std::atan2(b.direction.y, b.direction.x);
        w.u8(static_cast<uint8_t>(std::lround(angle * (256.f / (360 * kRadians)))));
        w.u8(b.life);
    }
    count = 0;
    for (const Bomb& b : bombs) if (b.ticks) ++count;
    w.u8(count);
    for (const Bomb& b : bombs) {
        if (!b.ticks) continue;
        writePosition(w, b.pos, b.owner);
        w.u8(b.ticks);
    }
    w.u16(pickupClock_);
    for (uint32_t countAtPoint : burgersAt) w.u32(countAtPoint);
    for (uint32_t countAtPoint : medkitsAt) w.u32(countAtPoint);
}

bool Game::decode(arcade::Reader& r) {
    const auto phase = static_cast<arcade::MatchPhase>(r.u8());
    const uint8_t settle = r.u8();
    const uint8_t p0 = r.u8(), p1 = r.u8();
    const Vec hitPos = readVec(r, kPositionScale);
    const uint8_t hitFlags = r.u8();
    const Impact hit{hitPos, static_cast<uint8_t>(hitFlags & ~(kBodyImpact | kHeadImpact)),
        (hitFlags & kBodyImpact) != 0, (hitFlags & kHeadImpact) != 0};
    if (phase > arcade::MatchPhase::MatchEnd || settle > kSettle ||
        (phase == arcade::MatchPhase::RoundEnd) != (settle != 0) || p0 > kWinScore || p1 > kWinScore ||
        (phase == arcade::MatchPhase::Playing) != (std::max(p0, p1) < kWinScore) ||
        !validPos(hit.pos) || hit.ticks > kImpactTicks || (hit.head && !hit.body)) return false;

    Fighter decodedFighters[2];
    for (int i = 0; i < 2; ++i) {
        Fighter& f = decodedFighters[i];
        const auto& spec = weaponSpec(weaponAt(i ? p1 : p0));
        f.feet = readVec(r, kPositionScale);
        f.aim = readVec(r, kDirectionScale);
        f.velocity.x = r.i16() / kPositionScale;
        const uint8_t flags = r.u8();
        f.facing = flags & 1 ? 1 : -1;
        f.grounded = (flags & 2) != 0;
        f.crouched = (flags & 4) != 0;
        f.holdingBurger = (flags & 8) != 0;
        f.health = r.u8();
        f.ammo = r.u8();
        f.reload = r.u8();
        f.dead = r.u8();
        f.shield = r.u8();
        f.flash = r.u8();
        f.hurt = r.u8();
        f.burgers = r.u32();
        if (!validPos(f.feet) || f.feet.y < kCeiling || f.feet.x < kWorldGuard ||
            f.feet.x > kWidth - kWorldGuard || !validDir(f.aim) || std::fabs(f.velocity.x) > kRunSpeed ||
            flags > 15 || f.health > kHealth || f.ammo > spec.magazine || f.reload > spec.reload ||
            (f.holdingBurger && (!f.burgers || f.dead || phase != arcade::MatchPhase::Playing)) ||
            f.dead > kRespawn || (f.dead != 0) != (f.health == 0) || f.shield > kShield ||
            f.flash > kRecoilTicks || f.hurt > kHurt || (f.reload && f.ammo >= spec.magazine)) return false;
    }
    const uint8_t count = r.u8();
    if (!r.ok || count > kMaxBullets) return false;
    Bullet decodedBullets[kMaxBullets] = {};
    for (int i = 0; i < count; ++i) {
        Bullet& b = decodedBullets[i];
        uint8_t type;
        b.pos = readPosition(r, type);
        const uint8_t heading = r.u8();
        const float angle = (heading < 128 ? int(heading) : int(heading) - 256) * (360 * kRadians / 256.f);
        b.direction = {std::cos(angle), std::sin(angle)};
        b.life = r.u8();
        b.owner = type & 1;
        b.weapon = static_cast<Weapon>(type >> 1);
        if (!validPos(b.pos) || !b.life || b.weapon >= Weapon::Knife ||
            b.life > weaponSpec(b.weapon).life) return false;
    }
    const uint8_t numBombs = r.u8();
    if (numBombs > kMaxBombs) return false;
    Bomb decodedBombs[kMaxBombs] = {};
    int bombsByOwner[2] = {};
    for (int i = 0; i < numBombs; ++i) {
        Bomb& b = decodedBombs[i];
        b.pos = readPosition(r, b.owner);
        b.ticks = r.u8();
        if (b.owner > 1 || !validPos(b.pos) || !b.ticks || b.ticks > kBombFuse + kBlastTicks ||
            ++bombsByOwner[b.owner] > kMaxBombs / 2) return false;
    }
    const uint16_t pickupClock = r.u16();
    if (pickupClock >= kBurgerPeriod) return false;
    uint32_t decodedBurgers[kPickupPoints], decodedMedkits[kPickupPoints];
    for (uint32_t& countAtPoint : decodedBurgers) countAtPoint = r.u32();
    for (uint32_t& countAtPoint : decodedMedkits) countAtPoint = r.u32();
    if (!r.ok || r.pos != r.len) return false;
    phase_ = phase;
    settle_ = settle;
    score[0] = p0;
    score[1] = p1;
    impact = hit;
    pickupClock_ = pickupClock;
    std::copy_n(decodedFighters, 2, fighters);
    std::copy_n(decodedBullets, kMaxBullets, bullets);
    std::copy_n(decodedBombs, kMaxBombs, bombs);
    std::copy_n(decodedBurgers, kPickupPoints, burgersAt);
    std::copy_n(decodedMedkits, kPickupPoints, medkitsAt);
    return true;
}

}  // namespace fragfest
