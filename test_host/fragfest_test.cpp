#include "games/fragfest/fragfest.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>

void fragfest::Game::draw(int, const arcade::DrawCtx&) {}
void fragfest::Game::sfx(uint32_t) {}

namespace {

using fragfest::Game;
using arcade::MatchPhase;
constexpr float kTick = 1.f / 60;

Game fresh(arcade::Mode mode = arcade::Mode::Host) {
    Game game;
    game.begin(mode, 42);
    return game;
}

uint32_t advance(Game& game, const PadInput (&pads)[2], int ticks) {
    uint32_t events = 0;
    for (int i = 0; i < ticks; ++i) events |= game.step(kTick, pads);
    return events;
}

void controls() {
    auto game = fresh();
    assert(game.fighters[0].feet.x < 120 && game.fighters[1].feet.x > 520);
    assert(game.fighters[0].aim.x == 1 && game.fighters[0].aim.y == 0);
    assert(game.fighters[1].aim.x == -1 && game.fighters[1].aim.y == 0);
    PadInput pads[2] = {};
    auto& me = game.fighters[0];
    const float startX = me.feet.x;
    pads[0].aim = 32;
    pads[0].stickX = -80;
    pads[0].stickY = 60;
    ++pads[0].aCount;
    ++pads[0].bCount;
    assert((advance(game, pads, 1) & (Game::Shot | Game::Jump)) == (Game::Shot | Game::Jump));
    assert(me.feet.x > startX && me.feet.y < Game::kFloor);
    assert(me.facing == -1 && std::fabs(me.aim.x + .8f) < .001f && std::fabs(me.aim.y + .6f) < .001f);
    assert(game.bullets[0].pos.x < me.feet.x && game.bullets[0].direction.y < 0);
    pads[0].stickX = 2;
    pads[0].stickY = 5;
    pads[0].aim = 0;
    advance(game, pads, 10);
    assert(me.facing == -1 && me.aim.x == -1 && me.aim.y == 0);
    pads[0].stickX = 0;
    pads[0].stickY = -100;
    advance(game, pads, 1);
    assert(me.facing == -1 && me.aim.x == 0 && me.aim.y > .99f);
    pads[0].stickY = 0;
    advance(game, pads, 1);
    assert(me.facing == -1 && me.aim.x == -1 && me.aim.y == 0);
    pads[0].stickX = 100;
    pads[0].stickY = 0;
    advance(game, pads, 1);
    assert(me.facing == 1 && me.aim.x > .99f);

    auto solo = fresh(arcade::Mode::Solo);
    const float dummyX = solo.fighters[1].feet.x;
    pads[0] = {};
    pads[1].a = true;
    pads[1].aim = -80;
    pads[1].stickX = -100;
    ++pads[1].bCount;
    assert(!advance(solo, pads, 30));
    assert(solo.fighters[1].feet.x == dummyX && solo.fighters[1].ammo == Game::kMagazine);
}

void platformsAndCover() {
    auto game = fresh();
    PadInput pads[2] = {};
    auto& me = game.fighters[0];
    auto& foe = game.fighters[1];
    ++pads[0].bCount;
    advance(game, pads, 40);
    assert(me.grounded && me.feet.y == 76);
    me.feet = {190, 86};
    ++pads[0].bCount;
    advance(game, pads, 40);
    assert(me.grounded && me.feet.y == 48);

    me.feet = {85, Game::kFloor};
    foe.feet = {150, Game::kFloor};
    pads[0].aim = 32;
    advance(game, pads, 24);
    assert(me.feet.x == 106 - Game::kHalfBody);
    me.feet = {85, Game::kFloor};
    pads[0].aim = 0;
    ++pads[0].aCount;
    assert(advance(game, pads, 20) & Game::SteelHit);
    assert(foe.health == Game::kHealth && game.impact.pos.x == 106 && !game.impact.body);

    // A shot across the gap between the crate and the catwalk hits the raised target.
    me.feet = {82, 76};
    foe.feet = {156, 86};
    pads[0].stickX = 100;
    pads[0].stickY = -14;
    ++pads[0].aCount;
    assert(advance(game, pads, 10) & Game::BodyHit);
    assert(foe.health == Game::kHealth - Game::kDamage && game.impact.body);

    // A standing opponent can be hit through the grate from above and below.
    me.feet = {55, 76};
    foe.feet = {55, Game::kFloor};
    pads[0].stickX = 0;
    pads[0].stickY = -100;
    ++pads[0].aCount;
    assert(advance(game, pads, 10) & Game::BodyHit);
    assert(foe.health == Game::kHealth - 2 * Game::kDamage && game.impact.body);
    pads[1].stickY = 100;
    ++pads[1].aCount;
    assert(advance(game, pads, 10) & Game::BodyHit);
    assert(me.health == Game::kHealth - Game::kDamage);

    // The solid panel stops a shot across the upper lanes.
    me.feet = {270, 72};
    foe.feet = {320, 64};
    pads[0].stickY = 0;
    ++pads[0].aCount;
    assert(advance(game, pads, 10) & Game::SteelHit);
    assert(foe.health == Game::kHealth - 2 * Game::kDamage && game.impact.pos.x == 284 && !game.impact.body);

    me.feet = {275, Game::kFloor};
    foe.feet = {356, Game::kFloor};
    ++pads[0].aCount;
    assert(advance(game, pads, 10) & Game::SteelHit);
    assert(foe.health == Game::kHealth - 2 * Game::kDamage && game.impact.pos.x == 300 && !game.impact.body);
}

void rifleSpread() {
    auto game = fresh();
    auto repeat = fresh();
    PadInput pads[2] = {};
    pads[0].a = true;
    float widestLate = 0;
    const auto newest = [](const Game& game) {
        for (const auto& bullet : game.bullets)
            if (bullet.owner == 0 && bullet.life == Game::kBulletLife - 1) return bullet.direction;
        assert(false && "Expected a newly fired bullet");
        return fragfest::Vec{};
    };
    for (int shot = 0; shot < 18; ++shot) {
        const int ticks = shot == 0 ? 1 : Game::kShotInterval;
        assert(advance(game, pads, ticks) & Game::Shot);
        assert(advance(repeat, pads, ticks) & Game::Shot);
        const auto bullet = newest(game);
        const auto sameShot = newest(repeat);
        assert(bullet.x == sameShot.x && bullet.y == sameShot.y);
        assert(game.fighters[0].aim.x == 1 && game.fighters[0].aim.y == 0);
        assert(game.fighters[0].flash == Game::kRecoilTicks);
        const float angle = std::fabs(std::atan2(bullet.y, bullet.x)) * (180.f / 3.14159265f);
        const float limit = std::fmin(5.f, shot * (5.f / 6));
        assert(angle <= limit + .001f);
        if (shot >= 6) widestLate = std::fmax(widestLate, angle);
    }
    assert(widestLate > 3.5f);
    pads[0].a = false;
    assert(!(advance(game, pads, 15) & Game::Shot));
    assert(!game.fighters[0].flash);
    ++pads[0].aCount;
    assert(advance(game, pads, 1) & Game::Shot);
    assert(newest(game).x == 1 && newest(game).y == 0);
}

void rifleAndRespawn() {
    auto game = fresh();
    PadInput pads[2] = {};
    pads[0].a = true;
    ++pads[0].aCount;
    game.prime(pads);
    assert(!(advance(game, pads, 8) & Game::Shot));
    pads[0].a = false;
    advance(game, pads, 1);
    pads[0].a = true;
    auto& me = game.fighters[0];
    constexpr int burst = (Game::kMagazine - 1) * Game::kShotInterval + 1;
    advance(game, pads, burst - 1);
    assert(me.ammo == 1 && !me.reload);
    assert(advance(game, pads, 1) & Game::Shot);
    assert(!me.ammo && me.reload == Game::kReload);
    assert(!(advance(game, pads, Game::kReload - 1) & Game::Shot));
    const uint32_t resumed = advance(game, pads, 1);
    assert((resumed & (Game::Reloaded | Game::Shot)) == (Game::Reloaded | Game::Shot));
    assert(me.ammo == Game::kMagazine - 1);

    fragfest::Vec firstSpawn;
    bool varied = false;
    for (uint32_t seed = 1; seed <= 12; ++seed) {
        game.begin(arcade::Mode::Host, seed);
        auto& foe = game.fighters[1];
        me.feet = {40, Game::kFloor};
        foe.feet = {88, Game::kFloor};
        me.facing = 1;
        for (int i = 0; i < 36 && !foe.dead; ++i) advance(game, pads, 1);
        assert(game.score[0] == 1 && foe.dead == Game::kRespawn);
        advance(game, pads, Game::kRespawn - 1);
        assert(foe.dead == 1 && game.score[0] == 1);
        assert(advance(game, pads, 1) & Game::Respawned);
        assert(!foe.dead && foe.health == Game::kHealth && foe.ammo == Game::kMagazine && foe.shield);
        assert(std::fabs(foe.feet.x - me.feet.x) >= 165);
        if (seed == 1) firstSpawn = foe.feet;
        else varied |= foe.feet.x != firstSpawn.x || foe.feet.y != firstSpawn.y;
    }
    assert(varied);
}

void lateTradeAndWire() {
    auto trade = fresh();
    PadInput simultaneous[2] = {};
    trade.fighters[0].feet = {40, Game::kFloor};
    trade.fighters[1].feet = {63, Game::kFloor};
    trade.fighters[0].health = trade.fighters[1].health = Game::kDamage;
    ++simultaneous[0].aCount;
    ++simultaneous[1].aCount;
    assert(advance(trade, simultaneous, 3) & Game::Knockout);
    assert(trade.score[0] == 1 && trade.score[1] == 1);
    assert(trade.fighters[0].dead == trade.fighters[1].dead);

    auto game = fresh();
    PadInput pads[2] = {};
    game.fighters[0].feet = {40, Game::kFloor};
    game.fighters[1].feet = {92, Game::kFloor};
    game.fighters[0].health = game.fighters[1].health = 10;
    game.score[0] = game.score[1] = 4;
    game.bullets[0] = {{84, 110}, {1, 0}, 15, 0};
    game.bullets[1] = {{91, 110}, {-1, 0}, 15, 1};
    assert(advance(game, pads, 1) & Game::Knockout);
    assert(game.phase() == MatchPhase::RoundEnd && game.score[0] == 5 && game.score[1] == 4);
    pads[0].a = pads[1].a = true;
    assert(!(advance(game, pads, 8) & Game::Shot));
    assert(game.score[1] == 5 && game.fighters[0].dead);
    assert(advance(game, pads, Game::kSettle - 8) & Game::Finish);
    assert(game.phase() == MatchPhase::MatchEnd && game.winner() == -1);
    assert(game.fighters[0].ammo == Game::kMagazine && game.fighters[1].ammo == Game::kMagazine);
    assert(!advance(game, pads, Game::kRespawn) && game.fighters[0].dead && game.fighters[1].dead);

    game = fresh();
    game.fighters[0].flash = Game::kRecoilTicks;
    game.impact = {{53, 89}, Game::kImpactTicks, true};
    for (int i = 0; i < Game::kMaxBullets; ++i) {
        game.bullets[i] = {{52.25f + i, 88.125f}, {-.8f, -.6f}, uint8_t(i + 1), uint8_t(i % 2)};
    }
    arcade::Writer packet;
    game.encode(packet);
    assert(packet.n == 10 + 2 * 18 + Game::kMaxBullets * 10 && packet.n + 20 <= arcade::kMaxPacket);
    auto client = fresh(arcade::Mode::Client);
    arcade::Reader valid(packet.buf, packet.n);
    assert(client.decode(valid));
    assert(client.impact.body && client.impact.ticks == Game::kImpactTicks);
    assert(client.fighters[0].flash == Game::kRecoilTicks);
    arcade::Writer roundTrip;
    client.encode(roundTrip);
    assert(packet.n == roundTrip.n && std::memcmp(packet.buf, roundTrip.buf, packet.n) == 0);
    for (size_t bytes = 0; bytes < packet.n; ++bytes) {
        arcade::Reader shortPacket(packet.buf, bytes);
        assert(!client.decode(shortPacket));
    }
    packet.buf[packet.n - 1] = 2; // Invalid projectile owner.
    arcade::Reader corrupt(packet.buf, packet.n);
    assert(!client.decode(corrupt));
    arcade::Writer after;
    client.encode(after);
    assert(after.n == roundTrip.n && std::memcmp(after.buf, roundTrip.buf, after.n) == 0);
    assert(!advance(client, pads, 60));
}

}  // namespace

int main() {
    controls();
    platformsAndCover();
    rifleSpread();
    rifleAndRespawn();
    lateTradeAndWire();
    std::puts("FragFest controls, cross-level fire, cover, rifle spread, respawn and snapshots passed");
}
