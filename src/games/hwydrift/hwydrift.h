#pragma once
#include "core/game_iface.h"
#include "games/hwydrift/course.h"

namespace hwy {
constexpr int kProps = 5;
constexpr int kFocusTicks = 60, kCountTicks = 180, kGridTicks = 90+kFocusTicks+kCountTicks;
constexpr uint32_t kFinishTicks = 90;
constexpr float kEngineAcceleration = 84.f, kPoweredDrag = .95f;
constexpr float kDialMaxKmh = 200.f;
constexpr uint8_t kMaxBottles = 2, kBoostTicks = 120;
inline float speedKmh(float speed) { return speed * (150.f*kPoweredDrag/kEngineAcceleration); }
constexpr float kKartScale = 1.25f; // Drawn body size and collision shape share this scale.
struct Body { Vec pos, vel; };
enum class Surface : uint8_t { Rail, Tyre, Crate, Kart };
struct Kart : Body {
    float heading = 0;
    float slip = 0; // chassis yaw relative to the direction of rear-axle traction, radians
    float section = 0;
    int16_t laps = 0;
    bool drift = false, wrongWay = false;
    bool throttle = false, onRail = false;
    Surface hitSurface = Surface::Rail;
    uint8_t hitSpeed = 0;
    uint8_t impact = 0;
    uint8_t bottles = 0, boostTicks = 0;
    float charge = 0; // Fraction of the next drift-earned bottle.
    uint32_t finish = 0;
};
class Race : public arcade::IGame {
public:
    enum Event { Slide = 1, Lap = 2, Hit = 4, Finished = 8 };
    Kart cars[2];
    Body props[kProps]; // Alternating loose tyre and heavier wooden crate.
    Vec burgerPos;
    bool burgerActive = false;
    uint32_t tick = 0;
    uint16_t introTicks = 0;
    bool solo = true;
    bool selecting = true;
    Track track = Track::CopperMill;
    Track choices[2] = {};
    const Course& circuit() const { return course(track); }
    float gridPreviewSeconds() const override { return (kGridTicks-kCountTicks)/60.f; }
    void prime(const PadInput pads[2]) override;
    bool prepareStart(const PadInput pads[2]) override;
    void begin(arcade::Mode mode, uint32_t seed) override;
    uint32_t step(float dt, const PadInput pads[2]) override;
    arcade::MatchPhase phase() const override;
    void encode(arcade::Writer& w) const override;
    bool decode(arcade::Reader& r) override;
    void draw(int local, const arcade::DrawCtx& ctx) override;
    void sfx(uint32_t events) override;
private:
    PadInput previousPads_[2];
    uint32_t seed_ = 0;
    uint8_t tapWindow_[2] = {};
    bool primed_ = false;
    void setGrid();
    void placeBurger();
    void collectBurger();
    void checkBoostInput(int player, const PadInput& pad);
    int localPlayer_ = 0;
    // Local speaker state survives client snapshots and is reset at the starting grid.
    struct MotorAudio {
        uint32_t tick = 0, noise = 1;
        uint8_t lastBoost = 0;
        float motorPhase = 0, tyrePhase = 0, hitPhase = 0, rpmHz = 60;
        float tyre = 0, exhaust = 0, ignition = 0, impact = 0, rumble = 0;
        Surface surface = Surface::Rail;
        void render(uint8_t* out, unsigned count, const Kart& car, float speed);
    } audio_;
    Vec cameraPos_;
    float cameraAngle_ = 0, cameraZoom_ = 1.8f;
    uint32_t cameraMs_ = 0;
    // Rear-wheel contact points of a slide, recorded while drawing; `link` joins a mark to the previous one.
    struct Mark { Vec left, right; uint32_t at; bool link; };
    static constexpr int kMarks = 48;
    Mark marks_[2][kMarks] = {};
    uint8_t markHead_[2] = {};
    uint32_t drawTick_ = 0, lastMark_[2] = {};
};
void drawCard(int x, int y, int w, int h, uint32_t ms);
void drawLobby(uint32_t ms);
}
extern const arcade::GameInfo kHwyDriftInfo;

