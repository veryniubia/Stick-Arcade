#include "games/snowduel/snowduel.h"

#include <algorithm>
#include <cassert>
#include <cstdio>

void SnowDuelGame::draw(int, const arcade::DrawCtx&) {}
void SnowDuelGame::sfx(uint32_t) {}

namespace {
using Game = SnowDuelGame;
using arcade::MatchPhase;
constexpr float tick = 1.f / 60;

Game fresh() {
    Game game;
    game.begin(arcade::Mode::Host, 42);
    return game;
}

void drivingAndSnow() {
    auto game = fresh();
    PadInput pads[2];
    auto& player = game.players[0];
    pads[0].a = true;
    for (int i = 0; i < 9; ++i) game.step(tick, pads);
    const float first = player.packed;
    for (int i = 0; i < 9; ++i) game.step(tick, pads);
    assert(first > 0 && player.packed > first);
    const auto track = std::max_element(game.snow, game.snow + sizeof(game.snow)) - game.snow;
    assert(game.snow[track] == 240);
    pads[0].a = false;
    pads[0].aim = 34;
    const float heading = player.angle;
    const float packed = player.packed;
    const auto pivot = Game::heldCenter(player);
    game.step(tick, pads);
    assert(player.angle > heading && (Game::heldCenter(player) - pivot).length() < .001f);
    pads[0].aim = 0;
    const int remaining = game.snow[track];
    for (int i = 1; i < remaining; ++i) game.step(tick, pads);
    assert(player.packed == packed && game.snow[track] == 1);
    game.step(tick, pads);
    assert(game.snow[track] == 0);

    pads[0].a = true;
    pads[0].aim = 34;
    const auto before = player.pos;
    const auto pushHeading = player.angle;
    game.step(tick, pads);
    assert(player.angle > pushHeading && player.angle - pushHeading < .08f);
    assert((player.pos - before).length() > 0);

    player.pos = {-23, 0};
    player.angle = 0;
    player.packed = 235;
    const auto stopped = player.pos;
    game.step(tick, pads);
    assert((player.pos - stopped).length() > 0 && player.packed == 235 && player.angle > 0);
    ++pads[0].bCount;
    assert(game.step(tick, pads) & Game::Launch);
    assert(game.shots[0].radius > 15);
}

void neutralAndImpactStrength() {
    auto game = fresh();
    PadInput pads[2];
    auto& player = game.players[0];
    player.packed = 56;
    const auto position = player.pos;
    const float initialAngle = player.angle;
    for (int i = 0; i < 360; ++i) {
        pads[0].aim = i % 2 ? 2.9f : -2.9f;
        game.step(tick, pads);
    }
    assert(player.angle == initialAngle && (player.pos-position).length() == 0);
    pads[0].aim = -3.1f;
    game.step(tick, pads);
    assert(player.angle < initialAngle);
    pads[0].aim = -2.5f;
    game.step(tick, pads);
    assert(player.steer < 0);
    const float heading = player.angle;
    pads[0].aim = -2.f;
    for (int i = 0; i < 120; ++i) game.step(tick, pads);
    assert(player.angle == heading && player.steer == 0);
    assert(Game::launchVelocity(player).length() > 145);
    pads[0].a = true;
    pads[0].aim = 3.9f;
    game.step(tick, pads);
    assert(player.steer == 0);
    pads[0].aim = 4.1f;
    game.step(tick, pads);
    assert(player.steer > 0);
    pads[0].aim = 3.5f;
    game.step(tick, pads);
    assert(player.steer > 0);
    pads[0].aim = 3.f;
    game.step(tick, pads);
    assert(player.steer == 0);
    pads[0].aim = 18.f;
    game.step(tick, pads);
    assert(player.steer == 1);
    // A moving held ball and a released shot each shove a stationary opponent.
    pads[0].aim = 0;
    pads[0].a = true;
    player.angle = 0;
    game.players[1].pos = Game::heldCenter(player) + Game::Vec{Game::radius(player) + 3.9f,0};
    assert(game.step(tick,pads) & Game::Impact);
    assert(game.players[1].drift.x > 45);
    game = fresh();
    auto& target = game.players[1];
    game.shots[0] = {target.pos - Game::Vec{14,0}, {180,0}, 9, 0};
    assert(game.step(tick,pads) & Game::Impact);
    assert(target.drift.x > 76 && game.shots[0].radius == 0);
    for (int heavy = 0; heavy < 2; ++heavy) {
        game = fresh();
        pads[0] = PadInput();
        auto& defender = game.players[0];
        defender.packed = 72;
        const float r = heavy ? 13.f : 5.f;
        game.shots[0] = {Game::heldCenter(defender) + Game::Vec{Game::radius(defender)+r,0},
                         {heavy ? -180.f : -80.f,0},r,0};
        const auto hit = game.step(tick,pads);
        assert((hit & Game::Impact) && bool(hit & Game::HeavyImpact) == bool(heavy));
        assert(defender.packed == 0 && game.shots[0].radius == 0);
        assert(defender.brace == (heavy ? 14 : 8));
        arcade::Writer snapshot;
        game.encode(snapshot);
        assert(snapshot.n <= arcade::kMaxPacket - 20);
        auto client = fresh();
        arcade::Reader reader(snapshot.buf,snapshot.n);
        assert(client.decode(reader) && client.players[0].brace == defender.brace);
    }
}

void chargingAndHitboxes() {
    float travel[2]{};
    for (int body=0; body<2; ++body) {
        auto game = fresh();
        PadInput pads[2]{};
        auto& p = game.players[0];
        p.pos = {0,0}; p.angle = 0; p.packed = 70;
        pads[0].b = pads[0].a = true;
        for (int i=1;i<=123;++i) {
            auto events = game.step(tick,pads);
            assert(bool(events & Game::Charged) == (i == 48));
            assert(p.charge == std::min(i,48) && p.pos.x == 0 && p.packed == 70);
        }
        auto target = body ? p.pos : Game::heldCenter(p);
        game.shots[0] = {target+Game::Vec{0,-8},{0,180},6,0};
        game.step(tick,pads);
        assert(!p.packed && !p.charge && !game.shots[0].radius);
        pads[0].a = false;
        for(int i=0;i<180;++i) game.step(tick,pads);
        travel[body] = p.pos.y;
    }
    assert(fabsf(travel[0]-travel[1]) < .001f && travel[0]>10);
    auto game = fresh();
    PadInput pads[2]{};
    auto& p=game.players[0]; p.packed=235;
    pads[0].b=true;
    for(int i=0;i<120;++i) game.step(tick,pads);
    assert(fabsf(Game::launchVelocity(p).length()-165)<.01f);
    pads[0].b=false;
    assert(game.step(tick,pads)&Game::Launch);
    assert(game.shots[0].charge==48 && !p.charge);
}

void cliffRecovery() {
    auto game = fresh();
    auto& p = game.players[0];
    p.pos = {86, 0};
    p.angle = 0;
    p.packed = 100;
    PadInput pads[2];
    pads[0].a = true;
    game.step(tick, pads);
    assert(!p.out && p.packed == 0 && p.brake > 0);
    const auto stopped = p.pos;
    pads[0].aim = -28;
    game.step(tick, pads);
    assert((p.pos-stopped).length() == 0 && p.angle < 0);
    p.pos = {99.9f, 0};
    p.drift = {60,0};
    assert(game.step(tick,pads) & Game::Fall);
}

void collisions() {
    PadInput pads[2];
    auto game = fresh();
    game.shots[0] = {{-6, 0}, {80, 0}, 5, 0};
    game.shots[1] = {{6, 0}, {-80, 0}, 5, 0};
    assert(game.step(tick, pads) & Game::Impact);
    assert(game.shots[0].velocity.x < 0 && game.shots[1].velocity.x > 0);
    game.players[0].pos = {-21, 0};
    for (int i = 0; i < 30; ++i) game.step(tick, pads);
    assert(game.players[0].pos.x < -22);

    game = fresh();
    game.shots[0] = {{-8, 3}, {76, 0}, 4, 0};
    game.shots[1] = {{5, 0}, {-45, 0}, 9, 0};
    assert(game.step(tick, pads) & Game::Impact);
    assert(game.shots[0].velocity.y > 5 && game.shots[1].velocity.y < 0);
    assert(game.shots[1].velocity.x < 0);
}

void shapeSpeedAndSnowPages() {
    auto game = fresh();
    assert(game.onRink({99, 0}) && !game.onRink({101, 0}));
    assert(game.onRink({0, 56}) && !game.onRink({0, 58}));
    PadInput pads[2];
    game.players[0].packed = 3;
    game.players[1].packed = 210;
    ++pads[0].bCount;
    ++pads[1].bCount;
    assert(game.step(tick, pads) & Game::Launch);
    const float ratio = game.shots[1].velocity.length() / game.shots[0].velocity.length();
    assert(ratio > .60f && ratio < .74f);

    auto client = fresh();
    const int tracked = sizeof(game.snow) - 1;
    game.snow[tracked] = 240;
    for (unsigned i = 0; i < sizeof(game.snow) / 256; ++i) {
        arcade::Writer state;
        game.encode(state);
        arcade::Reader reader(state.buf, state.n);
        assert(client.decode(reader));
    }
    assert(client.snow[tracked] == 240);
    game.players[1].pos.x = 101;
    for (int i = 0; i < 72; ++i) game.step(tick, pads);
    arcade::Writer state;
    game.encode(state);
    arcade::Reader reader(state.buf, state.n);
    assert(client.decode(reader));
    assert(client.snow[tracked] == 0 && client.score[0] == 1);
}

void shrinkingRink() {
    auto game = fresh();
    PadInput pads[2]{};
    for (auto& player : game.players) {
        const Game::Vec aim{cosf(player.angle), sinf(player.angle)};
        assert((player.pos + aim * player.pos.length()).length() < .001f);
    }
    auto& p = game.players[0];
    p.pos = {87, 0};
    p.angle = 0;
    p.packed = 3;
    for (int i = 1; i < Game::kDropTicks; ++i) game.step(tick,pads);
    assert(game.rinkScale() == 1 && p.packed > 0);
    assert(game.step(tick,pads) & Game::BallDrop);
    assert(!p.out && !game.onRink({96,0}) && game.onRink({94,0}));
    arcade::Writer w;
    game.encode(w);
    auto client = fresh();
    arcade::Reader r(w.buf,w.n);
    assert(client.decode(r) && client.rinkScale() == game.rinkScale());
    p.pos = {93,0};
    for (int i = 1; i < Game::kDropTicks; ++i) game.step(tick,pads);
    assert(game.step(tick,pads) & Game::Fall);
    for (int i = 0; i < 72; ++i) game.step(tick,pads);
    assert(game.score[1] == 1 && game.rinkScale() == 1);
}

void settlementAndWire() {
    auto game = fresh();
    PadInput pads[2];
    game.score[0] = game.score[1] = 4;
    game.players[1].pos.x = 101;
    game.step(tick, pads);
    assert(game.phase() == MatchPhase::RoundEnd && game.score[0] == 4 && game.winner < 0);
    for (int i = 0; i < 20; ++i) game.step(tick, pads);
    game.players[0].pos.x = -101;
    game.step(tick, pads);
    arcade::Writer writer;
    game.encode(writer);
    assert(writer.n <= arcade::kMaxPacket - 20);
    auto client = fresh();
    arcade::Reader truncated(writer.buf, writer.n - 1);
    assert(!client.decode(truncated) && client.phase() == MatchPhase::Playing);
    arcade::Reader reader(writer.buf, writer.n);
    assert(client.decode(reader) && client.phase() == MatchPhase::RoundEnd);
    assert(client.players[0].out && client.players[1].out && client.score[0] == 4);
    for (int i = 0; i < 70; ++i) game.step(tick, pads);
    assert(game.phase() == MatchPhase::MatchEnd && game.winner == -1 && game.score[0] == 5 && game.score[1] == 5);
    arcade::Writer final;
    game.encode(final);
    arcade::Reader result(final.buf, final.n);
    assert(client.decode(result) && client.phase() == MatchPhase::MatchEnd && client.winner == -1);
    game.step(tick, pads);
    assert(game.phase() == MatchPhase::MatchEnd);
    game.begin(arcade::Mode::Solo, 42);
    game.score[0] = 4;
    game.players[1].pos.x = 101;
    game.step(tick, pads);
    assert(game.phase() == MatchPhase::RoundEnd);
    for (int i = 0; i < 70; ++i) game.step(tick, pads);
    assert(game.phase() == MatchPhase::MatchEnd && game.winner == 0 && game.score[0] == 5);
}
}

int main() {
    drivingAndSnow();
    neutralAndImpactStrength();
    chargingAndHitboxes();
    cliffRecovery();
    collisions();
    shapeSpeedAndSnowPages();
    shrinkingRink();
    settlementAndWire();
    puts("PASS SnowDuel driving, snow, rebounds, settlement and wire state");
}
