#pragma once

#include "core/game_iface.h"

class SnowDuelGame final : public arcade::IGame {
public:
    static constexpr float kRinkX = 100, kRinkY = 57, kPlayerRadius = 4, kCell = 3.25f;
    static constexpr int kSnowWidth = 64, kSnowHeight = 40, kShots = 8;
    static constexpr int kChargeTicks = 48; // 0.8 seconds at 60 Hz
    enum Event : uint8_t { Launch = 1, Impact = 2, Fall = 4, Round = 8, Finish = 16, HeavyImpact = 32, Charged = 64, BallDrop = 128 };

    struct Vec {
        float x, y;
        Vec(float x = 0, float y = 0) : x(x), y(y) {}
        Vec operator+(Vec b) const { return {x + b.x, y + b.y}; }
        Vec operator-(Vec b) const { return {x - b.x, y - b.y}; }
        Vec operator*(float n) const { return {x * n, y * n}; }
        float dot(Vec b) const { return x * b.x + y * b.y; }
        float length() const { return hypotf(x, y); }
    };
    struct Player {
        Vec pos, drift, velocity;
        float angle = 0, packed = 0, fall = 0;
        bool out = false, walking = false;
        float steer = 0;
        uint8_t charge = 0;
        uint8_t brake = 0, release = 0, brace = 0;
    };
    struct Ball {
        Vec pos, velocity;
        float radius = 0;
        float fall = 0;
        uint8_t charge = 0;
        int immuneOwner = -1; // Ignore the shooter only until the ball clears them.
        Ball() = default;
        Ball(Vec pos, Vec velocity, float radius, float fall)
            : pos(pos), velocity(velocity), radius(radius), fall(fall) {}
    };

    Player players[2];
    Ball shots[kShots];
    uint8_t snow[kSnowWidth * kSnowHeight] = {};
    uint16_t score[2] = {};
    int winner = -1;
    uint32_t seed = 0;

    static constexpr int kDropTicks = 600, kRings = 20;
    float rinkScale() const { return float(kRings - roundTicks_ / kDropTicks) / kRings; }
    bool onRink(Vec) const;
    static float radius(const Player& player);
    static Vec launchVelocity(const Player& player);
    static Vec heldCenter(const Player& player);
    void begin(arcade::Mode, uint32_t) override;
    void prime(const PadInput[2]) override;
    uint32_t step(float, const PadInput[2]) override;
    arcade::MatchPhase phase() const override { return phase_; }
    bool idle(int) const override { return phase_ == arcade::MatchPhase::MatchEnd; }
    void encode(arcade::Writer&) const override;
    bool decode(arcade::Reader&) override;
    void draw(int, const arcade::DrawCtx&) override;
    void sfx(uint32_t) override;

#ifdef DEBUG_REMOTE
    bool debugKey(char) override;
#endif

private:
    arcade::MatchPhase phase_ = arcade::MatchPhase::Playing;
    uint8_t lastB_[2] = {};
    bool heldB_[2] = {};
    bool swapped_ = false;
    float settle_ = 0;
    bool solo_ = false;
    Vec impactPos;
    uint8_t impactTime = 0, sprayAngle = 0;
    bool heavyImpact = false, shattered = false;
    uint8_t round_ = 0;
    uint16_t roundTicks_ = 0;
    mutable uint8_t snowPage_ = 0;

    float sweepSnow(Vec from, Vec to, float radius);

    void resetRound();
    bool launch(Player&);
    void drive(Player&, const PadInput&, float);
    uint32_t collide();
};

extern const arcade::GameInfo kSnowDuelInfo;

namespace snowduel_view {
void drawCard(int, int, int, int, uint32_t);
void drawLobby(uint32_t);
}
