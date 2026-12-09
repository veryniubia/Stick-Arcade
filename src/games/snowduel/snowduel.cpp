#include "games/snowduel/snowduel.h"

#include <algorithm>
#include <cmath>
#include <new>

namespace {
using Game = SnowDuelGame;
using Vec = Game::Vec;
constexpr float kPi = 3.14159265f;
constexpr float kBaseRadius = 3.5f;
constexpr float kWalk = 58;
constexpr float kStopMass = 3.9f;
constexpr uint8_t kSnowTicks = 240;  // four seconds at the platform's fixed 60 Hz
constexpr float kSettlement = 1.15f;
constexpr uint16_t kWinningScore = 5;

arcade::IGame* create(void* mem, arcade::Arena&) { return new (mem) Game(); }

Vec forward(float angle) { return {cosf(angle), sinf(angle)}; }

float mass(float radius) {
    const float scale = radius / 10;
    return .12f + scale * scale * scale;
}

float sizeFraction(float radius) {
    return std::min(1.f, std::max(0.f, (radius-kBaseRadius)/(sqrtf(kBaseRadius*kBaseRadius+235.f)-kBaseRadius)));
}

constexpr int kSnowPageCells = 256;
constexpr int kSnowPages = Game::kSnowWidth * Game::kSnowHeight / kSnowPageCells;

int snowIndex(float x, int count) {
    return int(floorf(x / Game::kCell)) + count / 2;
}
}

bool SnowDuelGame::onRink(Vec p) const {
    const float x = p.x / kRinkX, y = p.y / kRinkY;
    const float scale = rinkScale();
    return scale > 0 && x * x + y * y <= scale * scale;
}

float SnowDuelGame::sweepSnow(Vec from, Vec to, float radius) {
    const auto path = to - from;
    const float lengthSquared = path.dot(path);
    if (lengthSquared < .0001f) return 0;
    const float brush = 2.7f + .26f * radius;
    const int left = std::max(0, snowIndex(std::min(from.x, to.x) - brush, kSnowWidth));
    const int right = std::min(kSnowWidth - 1, snowIndex(std::max(from.x, to.x) + brush, kSnowWidth));
    const int top = std::max(0, snowIndex(std::min(from.y, to.y) - brush, kSnowHeight));
    const int bottom = std::min(kSnowHeight - 1, snowIndex(std::max(from.y, to.y) + brush, kSnowHeight));
    int cleared = 0;
    for (int y = top; y <= bottom; ++y) {
        for (int x = left; x <= right; ++x) {
            auto& age = snow[y * kSnowWidth + x];
            if (age) continue;
            const Vec center{(x + .5f - kSnowWidth / 2) * kCell, (y + .5f - kSnowHeight / 2) * kCell};
            const Vec offset = center - from;
            const float along = std::max(0.f, std::min(1.f, offset.dot(path) / lengthSquared));
            const auto distance = offset - path * along;
            if (distance.dot(distance) > brush * brush || !onRink(center)) continue;
            age = kSnowTicks;
            if (offset.dot(offset) > brush * brush) ++cleared;
        }
    }
    // Area swept beyond the starting footprint, divided by brush width, is
    // equivalent fresh-snow distance. The old footprint cannot be harvested twice.
    return cleared * kCell * kCell / (2 * brush);
}

const arcade::GameInfo kSnowDuelInfo = {"snowduel", 8, 8, sizeof(Game), 0, create, 2, false};

float SnowDuelGame::radius(const Player& p) { return sqrtf(kBaseRadius * kBaseRadius + p.packed); }

Vec SnowDuelGame::heldCenter(const Player& p) {
    return p.pos + forward(p.angle) * (kPlayerRadius + radius(p) + .5f);
}

void SnowDuelGame::resetRound() {
    for (int i = 0; i < 2; ++i) {
        auto& p = players[i];
        p = Player();
        const float side = (i ^ int(swapped_)) ? 1.f : -1.f;
        p.pos = {side * 42, side * 14};
        p.angle = atan2f(-p.pos.y, -p.pos.x);
    }
    for (auto& shot : shots) shot = Ball();
    memset(snow, 0, sizeof(snow));
    snowPage_ = 0;
    roundTicks_ = 0;
    settle_ = 0;
    impactTime = 0;
    phase_ = arcade::MatchPhase::Playing;
}

void SnowDuelGame::begin(arcade::Mode mode, uint32_t matchSeed) {
    solo_ = mode == arcade::Mode::Solo;
    seed = matchSeed;
    winner = -1;
    swapped_ = false;
    round_ = 0;
    for (int i = 0; i < 2; ++i) {
        score[i] = 0;
        lastB_[i] = 0;
        heldB_[i] = false;
    }
    resetRound();
}

void SnowDuelGame::prime(const PadInput pads[2]) {
    for (int i = 0; i < 2; ++i) {
        const PadInput pad = solo_ && i == 1 ? PadInput{} : pads[i];
        lastB_[i] = pad.bCount;
        heldB_[i] = pad.b;
    }
}

SnowDuelGame::Vec SnowDuelGame::launchVelocity(const Player& p) {
    const float size = sizeFraction(radius(p));
    const float speed = 185 - 70*size + (65 - 15*size)*p.charge/kChargeTicks;
    return forward(p.angle) * speed;
}

bool SnowDuelGame::launch(Player& p) {
    if (p.packed <= 0 || !onRink(heldCenter(p))) return false;
    for (auto& shot : shots) {
        if (shot.radius > 0) continue;
        const float r = radius(p);
        shot = {heldCenter(p), launchVelocity(p), r, 0};
        shot.charge = p.charge;
        shot.immuneOwner = int(&p - players);
        p.release = 9;
        p.packed = 0;
        return true;
    }
    return false;
}

void SnowDuelGame::drive(Player& p, const PadInput& pad, float dt) {
    if (p.out) {
        p.fall = std::min(p.fall + dt, .6f);
        p.pos = p.pos + p.drift * (dt * .35f);
        p.drift = p.drift * expf(-8 * dt);
        return;
    }

    const Vec oldCenter = heldCenter(p);
    const float load = p.packed > 0 ? mass(radius(p)) / kStopMass : 0;
    if (p.release) --p.release;
    if (p.brace) --p.brace;
    p.walking = pad.a && !p.brake && !p.charge;
    if (p.brake) --p.brake;
    const float speed = p.walking ? kWalk * std::max(.27f, 1 - load) : 0;
    const float aim = std::isfinite(pad.aim) ? pad.aim : 0;
    // Separate engage and release angles keep a resting hand from toggling a turn.
    const float bank = fabsf(aim);
    const bool continuing = p.steer * aim > 0;
    const float releaseAngle = p.walking ? 3.f : 2.f;
    const float engageAngle = p.walking ? 4.f : 3.f;
    constexpr float fullSteerAngle = 18.f;
    p.steer = bank > (continuing ? releaseAngle : engageAngle)
        ? copysignf(std::min(1.f, (bank - releaseAngle) / (fullSteerAngle - releaseAngle)), aim) : 0;
    const float turn = p.packed <= 0 ? 3.4f :
        (p.walking ? 3.2f - 1.4f * std::min(1.f, load) : 3.65f);
    const float delta = p.steer * turn * dt;
    const Vec walking = forward(p.angle + delta * .5f) * speed;
    p.angle = remainderf(p.angle + delta, 2 * kPi);
    if (!p.walking && p.packed > 0 && delta != 0) {
        const Vec pivot = oldCenter - forward(p.angle) * (kPlayerRadius + radius(p) + .5f);
        if (onRink(pivot)) p.pos = pivot;
        else p.angle = remainderf(p.angle - delta, 2 * kPi);
    }
    p.velocity = walking + p.drift;
    p.pos = p.pos + p.velocity * dt;
    p.drift = p.drift * expf(-4.6f * dt);

    const Vec newCenter = heldCenter(p);
    if (!onRink(newCenter)) {
        // A held ball whose center leaves the platform drops over the cliff.
        for (auto& shot : shots) {
            if (p.packed <= 0 || shot.radius > 0) continue;
            shot = {heldCenter(p), p.velocity, radius(p), .01f};
            break;
        }
        if (p.packed > 0) p.brake = 14;
        p.charge = 0;
        p.packed = 0;
        return;
    }
    if (speed <= 0) return;
    const float fresh = sweepSnow(oldCenter, newCenter, radius(p));
    p.packed = std::min(235.f, p.packed + 1.95f * fresh);
}

uint32_t SnowDuelGame::collide() {
    struct Body {
        Vec pos, velocity;
        float radius, inverseMass;
        int owner;
        Ball* shot;
        bool held;
    };
    Body bodies[4 + kShots];
    int count = 0;
    for (int i = 0; i < 2; ++i) {
        const auto& p = players[i];
        if (p.out) continue;
        const float weight = 1.55f + (p.packed > 0 ? .4f * mass(radius(p)) : 0);
        bodies[count++] = {p.pos, p.velocity, kPlayerRadius, 1 / weight, i, nullptr, false};
        if (p.packed > 0) bodies[count++] = {heldCenter(p), p.velocity, radius(p), 1 / weight, i, nullptr, true};
    }
    for (auto& shot : shots) {
        if (shot.radius > 0 && shot.fall == 0)
            bodies[count++] = {shot.pos, shot.velocity, shot.radius, 1 / mass(shot.radius), -1, &shot, false};
    }

    auto apply = [&](Body& body, Vec push, Vec impulse) {
        if (body.shot) {
            body.shot->pos = body.shot->pos + push;
            body.shot->velocity = body.shot->velocity + impulse;
            body.pos = body.shot->pos;
            body.velocity = body.shot->velocity;
            return;
        }
        auto& p = players[body.owner];
        p.pos = p.pos + push;
        p.drift = p.drift + impulse;
        p.velocity = p.velocity + impulse;
        for (int j = 0; j < count; ++j) {
            if (bodies[j].owner != body.owner) continue;
            bodies[j].pos = bodies[j].pos + push;
            bodies[j].velocity = p.velocity;
        }
    };
    uint32_t events = 0;
    float strongest = 0;
    for (int i = 0; i < count; ++i) {
        auto& a = bodies[i];
        for (int j = i + 1; j < count; ++j) {
            auto& b = bodies[j];
            if (a.owner >= 0 && a.owner == b.owner) continue;
            // Player bodies precede projectiles. Ignore destroyed bodies for the rest of this tick.
            if ((a.held && players[a.owner].packed <= 0) || (b.held && players[b.owner].packed <= 0)
                || (a.shot && a.shot->radius <= 0) || (b.shot && b.shot->radius <= 0)) continue;
            if (b.shot && a.owner >= 0 && b.shot->immuneOwner == a.owner) continue;
            const Vec offset = b.pos - a.pos;
            const float overlap = a.radius + b.radius;
            if (offset.dot(offset) >= overlap * overlap) continue;
            const float distance = offset.length();
            const Vec normal = distance > .001f ? offset * (1 / distance) : Vec{1, 0};
            const float closing = (a.velocity - b.velocity).dot(normal);
            if (a.owner >= 0 && b.shot) {
                auto& target = players[a.owner];
                const bool hadBall = target.packed > 0;
                const float size = sizeFraction(b.radius);
                const float travel = 10 + 18*size + (8+8*size)*b.shot->charge/kChargeTicks;
                const Vec direction = b.velocity * (1.f / std::max(.001f,b.velocity.length()));
                // Integrate discrete exponential drag to the requested free-slide distance.
                const Vec kick = direction * (travel * 60.f * (1-expf(-4.6f/60.f)));
                apply(a, {}, kick);
                target.charge = 0;
                target.packed = 0;
                const bool heavy = travel >= 18.f;
                target.brace = heavy ? 14 : 8;
                const Vec contact = a.pos + normal*a.radius;
                *b.shot = Ball();
                events |= Impact;
                if (heavy) events |= HeavyImpact;
                if (kick.length() >= strongest) {
                    strongest = kick.length();
                    impactPos = contact;
                    impactTime = 14;
                    heavyImpact = heavy;
                    shattered = hadBall;
                    sprayAngle = uint8_t(int(lroundf(atan2f(-direction.y,-direction.x)*128/kPi)) & 255);
                }
                continue;
            }
            const float inverseSum = a.inverseMass + b.inverseMass;
            const float correction = (overlap - distance) / inverseSum;
            const float bounce = a.shot && b.shot ? .82f : .36f;
            const float impulse = std::max(0.f, closing) * (1 + bounce) / inverseSum;
            // A snowball drives the opposing player (or their braced ball) back.
            // Keep ball rebounds and plain shoulder contact on their usual response.
            const float kickA = a.owner >= 0 && (b.shot || b.held) ? 1.8f : 1.f;
            const float kickB = b.owner >= 0 && (a.shot || a.held) ? 1.8f : 1.f;
            const Vec contact = a.pos + normal * (a.radius - (overlap-distance)*.5f);
            const bool fromA = a.velocity.dot(normal) >= -b.velocity.dot(normal);
            apply(a, normal * (-correction * a.inverseMass), normal * (-impulse * a.inverseMass * kickA));
            apply(b, normal * (correction * b.inverseMass), normal * (impulse * b.inverseMass * kickB));
            if (closing > 14) {
                events |= Impact;
                const bool heavy = impulse >= 46;
                if (heavy) events |= HeavyImpact;
                for (auto* body : {&a, &b}) {
                    if (body->owner >= 0 && players[body->owner].packed > 0)
                        players[body->owner].brace = heavy ? 14 : 8;
                }
                if (impulse > strongest) {
                    strongest = impulse;
                    impactPos = contact;
                    impactTime = 14;
                    heavyImpact = heavy;
                    shattered = false;
                    const Vec spray = normal * (fromA ? -1.f : 1.f);
                    sprayAngle = uint8_t(int(lroundf(atan2f(spray.y,spray.x)*128/kPi)) & 255);
                }
            }
        }
    }
    return events;
}

uint32_t SnowDuelGame::step(float dt, const PadInput in[2]) {
    using arcade::MatchPhase;
    if (phase_ == MatchPhase::MatchEnd) return 0;
    const bool live = phase_ == MatchPhase::Playing;
    const PadInput pads[2] = {in[0], solo_ ? PadInput{} : in[1]};
    uint32_t events = 0;
    if (live && roundTicks_ < kRings * kDropTicks) ++roundTicks_;
    for (auto& age : snow) if (age) --age;
    if (impactTime) --impactTime;

    for (int i = 0; i < 2; ++i) {
        const bool pressed = lastB_[i] != pads[i].bCount || (!heldB_[i] && pads[i].b);
        auto& p = players[i];
        if (!live || p.out || p.packed <= 0) p.charge = 0;
        else if (pads[i].b) {
            if ((pressed || p.charge) && p.charge < kChargeTicks) {
                if (++p.charge == kChargeTicks) events |= Charged;
            }
        } else {
            // bCount also captures a tap completed between two network samples.
            if ((p.charge || pressed) && launch(p)) events |= Launch;
            p.charge = 0;
        }
        const bool carrying = p.packed > 0;
        drive(p, live ? pads[i] : PadInput(), dt);
        if (carrying && !p.out && p.packed == 0) events |= BallDrop;
    }
    prime(pads);
    for (auto& shot : shots) {
        if (shot.radius <= 0) continue;
        if (shot.fall > 0) {
            shot.fall += dt;
            shot.pos = shot.pos + shot.velocity * (dt * .25f);
            shot.velocity = shot.velocity * expf(-8 * dt);
            if (shot.fall > .43f) shot = Ball();
            continue;
        }
        const Vec from = shot.pos;
        shot.pos = shot.pos + shot.velocity * dt;
        shot.velocity = shot.velocity * expf(-1.15f * dt);
        if (shot.immuneOwner >= 0) {
            const auto& owner = players[shot.immuneOwner];
            if ((shot.pos-owner.pos).length() > shot.radius+kPlayerRadius &&
                (owner.packed <= 0 || (shot.pos-heldCenter(owner)).length() > shot.radius+radius(owner)))
                shot.immuneOwner = -1;
        }
        sweepSnow(from, shot.pos, shot.radius);
        if (!onRink(shot.pos)) shot.fall = .01f;
        else if (shot.velocity.dot(shot.velocity) < 16) shot = Ball();
    }
    events |= collide();
    for (auto& p : players) {
        if (p.out || onRink(p.pos)) continue;
        p.out = true;
        p.drift = p.velocity;
        if (phase_ == MatchPhase::Playing) {
            phase_ = MatchPhase::RoundEnd;
            settle_ = kSettlement;
        }
        events |= Fall;
    }
    if (phase_ != MatchPhase::RoundEnd) return events;
    settle_ -= dt;
    if (settle_ > 0) return events;

    for (int i = 0; i < 2; ++i) {
        if (players[i ^ 1].out && score[i] < kWinningScore) ++score[i];
    }
    const int leader = score[1] > score[0] ? 1 : 0;
    if (score[leader] >= kWinningScore) {
        winner = score[0] == score[1] ? -1 : leader;
        phase_ = MatchPhase::MatchEnd;
        return events | Finish;
    }
    swapped_ = !swapped_;
    ++round_;
    resetRound();
    return events | Round;
}

#ifdef DEBUG_REMOTE
// Place an incoming ball in front of a braced player for framebuffer checks.
bool SnowDuelGame::debugKey(char key) {
    if (key != '1' && key != '2') return false;
    resetRound();
    auto& p = players[0];
    p.pos = {-20, 0};
    p.angle = 0;
    p.packed = 72;
    const float r = key == '1' ? 5.f : 10.f;
    shots[0] = {heldCenter(p) + Vec{radius(p)+r+12, 0}, {key == '1' ? -80.f : -180.f,0}, r, 0};
    return true;
}
#endif

void SnowDuelGame::encode(arcade::Writer& w) const {
    const auto vec = [&](Vec p) { w.i16(arcade::q16(p.x, 64)); w.i16(arcade::q16(p.y, 64)); };
    // The header shares one byte with the page index to fit the radio payload.
    w.u8(uint8_t(phase_) | ((winner + 1) << 2) | (snowPage_ << 4));
    w.u16(roundTicks_);
    vec(impactPos);
    w.u8(impactTime | (shattered ? 64 : 0) | (heavyImpact ? 128 : 0));
    w.u8(sprayAngle);
    for (int i = 0; i < 2; ++i) {
        const auto& p = players[i];
        w.u16(score[i]);
        vec(p.pos);
        vec(p.drift);
        w.u8(arcade::q8((p.steer + 1) * .5f, 254));
        w.u8((p.brace << 4) | p.release);
        w.u8((p.walking ? 128 : 0) | p.charge);
        w.i16(arcade::q16(p.angle, 4000));
        w.u16(uint16_t(lroundf(p.packed * 32)));
        w.u8(p.out ? 1 + arcade::q8(p.fall, 120) : 0);
    }
    for (const auto& shot : shots) {
        vec(shot.pos);
        w.u16(uint16_t(lroundf(shot.radius * 256)));
        w.u8(arcade::q8(shot.fall, 120));
    }
    // Rotate through the terrain so every snapshot can fit a full set of
    // bodies plus one independently recoverable snow page.
    w.u8(round_);
    const int start = snowPage_ * kSnowPageCells;
    snowPage_ = (snowPage_ + 1) % kSnowPages;
    for (int i = start; i < start + kSnowPageCells; i += 2)
        w.u8(((snow[i] + 15) / 16) | (((snow[i + 1] + 15) / 16) << 4));
}

bool SnowDuelGame::decode(arcade::Reader& r) {
    SnowDuelGame next = *this;
    const auto vec = [&]() -> Vec { const float x = r.i16() / 64.f; return {x, r.i16() / 64.f}; };
    const auto header = r.u8();
    const int state = header & 3, result = (header >> 2) & 3, page = header >> 4;
    next.roundTicks_ = r.u16();
    if (next.roundTicks_ > kDropTicks * kRings) return false;
    if (state > uint8_t(arcade::MatchPhase::MatchEnd) || result > 2) return false;
    next.phase_ = arcade::MatchPhase(state);
    next.winner = int(result) - 1;
    next.impactPos = vec();
    const auto impact = r.u8();
    next.heavyImpact = (impact & 128) != 0;
    next.shattered = impact & 64;
    next.impactTime = impact & 63;
    next.sprayAngle = r.u8();
    if (next.impactTime > 14) return false;
    for (int i = 0; i < 2; ++i) {
        auto& p = next.players[i];
        next.score[i] = r.u16();
        p.pos = vec();
        p.drift = vec();
        p.steer = r.u8() / 127.f - 1;
        const auto action = r.u8();
        p.brace = action >> 4;
        p.release = action & 15;
        if (p.brace > 14) return false;
        const auto pose = r.u8();
        p.walking = pose & 128;
        p.charge = pose & 127;
        if (p.charge > kChargeTicks) return false;
        p.angle = r.i16() / 4000.f;
        p.packed = r.u16() / 32.f;
        const auto fall = r.u8();
        p.out = fall > 0;
        p.fall = p.out ? (fall - 1) / 120.f : 0;
    }
    for (auto& shot : next.shots) {
        shot.pos = vec();
        shot.radius = r.u16() / 256.f;
        if (shot.radius > 25) return false;
        shot.fall = r.u8() / 120.f;
    }
    const auto round = r.u8();
    if (page >= kSnowPages) return false;
    if (round != next.round_) {
        next.round_ = round;
        memset(next.snow, 0, sizeof(next.snow));
    }
    const int start = page * kSnowPageCells;
    for (int i = start; i < start + kSnowPageCells; i += 2) {
        const auto pair = r.u8();
        next.snow[i] = (pair & 15) * 16;
        next.snow[i + 1] = (pair >> 4) * 16;
    }
    if (!r.ok) return false;
    *this = next;
    return true;
}
