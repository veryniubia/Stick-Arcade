#include "games/fragfest/fragfest.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>

void fragfest::Game::draw(int, const arcade::DrawCtx&) {}
void fragfest::Game::sfx(uint32_t) {}

namespace {

using fragfest::Game;
using fragfest::Vec;
using fragfest::Weapon;
using fragfest::weaponAt;
using fragfest::weaponSpec;
using arcade::MatchPhase;
constexpr float kTick = 1.f / 60;

Game fresh(arcade::Mode mode = arcade::Mode::Host) {
    Game game;
    game.begin(mode, 42);
    return game;
}

uint32_t advance(Game& game, const PadInput (&pads)[2], int ticks = 1) {
    uint32_t events = 0;
    for (int i = 0; i < ticks; ++i) events |= game.step(kTick, pads);
    return events;
}

void setTier(Game& game, int player, int score) {
    game.score[player] = static_cast<uint8_t>(score);
    game.fighters[player].ammo = weaponSpec(weaponAt(score)).magazine;
}

void putBullet(Game& game, int slot, int owner, Weapon weapon, Vec pos, Vec aim = {1, 0}) {
    auto& bullet = game.bullets[slot];
    bullet.pos = pos;
    bullet.direction = aim;
    bullet.owner = static_cast<uint8_t>(owner);
    bullet.weapon = weapon;
    bullet.life = weaponSpec(weapon).life;
}

void controls() {
    auto game = fresh();
    auto& me = game.fighters[0];
    assert(me.feet.x < 120 && game.fighters[1].feet.x > 520);
    PadInput pads[2] = {};
    assert(me.aim.x == 1 && me.aim.y == 0 && game.fighters[1].aim.x == -1);

    advance(game, pads);
    assert(me.grounded && me.feet.y == Game::kFloor);
    pads[0].aim = -90;
    advance(game, pads, 4);
    assert(me.feet.x == 51 && std::fabs(me.aim.x) < .001f && me.aim.y < -.99f);
    pads[0].stickX = -85;
    advance(game, pads);
    assert(me.feet.x < 51 && me.facing == -1 && me.aim.y > .99f);
    pads[0].stickX = 0;
    pads[0].aim = 90;
    advance(game, pads);
    assert(me.facing == -1 && me.aim.y < -.99f);
    pads[0].aim = 4;
    advance(game, pads);
    assert(me.aim.x == -1 && me.aim.y == 0);

    pads[0].stickY = -100;
    advance(game, pads);
    assert(me.crouched && me.height() == 12 && me.shoulder().y == Game::kFloor - 6);
    pads[0].stickX = 100;
    advance(game, pads, 8);
    assert(me.crouched && me.facing == 1 && std::fabs(me.velocity.x - Game::kRunSpeed * .7f) < .01f);

    me.feet = {65, Game::kFloor};
    me.velocity = {};
    pads[0].stickX = 0;
    pads[0].stickY = 100;
    assert(advance(game, pads) & Game::Jump);
    assert(!me.crouched && !me.grounded);
    assert(!(advance(game, pads, 60) & Game::Jump));
    assert(me.grounded && me.feet.y == 76);
    pads[0].stickY = 0;
    advance(game, pads);
    pads[0].stickY = 100;
    assert(advance(game, pads) & Game::Jump);

    auto solo = fresh(arcade::Mode::Solo);
    pads[0] = {};
    pads[1].a = true;
    pads[1].aim = -80;
    pads[1].stickX = -100;
    pads[1].stickY = 100;
    assert(!advance(solo, pads, 30));
    assert(solo.fighters[1].feet.x == 589 && solo.fighters[1].ammo == 16);
}

void coverAndHitRegions() {
    auto game = fresh();
    PadInput pads[2] = {};
    auto& me = game.fighters[0];
    auto& foe = game.fighters[1];
    me.feet = {85, Game::kFloor};
    foe.feet = {150, Game::kFloor};
    ++pads[0].aCount;
    assert(advance(game, pads, 12) & Game::SteelHit);
    assert(foe.health == 100 && game.impact.pos.x == 106 && !game.impact.body);
    assert(Game::sightDistance(me, Weapon::Rifle) == 21);

    me.feet = {55, 76};
    foe.feet = {55, Game::kFloor};
    pads[0].aim = 90;
    ++pads[0].aCount;
    assert(advance(game, pads, 12) & Game::BodyHit);
    assert(foe.health == 60 && game.impact.head);
    pads[1].aim = 90;
    ++pads[1].aCount;
    assert(advance(game, pads, 12) & Game::BodyHit);
    assert(me.health == 80 && !game.impact.head);

    me.feet = {262, 72};
    foe.feet = {320, 64};
    pads[0].aim = 0;
    ++pads[0].aCount;
    assert(advance(game, pads, 12) & Game::SteelHit);
    assert(foe.health == 60 && game.impact.pos.x == 272);
    me.feet = {275, Game::kFloor};
    foe.feet = {356, Game::kFloor};
    ++pads[0].aCount;
    assert(advance(game, pads, 12) & Game::SteelHit);
    assert(foe.health == 60 && game.impact.pos.x == 300);

    game = fresh();
    foe.feet = {70, Game::kFloor};
    pads[0] = {};
    pads[1] = {};
    pads[1].stickY = -100;
    putBullet(game, 0, 0, Weapon::Sniper, {62, Game::kFloor - 15.f});
    assert(!(advance(game, pads) & Game::BodyHit));
    assert(foe.crouched && foe.health == 100);
    putBullet(game, 0, 0, Weapon::Sniper, {62, Game::kFloor - 9.f});
    assert(advance(game, pads) & Game::Knockout);
    assert(game.impact.head);
}

void weaponDamage() {
    const Weapon guns[] = {Weapon::Rifle, Weapon::Sniper, Weapon::Shotgun, Weapon::Pistol};
    const int bodyDamage[] = {20, 50, 20, 34};
    bool head = false;
    for (const int height : {9, 15}) {
        for (int gun = 0; gun < 4; ++gun) {
            auto game = fresh();
            const PadInput pads[2] = {};
            game.fighters[1].feet = {50, Game::kFloor};
            putBullet(game, 0, 0, guns[gun], {42, float(Game::kFloor - height)});
            assert(advance(game, pads) & Game::BodyHit);
            assert(game.impact.head == head);
            assert(game.fighters[1].health == 100 - bodyDamage[gun] * (head ? 2 : 1));
        }
        head = true;
    }
    auto game = fresh();
    game.fighters[1].feet = {50, Game::kFloor};
    const PadInput neutral[2] = {};
    for (int i = 0; i < 4; ++i) putBullet(game, i, 0, Weapon::Shotgun, {42, 113});
    assert(advance(game, neutral) & Game::BodyHit);
    assert(game.fighters[1].health == 20);

    game = fresh();
    setTier(game, 0, 2);
    PadInput pads[2] = {};
    pads[0].a = true;
    ++pads[0].aCount;
    assert(advance(game, pads) & Game::Shot);
    assert(game.fighters[0].ammo == 5);
    int count = 0;
    for (const auto& b : game.bullets) if (b.life && b.weapon == Weapon::Shotgun) ++count;
    assert(count == 4);
    assert(!(advance(game, pads, 65) & Game::Shot));
}

void rifleAndReload() {
    auto game = fresh();
    auto crouching = fresh();
    PadInput pads[2] = {};
    PadInput crouchPads[2] = {};
    const auto& spec = weaponSpec(Weapon::Rifle);
    pads[0].a = true;
    ++pads[0].aCount;
    game.prime(pads);
    assert(!(advance(game, pads, 8) & Game::Shot));
    pads[0].a = false;
    advance(game, pads);
    pads[0].a = true;
    float widestLate = 0;
    crouchPads[0].stickY = -100;
    crouchPads[0].a = true;
    for (int shot = 0; shot < 16; ++shot) {
        if (shot) assert(!(advance(game, pads, spec.interval - 1) & Game::Shot));
        assert(advance(game, pads) & Game::Shot);
        const unsigned interval = shot ? spec.interval : 1;
        assert(advance(crouching, crouchPads, interval) & Game::Shot);
        const Game::Bullet* newest = nullptr;
        for (const auto& b : game.bullets)
            if (b.life == spec.life - 1) newest = &b;
        assert(newest);
        if (!shot) assert(newest->direction.x == 1 && newest->direction.y == 0);
        const float angle = std::fabs(std::atan2(newest->direction.y, newest->direction.x)) * (180.f / 3.14159265f);
        const float limit = std::fmin(8.f, shot * (32.f / 22));
        assert(angle <= limit + .001f);
        const Game::Bullet* crouchedShot = nullptr;
        for (const auto& b : crouching.bullets) if (b.life == spec.life - 1) crouchedShot = &b;
        assert(crouchedShot);
        const float crouchedAngle = std::fabs(std::atan2(crouchedShot->direction.y, crouchedShot->direction.x)) * (180.f / 3.14159265f);
        assert(std::fabs(crouchedAngle - angle * .55f) < .001f);
        if (shot >= 6) widestLate = std::fmax(widestLate, angle);
    }
    assert(widestLate > 5.5f && game.fighters[0].reload == spec.reload);
    auto aim = game.fighters[0];
    aim.feet = {64, 64};
    assert(Game::sightDistance(aim, Weapon::Rifle) == 70);
    aim.crouched = true;
    assert(Game::sightDistance(aim, Weapon::Rifle) == 87.5f);
    pads[0].a = false;
    assert(advance(game, pads, spec.reload) & Game::Ready);
    assert(game.fighters[0].ammo == 16);

    ++pads[0].aCount;
    assert(advance(game, pads) & Game::Shot);
    assert(game.fighters[0].ammo == 15);
    pads[0].stickY = 100;  // Press-axis nudge is ignored in favor of the latched neutral sample.
    ++pads[0].jumpCount;
    assert(!(advance(game, pads) & Game::Jump));
    assert(game.fighters[0].reload == spec.reload);
    pads[0].stickY = 0;
    assert(!(advance(game, pads, spec.reload - 1) & Game::Ready));
    assert(advance(game, pads) & Game::Ready);
    assert(game.fighters[0].ammo == 16);
}

void progressionAndSettlement() {
    auto game = fresh();
    PadInput pads[2] = {};
    const Weapon guns[] = {Weapon::Rifle, Weapon::Sniper, Weapon::Shotgun, Weapon::Pistol};
    for (int point = 0; point < 4; ++point) {
        auto& foe = game.fighters[1];
        foe = Game::Fighter{};
        foe.feet = {75, Game::kFloor};
        foe.health = 20;
        game.fighters[0].reload = 15;
        putBullet(game, 0, 0, guns[point], {68, 111});
        assert(advance(game, pads) & Game::Knockout);
        assert(game.score[0] == point + 1 && foe.dead == Game::kRespawn);
        assert(game.fighters[0].ammo == weaponSpec(weaponAt(point + 1)).magazine && !game.fighters[0].reload);
        advance(game, pads, Game::kRespawn - 1);
        assert(foe.dead == 1);
        assert(advance(game, pads) & Game::Ready);
        assert(foe.health == 100 && foe.ammo == 16 && foe.shield);
    }

    game.fighters[0].feet = {30, Game::kFloor};
    game.fighters[1].feet = {72, Game::kFloor};
    game.fighters[1].health = 20;
    game.fighters[1].shield = 0;
    putBullet(game, 0, 0, Weapon::Pistol, {65, 111});
    assert(advance(game, pads) & Game::Knockout);
    assert(game.score[0] == 4 && game.phase() == MatchPhase::Playing);

    game = fresh();
    setTier(game, 0, 4);
    setTier(game, 1, 4);
    game.fighters[0].feet = {40, Game::kFloor};
    game.fighters[1].feet = {58, Game::kFloor};
    ++pads[0].aCount;
    ++pads[1].aCount;
    assert(advance(game, pads) & Game::Knockout);
    assert(game.score[0] == 5 && game.score[1] == 5);
    assert(game.phase() == MatchPhase::RoundEnd);
    assert(advance(game, pads, Game::kSettle) & Game::Finish);
    assert(game.phase() == MatchPhase::MatchEnd && game.winner() == -1);

    game = fresh();
    pads[0] = {};
    pads[1] = {};
    setTier(game, 1, 2);
    game.fighters[1].feet = {75, Game::kFloor};
    game.fighters[1].health = 20;
    putBullet(game, 0, 0, Weapon::Rifle, {68, 111});
    assert(advance(game, pads) & Game::Knockout);
    advance(game, pads, Game::kRespawn);
    assert(game.score[1] == 2 && game.fighters[1].ammo == 6);
}

void bombsAndPickups() {
    auto game = fresh();
    auto& me = game.fighters[0];
    auto& foe = game.fighters[1];
    PadInput pads[2] = {};
    assert(me.burgers == 1 && foe.burgers == 1);
    pads[0].b = true;
    ++pads[0].bCount;
    game.prime(pads); // The lobby's B press belongs to the lobby.
    advance(game, pads);
    pads[0].b = false;
    advance(game, pads);
    assert(!game.bombs[0].ticks && me.burgers == 1);
    pads[0].b = true;
    ++pads[0].bCount;
    ++pads[0].aCount;
    assert(!(advance(game, pads) & Game::Shot));
    assert(me.holdingBurger && me.burgers == 1 && !game.bombs[0].ticks);
    pads[0].aim = -90;
    pads[0].b = false;
    advance(game, pads);
    assert(!me.holdingBurger && !me.burgers && game.bombs[0].ticks == Game::kBombFuse + Game::kBlastTicks - 1);
    assert(game.bombs[0].pos.y < me.shoulder().y);
    advance(game, pads, 24);
    assert(game.bombs[0].pos.y < 76 - 3); // From under the grate into the space above it.

    game = fresh();
    pads[0] = {};
    auto& bomb = game.bombs[0];
    bomb.pos = {55, 55};
    bomb.velocity = {0, 80};
    bomb.ticks = Game::kBombFuse + Game::kBlastTicks;
    advance(game, pads, 30);
    assert(bomb.grounded && bomb.pos.y == 73); // The same grate catches a descending burger.

    game = fresh();
    me.feet = {40, Game::kFloor};
    foe.feet = {69, Game::kFloor};
    bomb.pos = {44, 110};
    bomb.ticks = Game::kBlastTicks + 1;
    assert(advance(game, pads) & Game::Explosion);
    assert(me.health == 50 && foe.health == 50);
    advance(game, pads, Game::kBlastTicks);
    assert(me.health == 50 && foe.health == 50); // The animation never reapplies damage.

    game = fresh();
    foe.feet = {138, Game::kFloor};
    bomb.pos = {101, 110};
    bomb.ticks = Game::kBlastTicks + 1;
    assert(advance(game, pads) & Game::Explosion);
    assert(foe.health == 100); // The solid crate between the blast and fighter shields them.
    foe.feet = {70, Game::kFloor};
    foe.health = 50;
    bomb.pos = {53, 110};
    bomb.ticks = Game::kBlastTicks + 1;
    setTier(game, 0, 3);
    assert(advance(game, pads) & Game::Knockout);
    assert(game.score[0] == 4);
    foe = Game::Fighter{};
    foe.feet = {70, Game::kFloor};
    foe.health = 50;
    foe.burgers = 4;
    bomb.ticks = Game::kBlastTicks + 1;
    assert(advance(game, pads) & Game::Knockout);
    assert(game.score[0] == 4); // The final point still requires a knife.
    assert(foe.burgers == 0);
    advance(game, pads, Game::kRespawn);
    assert(foe.burgers == 1);

    game = fresh();
    me.feet = {8, Game::kFloor};
    foe.feet = {Game::kWidth - 8, Game::kFloor};
    const auto total = [](const uint32_t (&counts)[Game::kPickupPoints]) {
        unsigned sum = 0;
        for (unsigned count : counts) sum += count;
        return sum;
    };
    advance(game, pads, Game::kMedkitPeriod - 1);
    assert(!total(game.medkitsAt) && !total(game.burgersAt));
    const float before = game.medkitPosition(0).y;
    advance(game, pads, 1);
    assert(total(game.medkitsAt) == 1 && !total(game.burgersAt));
    assert(game.medkitPosition(0).y != before);
    advance(game, pads, Game::kMedkitPeriod);
    assert(total(game.medkitsAt) == 2 && total(game.burgersAt) == 1);
    advance(game, pads, Game::kBurgerPeriod * Game::kPickupPoints);
    assert(total(game.burgersAt) == Game::kPickupPoints + 1);
    assert(total(game.medkitsAt) == 2 * (Game::kPickupPoints + 1));
    game.burgersAt[0] = 90;
    me.feet = {Game::burgerPoints[0].x, Game::kFloor};
    advance(game, pads, 90);
    assert(me.burgers == 91 && game.burgersAt[0] == 0);
    game.medkitsAt[0] = 3;
    const Vec med = game.medkitPosition(0);
    me.feet = {med.x, med.y + me.height() * .5f};
    me.health = 47;
    assert(advance(game, pads) & Game::Ready);
    assert(me.health == 87 && game.medkitsAt[0] == 2);
    advance(game, pads, 2);
    assert(me.health == 100 && game.medkitsAt[0] == 1);
}

void snapshots() {
    auto game = fresh();
    game.fighters[0].crouched = true;
    game.fighters[0].reload = 22;
    game.fighters[0].ammo = 8;
    game.fighters[0].burgers = 300000;
    game.fighters[0].holdingBurger = true;
    game.fighters[1].flash = Game::kRecoilTicks;
    game.impact = {{53, 89}, Game::kImpactTicks, true, true};
    setTier(game, 1, 1);
    for (int i = 0; i < Game::kMaxBullets; ++i)
        putBullet(game, i, i % 2, static_cast<Weapon>(i % 4), {52.25f + i, 88.125f}, {-.8f, -.6f});
    for (int i = 0; i < Game::kMaxBombs; ++i) {
        game.bombs[i].pos = {29.f + i, 60};
        game.bombs[i].owner = static_cast<uint8_t>(i % 2);
        game.bombs[i].ticks = static_cast<uint8_t>(Game::kBombFuse + Game::kBlastTicks - i);
    }
    game.burgersAt[5] = 0x10203040;
    game.medkitsAt[7] = 32769;

    arcade::Writer packet;
    game.encode(packet);
    assert(packet.n == 225 && packet.n + 20 <= arcade::kMaxPacket);
    auto client = fresh(arcade::Mode::Client);
    arcade::Reader valid(packet.buf, packet.n);
    assert(client.decode(valid));
    assert(client.impact.head && client.fighters[0].crouched && client.fighters[0].reload == 22);
    assert(client.bullets[2].weapon == Weapon::Shotgun && client.fighters[1].ammo == 5);
    assert(client.fighters[0].holdingBurger && client.fighters[0].burgers == 300000);
    assert(client.burgersAt[5] == 0x10203040 && client.medkitsAt[7] == 32769);
    assert(client.bombs[5].ticks == game.bombs[5].ticks);
    arcade::Writer roundTrip;
    client.encode(roundTrip);
    assert(packet.n == roundTrip.n && std::memcmp(packet.buf, roundTrip.buf, packet.n) == 0);
    for (size_t bytes = 0; bytes < packet.n; ++bytes) {
        arcade::Reader shortPacket(packet.buf, bytes);
        assert(!client.decode(shortPacket));
    }
    packet.buf[10 + 2 * 22 + 2] = 0xff; // Invalid packed projectile type.
    arcade::Reader corrupt(packet.buf, packet.n);
    assert(!client.decode(corrupt));
    arcade::Writer after;
    client.encode(after);
    assert(after.n == roundTrip.n && std::memcmp(after.buf, roundTrip.buf, after.n) == 0);
}

}  // namespace

int main() {
    controls();
    coverAndHitRegions();
    weaponDamage();
    rifleAndReload();
    progressionAndSettlement();
    bombsAndPickups();
    snapshots();
    std::puts("FragFest arms race, controls, aiming, hit regions, cover, weapons, reloads and snapshots passed");
}
