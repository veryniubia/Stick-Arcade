#include "games/fragfest/fragfest.h"

#include <algorithm>
#include <cmath>
#include <new>

namespace {

arcade::IGame* create(void* mem, arcade::Arena&) { return new (mem) fragfest::Game(); }

}  // namespace

const arcade::GameInfo kFragFestInfo = {
    "fragfest", 9, 2, sizeof(fragfest::Game), 0, create, 2, false, true,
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
constexpr Block kGuardPanel{284, 52, 294, 72, Surface::Panel};
constexpr Block kPress{300, 95, 340, Game::kFloor, Surface::Press};

constexpr Vec kSpawns[] = {
    {51, Game::kFloor}, {70, kEntrance.top}, {164, kWalkway.top}, {194, kUpperDeck.top},
    {182, Game::kFloor}, {270, kCentralWalkway.top}, {276, Game::kFloor},
};

constexpr float kAcceleration = 680, kBrake = 960, kAirAcceleration = 480;
constexpr float kGravity = 535, kJumpSpeed = 229, kFallSpeed = 275;
constexpr float kWorldGuard = 6, kCoincident = .001f;
constexpr int kAimDeadZone = 18, kFacingDeadZone = 12;
constexpr int kJumpBuffer = 7, kHurt = 12;
constexpr uint8_t kBodyImpact = 0x80;
constexpr int kSpreadPerShot = 10;
constexpr int kMaxSpreadCharge = 30;
constexpr float kMaxSpreadRadians = 0.08726646f;  // Five degrees to either side.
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

// Keep fighter collision and projectile collision at the same subpixel boundaries.
float contactFighter(Vec pos, Vec delta, Vec feet) {
    const Vec relative{pos.x - feet.x, pos.y - feet.y};
    return contact(relative, delta, {-Game::kHalfBody, -Game::kBodyHeight, Game::kHalfBody, 0, Surface::Catwalk});
}

constexpr float kPositionScale = 16, kDirectionScale = 1000;
constexpr size_t kSnapshotHeader = 20;  // session envelope from net_session
constexpr size_t kStateBytes = 10 + 2 * 18 + Game::kMaxBullets * 10;
static_assert(kSnapshotHeader + kStateBytes <= arcade::kMaxPacket, "FragFest snapshots must fit ESP-NOW");
static_assert((Game::kWidth + 10) * kPositionScale < 32767, "FragFest coordinates must fit i16");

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

}  // namespace

const Block Game::blocks[] = {
    kEntrance, kLowCrate, kWalkway, kUpperDeck, kHighCrate, kCentralWalkway,
    {296, 37, 344, 43, Surface::Catwalk}, kPress, {308, 64, 332, 70, Surface::Catwalk},
    mirror(kCentralWalkway), mirror(kHighCrate), mirror(kUpperDeck), mirror(kWalkway),
    mirror(kLowCrate), mirror(kEntrance),
    kGuardPanel, mirror(kGuardPanel),
};

void Game::begin(arcade::Mode mode, uint32_t seed) {
    mode_ = mode;
    const bool p0Right = (seed & 1u) != 0;
    random_ = seed ? seed : 0x6d2b79f5u;
    uint32_t spreadSeed = random_;
    phase_ = arcade::MatchPhase::Playing;
    settle_ = 0;
    impact = {};
    for (Bullet& bullet : bullets) bullet = {};
    for (int i = 0; i < 2; ++i) {
        const bool right = (i == 0) == p0Right;
        spreadRandom_[i] = nextRandom(spreadSeed);
        place(i, {right ? kWidth - kSpawns[0].x : kSpawns[0].x, kFloor}, right ? -1 : 1, 0);
        score[i] = 0;
    }
    const PadInput neutral[2] = {};
    prime(neutral);
    localPad_ = {};
}

void Game::prime(const PadInput in[2]) {
    for (int i = 0; i < 2; ++i) {
        lastA_[i] = in[i].aCount;
        lastB_[i] = in[i].bCount;
        suppressFire_[i] = in[i].a;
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
    fireWait_[i] = jumpBuffer_[i] = spread_[i] = 0;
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

void Game::aimWithStick(Fighter& fighter, const PadInput& input) {
    const int x = std::max(-100, std::min<int>(input.stickX, 100));
    const int y = std::max(-100, std::min<int>(input.stickY, 100));
    const int squared = x * x + y * y;
    if (squared < kAimDeadZone * kAimDeadZone) {
        fighter.aim = {static_cast<float>(fighter.facing), 0};
        return;
    }
    const float invLength = 1 / std::sqrt(static_cast<float>(squared));
    fighter.aim = {x * invLength, -y * invLength};
    if (std::abs(x) >= kFacingDeadZone) fighter.facing = x > 0 ? 1 : -1;
}

uint32_t Game::move(Fighter& fighter, float aim, bool jump, float dt) {
    uint32_t events = 0;
    if (jump && fighter.grounded) {
        fighter.velocity.y = -kJumpSpeed;
        fighter.grounded = false;
        events = Jump;
    }

    const float axis = std::isfinite(aim) ? clamp((std::fabs(aim) - 5) / 27, 0.f, 1.f) : 0;
    const float target = axis ? std::copysign(kRunSpeed * axis, aim) : 0;
    const float acceleration = fighter.grounded ? (axis ? kAcceleration : kBrake) : kAirAcceleration;
    fighter.velocity.x = approach(fighter.velocity.x, target, acceleration * dt);
    const Vec old = fighter.feet;
    const float nextX = old.x + fighter.velocity.x * dt;
    float x = clamp(nextX, kWorldGuard, kWidth - kWorldGuard);
    for (const Block& block : blocks) {
        if (block.kind == Surface::Catwalk || !overlaps(old.y - kBodyHeight, old.y, block.top, block.bottom))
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
            if (block.kind != Surface::Catwalk && old.y - kBodyHeight >= block.bottom &&
                overlaps(x - kHalfBody, x + kHalfBody, block.left, block.right))
                ceiling = std::max(ceiling, static_cast<float>(block.bottom + kBodyHeight));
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
    if (fireWait_[i] || fighter.reload || !fighter.ammo) return false;
    for (Bullet& bullet : bullets) {
        if (bullet.life) continue;
        bullet.pos = {fighter.feet.x, fighter.feet.y - kShoulder};
        bullet.direction = fighter.aim;
        if (spread_[i]) {
            // An idle rifle fires along the aim vector. Held fire reaches the cap by shot seven.
            const float sample = (nextRandom(spreadRandom_[i]) >> 16) * (2.f / 65535.f) - 1.f;
            const int fullShotCharge = kMaxSpreadCharge - kShotInterval;
            const float angle = sample * kMaxSpreadRadians * std::min<int>(spread_[i], fullShotCharge) / fullShotCharge;
            const float c = std::cos(angle), s = std::sin(angle);
            bullet.direction = {fighter.aim.x * c - fighter.aim.y * s, fighter.aim.x * s + fighter.aim.y * c};
        }
        bullet.life = kBulletLife;
        bullet.owner = static_cast<uint8_t>(i);
        fighter.flash = kRecoilTicks;
        spread_[i] = std::min(kMaxSpreadCharge, spread_[i] + kSpreadPerShot);
        fighter.shield = 0;
        fireWait_[i] = kShotInterval;
        if (!--fighter.ammo) fighter.reload = kReload;
        return true;
    }
    return false;
}

uint32_t Game::advanceBullets(float dt) {
    uint32_t events = 0;
    int damage[2] = {};
    const float travel = dt * kBulletSpeed;
    constexpr Block walls[] = {
        {-1, -1, 0, kFloor, Surface::Press},
        {kWidth, -1, kWidth + 1, kFloor, Surface::Press},
        {0, kFloor, kWidth, kFloor + 1, Surface::Press},
        {0, -1, kWidth, 0, Surface::Press},
    };
    for (Bullet& bullet : bullets) {
        if (!bullet.life) continue;
        const Vec delta{bullet.direction.x * travel, bullet.direction.y * travel};
        float solid = 2;
        for (const Block& wall : walls) solid = std::min(solid, contact(bullet.pos, delta, wall));
        for (const Block& block : blocks) {
            if (block.kind == Surface::Catwalk) continue;
            if (!overlaps(std::min(bullet.pos.x, bullet.pos.x + delta.x) - kCoincident,
                          std::max(bullet.pos.x, bullet.pos.x + delta.x) + kCoincident,
                          block.left, block.right)) continue;
            solid = std::min(solid, contact(bullet.pos, delta, block));
        }
        const int target = 1 - bullet.owner;
        const Fighter& fighter = fighters[target];
        const float body = fighter.dead ? 2.f : contactFighter(bullet.pos, delta, fighter.feet);
        const bool hitBody = body < solid && body <= 1;
        const float fraction = std::min(1.f, std::min(body, solid));
        bullet.pos.x += delta.x * fraction;
        bullet.pos.y += delta.y * fraction;
        --bullet.life;
        if (solid > 1 && !hitBody) continue;
        bullet.life = 0;
        const bool damagingHit = hitBody && !fighter.shield;
        impact = {{clamp(bullet.pos.x, 0.f, kWidth), clamp(bullet.pos.y, 0.f, kFloor)}, kImpactTicks, damagingHit};
        if (damagingHit) {
            damage[target] += kDamage;
            events |= BodyHit;
        } else {
            events |= SteelHit;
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
        fighter.velocity = {};
        if (score[1 - i] < kWinScore) ++score[1 - i];
        events |= Knockout;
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
        lastA_[i] = input.aCount;
        lastB_[i] = input.bCount;
        if (!input.a || pressA) suppressFire_[i] = false;
        tick(fighter.flash);
        tick(fighter.hurt);

        if (fighter.dead) {
            if (phase_ != arcade::MatchPhase::Playing) {
                if (fighter.dead > 1) --fighter.dead;
                continue;
            }
            if (--fighter.dead) continue;
            respawn(i);
            events |= Respawned;
        }

        aimWithStick(fighter, input);
        tick(jumpBuffer_[i]);
        if (pressB) jumpBuffer_[i] = kJumpBuffer;
        const uint32_t moved = move(fighter, input.aim, jumpBuffer_[i] != 0, dt);
        if (moved & Jump) jumpBuffer_[i] = 0;
        events |= moved;
        if (phase_ != arcade::MatchPhase::Playing) continue;
        tick(fighter.shield);
        tick(fireWait_[i]);
        spread_[i] = std::max(0, int(spread_[i]) - (input.a ? 1 : 2));
        if (fighter.reload && !--fighter.reload) {
            fighter.ammo = kMagazine;
            events |= Reloaded;
        }
        if (!suppressFire_[i] && (input.a || pressA) && fire(i)) events |= Shot;
    }

    events |= advanceBullets(dt);
    if (phase_ == arcade::MatchPhase::RoundEnd) {
        if (!--settle_) {
            phase_ = arcade::MatchPhase::MatchEnd;
            events |= Finish;
        }
    } else if (std::max(score[0], score[1]) >= kWinScore) {
        phase_ = arcade::MatchPhase::RoundEnd;
        settle_ = kSettle;
    }
    return events;
}

int Game::winner() const {
    if (score[0] == score[1]) return -1;
    return score[0] > score[1] ? 0 : 1;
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
    w.u8(impact.ticks | (impact.body ? kBodyImpact : 0));
    for (const Fighter& f : fighters) {
        writeVec(w, f.feet, kPositionScale);
        writeVec(w, f.aim, kDirectionScale);
        w.i16(arcade::q16(f.velocity.x, kPositionScale));
        w.u8((f.facing == 1 ? 1 : 0) | (f.grounded ? 2 : 0));
        w.u8(f.health);
        w.u8(f.ammo);
        w.u8(f.reload);
        w.u8(f.dead);
        w.u8(f.shield);
        w.u8(f.flash);
        w.u8(f.hurt);
    }
    uint8_t count = 0;
    for (const Bullet& b : bullets) if (b.life) ++count;
    w.u8(count);
    for (const Bullet& b : bullets) {
        if (!b.life) continue;
        writeVec(w, b.pos, kPositionScale);
        writeVec(w, b.direction, kDirectionScale);
        w.u8(b.life);
        w.u8(b.owner);
    }
}

bool Game::decode(arcade::Reader& r) {
    const auto phase = static_cast<arcade::MatchPhase>(r.u8());
    const uint8_t settle = r.u8();
    const uint8_t p0 = r.u8(), p1 = r.u8();
    const Vec hitPos = readVec(r, kPositionScale);
    const uint8_t hitFlags = r.u8();
    const Impact hit{hitPos, static_cast<uint8_t>(hitFlags & ~kBodyImpact), (hitFlags & kBodyImpact) != 0};
    if (phase > arcade::MatchPhase::MatchEnd || settle > kSettle ||
        (phase == arcade::MatchPhase::RoundEnd) != (settle != 0) || p0 > kWinScore || p1 > kWinScore ||
        (phase == arcade::MatchPhase::Playing) != (std::max(p0, p1) < kWinScore) ||
        !validPos(hit.pos) || hit.ticks > kImpactTicks) return false;

    Fighter decodedFighters[2];
    for (Fighter& f : decodedFighters) {
        f.feet = readVec(r, kPositionScale);
        f.aim = readVec(r, kDirectionScale);
        f.velocity.x = r.i16() / kPositionScale;
        const uint8_t flags = r.u8();
        f.facing = flags & 1 ? 1 : -1;
        f.grounded = (flags & 2) != 0;
        f.health = r.u8();
        f.ammo = r.u8();
        f.reload = r.u8();
        f.dead = r.u8();
        f.shield = r.u8();
        f.flash = r.u8();
        f.hurt = r.u8();
        if (!validPos(f.feet) || f.feet.y < kCeiling || f.feet.x < kWorldGuard ||
            f.feet.x > kWidth - kWorldGuard || !validDir(f.aim) || std::fabs(f.velocity.x) > kRunSpeed ||
            flags > 3 || f.health > kHealth || f.ammo > kMagazine || f.reload > kReload ||
            f.dead > kRespawn || (f.dead != 0) != (f.health == 0) || f.shield > kShield ||
            f.flash > kRecoilTicks || f.hurt > kHurt || (f.reload && f.ammo)) return false;
    }
    const uint8_t count = r.u8();
    if (!r.ok || count > kMaxBullets) return false;
    Bullet decodedBullets[kMaxBullets] = {};
    for (int i = 0; i < count; ++i) {
        Bullet& b = decodedBullets[i];
        b.pos = readVec(r, kPositionScale);
        b.direction = readVec(r, kDirectionScale);
        b.life = r.u8();
        b.owner = r.u8();
        if (!validPos(b.pos) || !validDir(b.direction) || !b.life || b.life > kBulletLife || b.owner > 1) return false;
    }
    if (!r.ok || r.pos != r.len) return false;
    phase_ = phase;
    settle_ = settle;
    score[0] = p0;
    score[1] = p1;
    impact = hit;
    std::copy_n(decodedFighters, 2, fighters);
    std::copy_n(decodedBullets, kMaxBullets, bullets);
    return true;
}

}  // namespace fragfest
