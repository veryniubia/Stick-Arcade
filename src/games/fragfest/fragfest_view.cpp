#include "games/fragfest/fragfest.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/display.h"
#include "core/platform.h"
#include "core/sound.h"
#include "ui/gfx.h"

namespace {

using fragfest::Game;
using fragfest::Surface;
using fragfest::Vec;
using fragfest::Weapon;
using fragfest::weaponAt;
using fragfest::weaponSpec;
using platform::rgb;

constexpr int kW = platform::kScreenW, kH = platform::kScreenH;
constexpr int kTopHud = 16, kBottomHud = 123;
constexpr uint16_t kInk = rgb(16, 18, 23), kWarmWhite = rgb(255, 238, 198);
constexpr uint16_t kMetal = rgb(94, 107, 116), kMetalLight = rgb(176, 181, 178);
constexpr uint16_t kGold = rgb(255, 190, 71), kRust = rgb(119, 61, 40);
constexpr uint16_t kTeam[] = {rgb(63, 231, 223), rgb(255, 104, 111)};
constexpr uint16_t kShade[] = {rgb(24, 121, 139), rgb(158, 45, 72)};
constexpr uint16_t kPale[] = {rgb(194, 255, 240), rgb(255, 205, 164)};

int pixel(float v) { return static_cast<int>(std::lround(v)); }

struct Camera {
    float left, scale, yOffset;
    int x(float world) const { return pixel((world - left) * scale); }
    int y(float world) const { return pixel(yOffset + world * scale); }
};

// Scale the pixel parts of a soldier around the feet. HUD and map decoration stay screen-sized.
struct SoldierCanvas {
    int x, y;
    float scale;
    int sx(int at) const { return x + pixel((at - x) * scale); }
    int sy(int at) const { return y + pixel((at - y) * scale); }
    void fillRect(int left, int top, int width, int height, uint16_t color) const {
        if (width <= 0 || height <= 0) return;
        const int x0 = sx(left), y0 = sy(top);
        display::canvas().fillRect(x0, y0, std::max(1, sx(left + width) - x0), std::max(1, sy(top + height) - y0), color);
    }
    void drawPixel(int x, int y, uint16_t color) const { display::canvas().drawPixel(sx(x), sy(y), color); }
    void drawLine(int x0, int y0, int x1, int y1, uint16_t color) const {
        display::canvas().drawLine(sx(x0), sy(y0), sx(x1), sy(y1), color);
    }
    void drawFastHLine(int x, int y, int width, uint16_t color) const { fillRect(x, y, width, 1, color); }
    void drawFastVLine(int x, int y, int height, uint16_t color) const { fillRect(x, y, 1, height, color); }
};

void rivet(int x, int y, uint16_t highlight = kMetalLight) {
    auto& c = display::canvas();
    c.fillRect(x, y, 2, 2, kInk);
    c.drawPixel(x, y, highlight);
}

void backdrop(int x, int y, int w, int h, int camera, uint32_t ms) {
    auto& c = display::canvas();
    const int floor = y + h * 9 / 10;
    c.fillRect(x, y, w, h, rgb(38, 37, 46));
    c.fillRect(x, y + h / 2, w, h - h / 2, rgb(49, 43, 45));
    c.fillRect(x, y + (h * 3) / 4, w, h / 4 + 1, rgb(40, 36, 42));

    // Tall furnace windows sit behind the cooler foreground steel.
    for (int wx = x - (camera / 4) % 101 - 22; wx < x + w; wx += 101) {
        const int wy = y + h / 5;
        const int wh = h * 11 / 25;
        c.fillRect(wx, wy + 4, 56, wh, rgb(30, 29, 36));
        c.fillRect(wx + 4, wy, 48, wh + 6, rgb(30, 29, 36));
        c.fillRect(wx + 6, wy + 3, 44, wh, rgb(96, 51, 42));
        c.fillRect(wx + 6, wy + wh / 2, 44, wh / 2 + 3, rgb(133, 67, 42));
        c.fillRect(wx + 7, wy + 3 * wh / 4, 42, wh / 4, rgb(181, 93, 46));
        for (int bar = 15; bar < 50; bar += 13) c.fillRect(wx + bar, wy + 3, 2, wh, rgb(62, 40, 41));
        c.fillRect(wx + 4, wy + wh / 2 - 2, 48, 2, rgb(62, 40, 41));
        c.drawFastHLine(wx - 2, wy + wh + 5, 60, rgb(69, 50, 46));
        // Blocky machinery silhouettes along the window base.
        c.fillRect(wx + 8, floor - h / 4, 16, h / 4, rgb(34, 32, 37));
        c.fillRect(wx + 11, floor - h / 4 - 5, 3, 8, rgb(34, 32, 37));
        c.fillRect(wx + 36, floor - h / 6, 29, h / 6, rgb(34, 32, 37));
    }

    for (int bx = x - (camera / 2) % 88 - 10; bx < x + w; bx += 88) {
        c.fillRect(bx, y, 7, floor - y, rgb(30, 31, 38));
        c.drawFastVLine(bx + 1, y, floor - y, rgb(59, 51, 51));
        c.drawLine(bx + 7, y + h / 4, bx + 33, y + 4, rgb(49, 44, 48));
        c.drawLine(bx + 7, y + h / 4 - 1, bx + 33, y + 3, rgb(49, 44, 48));
        for (int j = 1; j < 4; ++j) c.fillRect(bx + 2, y + h * j / 5, 2, 2, rgb(86, 64, 54));
    }
    c.fillRect(x, y + h / 9, w, 4, rgb(29, 30, 36));
    c.drawFastHLine(x, y + h / 9, w, rgb(65, 56, 56));
    c.drawFastHLine(x, floor - 10, w, rgb(68, 48, 44));
    for (int i = 0; i < 6; ++i) {
        const int age = (ms / 58 + i * 29) % 97;
        const int px = x + (i * 63 + age * 2 + w - (camera / 3) % w) % w;
        const int py = floor - age * h / 125;
        if (age < 74) c.drawPixel(px, py, age < 22 ? rgb(177, 100, 49) : rgb(113, 65, 47));
    }
}

void ground(int x, int y, int w, int h, int camera) {
    auto& c = display::canvas();
    c.fillRect(x, y, w, h, kInk);
    c.drawFastHLine(x, y, w, kMetalLight);
    c.drawFastHLine(x, y + 1, w, kMetal);
    c.drawFastHLine(x, y + 4, w, rgb(52, 57, 63));
    for (int bx = x - camera % 34; bx < x + w - 1; bx += 34) {
        if (bx >= x) rivet(bx + 2, y + 3);
    }
}

void structure(int x, int y, int w, int h, Surface kind) {
    auto& c = display::canvas();
    if (kind == Surface::Catwalk) {
        c.drawFastHLine(x, y, w, kMetalLight);
        c.drawFastHLine(x, y + h - 1, w, kMetal);
        for (int at = 1; at < w - 4; at += 7) {
            c.drawLine(x + at, y + h - 2, x + at + 3, y + 1, kMetal);
        }
        return;
    }
    c.fillRect(x, y, w, h, kInk);
    const bool press = kind == Surface::Press;
    const uint16_t panel = press ? rgb(111, 73, 46) : rgb(84, 83, 76);
    c.fillRect(x + 2, y + 2, w - 4, h - 4, panel);
    c.drawFastHLine(x + 1, y, w - 2, press ? kGold : kMetalLight);
    c.drawFastHLine(x + 2, y + 1, w - 4, press ? kRust : kMetal);
    c.drawFastVLine(x + 2, y + 3, h - 5, kMetal);
    c.drawFastVLine(x + w - 3, y + 3, h - 5, rgb(60, 48, 44));
    c.drawRect(x + 5, y + 5, w - 10, h - 10, kInk);
    if (press) {
        for (int column = x + 6; column < x + w - 7; column += 6) {
            c.drawLine(column, y + h - 7, column + 4, y + 6, rgb(193, 119, 53));
        }
    } else {
        c.drawLine(x + 6, y + h - 7, x + w - 7, y + 6, kMetal);
        c.drawLine(x + 7, y + h - 7, x + w - 7, y + 7, rgb(113, 113, 99));
    }
    rivet(x + 3, y + h - 5);
    rivet(x + w - 5, y + 3);
}

void muzzleFlash(int x, int y, bool large) {
    auto& c = display::canvas();
    const int reach = large ? 4 : 2;
    c.drawFastHLine(x - reach, y, reach * 2 + 1, kGold);
    c.drawFastVLine(x, y - reach + 1, reach * 2 - 1, kGold);
    c.fillRect(x - 1, y - 1, 3, 3, kWarmWhite);
}

void bombView(const Camera& camera, const Game::Bomb& bomb) {
    auto& c = display::canvas();
    const int x = camera.x(bomb.pos.x), y = camera.y(bomb.pos.y);
    if (bomb.ticks > Game::kBlastTicks) {
        if (x < -6 || x > kW + 6) return;
        ui::drawBurger(x, y);
        c.drawPixel(x + 3, y - 6, (bomb.ticks / 4) % 2 ? kWarmWhite : kGold);
        return;
    }
    const int age = Game::kBlastTicks - bomb.ticks;
    const int radius = std::max(2, pixel(Game::kBlastRadius * camera.scale * std::min(1.f, (age + 2) / 8.f)));
    if (x < -radius || x > kW + radius || y < kTopHud - radius || y > kBottomHud + radius) return;
    if (age < 13) {
        c.fillCircle(x, y, radius, rgb(214, 56, 30));
        c.fillCircle(x, y, radius * 4 / 5, rgb(255, 136, 40));
        c.fillCircle(x, y, radius / 2, rgb(255, 210, 80));
        c.fillCircle(x, y, radius / 5, kWarmWhite);
    } else {
        c.drawCircle(x, y, radius, rgb(190, 77, 36));
    }
    for (int i = 0; i < 8; ++i) {
        const float angle = i * .785398f + age * .07f;
        c.fillRect(x + pixel(radius * std::cos(angle)), y + pixel(radius * std::sin(angle)),
                   2, 2, i % 2 ? kGold : kWarmWhite);
    }
}

void pickups(const Camera& camera, const Game& game) {
    auto& c = display::canvas();
    constexpr uint16_t green = rgb(104, 255, 117), pale = rgb(206, 255, 181);
    for (int i = 0; i < Game::kPickupPoints; ++i) {
        if (game.burgersAt[i]) {
            const Vec pos = Game::burgerPoints[i];
            const int x = camera.x(pos.x), y = camera.y(pos.y);
            if (x >= -6 && x <= kW + 6) {
                ui::drawBurger(x, y);
                if (game.burgersAt[i] > 1) {
                    char count[12];
                    std::snprintf(count, sizeof(count), "%lu", static_cast<unsigned long>(game.burgersAt[i]));
                    ui::shadowText(count, x, y - 9, 1, kWarmWhite);
                }
            }
        }
        if (game.medkitsAt[i]) {
            const Vec pos = game.medkitPosition(i);
            const int x = camera.x(pos.x), y = camera.y(pos.y);
            if (x < -6 || x > kW + 6) continue;
            c.fillRect(x - 6, y - 2, 13, 5, kInk);
            c.fillRect(x - 2, y - 6, 5, 13, kInk);
            c.fillRect(x - 5, y - 1, 11, 3, green);
            c.fillRect(x - 1, y - 5, 3, 11, green);
            c.drawPixel(x, y, pale);
        }
    }
}

void hitEffect(int x, int y, const Game::Impact& hit) {
    auto& c = display::canvas();
    const int age = Game::kImpactTicks - hit.ticks;
    const int radius = 2 + age / 2;
    if (hit.body) {
        if (age < 3) c.fillRect(x - 1, y - 1, 3, 3, kWarmWhite);
        c.drawPixel(x - radius, y + 1, hit.head ? kGold : kTeam[1]);
        c.drawPixel(x + radius, y - 2, kPale[1]);
        c.drawPixel(x, y - radius, kPale[1]);
        return;
    }
    if (age < 3) muzzleFlash(x, y, true);
    c.drawLine(x - radius - 2, y - radius + 1, x - radius, y - radius + 2, kGold);
    c.drawLine(x + radius, y - 1, x + radius + 2, y - 2, kWarmWhite);
    c.drawPixel(x + 1, y + radius, kGold);
}

void trooper(int x, int feet, const Game::Fighter& f, int team, uint32_t ms, bool local,
             Weapon weapon = Weapon::Rifle, float scale = 1.f) {
    const SoldierCanvas c{x, feet, scale};
    if (f.dead) {
        if (f.dead >= Game::kRespawn - 20) {
            const int height = std::min(7, int(f.dead) - (Game::kRespawn - 20) + 1);
            const int offset = (Game::kRespawn - f.dead) / 4;
            c.fillRect(x - 7 - f.facing * offset, feet - height, 14, height, kInk);
            c.fillRect(x - 6 - f.facing * offset, feet - height + 1, 8, std::min(3, height - 1), kShade[team]);
            c.drawPixel(x + 2 - f.facing * offset, feet - height + 1, kTeam[team]);
        }
        return;
    }
    const int facing = f.facing;
    const uint16_t light = f.hurt > 8 ? kWarmWhite : kTeam[team];
    const int stride = f.crouched ? 1 : 2;
    const int gait = !f.grounded ? 2 : std::fabs(f.velocity.x) < 7 ? 0 : ((ms / 73) & 1 ? stride : -stride);
    const int drop = f.crouched ? Game::kCrouchDrop : 0;
    if (f.grounded) c.fillRect(x - 6, feet - 1, 13, 1, kInk);
    c.fillRect(x - 5 + gait, feet - 6 + drop, 4, 6 - drop, kInk);
    c.fillRect(x + 1 - gait, feet - 6 + drop - (!f.grounded ? 2 : 0), 4, 6 - drop, kInk);
    c.fillRect(x - 4 + gait, feet - 5 + drop / 2, 2, 3 - drop / 2, kShade[team]);
    c.fillRect(x + 2 - gait, feet - 5 + drop / 2 - (!f.grounded ? 2 : 0), 2, 3 - drop / 2, light);
    c.fillRect(x - 5, feet - 12 + drop, 11, 8, kInk);
    c.fillRect(x - 4, feet - 11 + drop, 9, 5, kShade[team]);
    c.fillRect(x - 3, feet - 11 + drop, 7, 2, light);
    c.fillRect(x - facing * 5 - 1, feet - 11 + drop, 3, 6, kShade[team]);
    c.fillRect(x - 4, feet - 17 + drop, 9, 6, kInk);
    c.fillRect(x - 3, feet - 17 + drop, 7, 2, light);
    c.fillRect(x - 4, feet - 15 + drop, 9, 2, light);
    c.fillRect(x + facing * 2 - 1, feet - 14 + drop, 4, 1, kPale[team]);

    const int shoulder = feet - Game::kShoulder + drop;
    if (f.holdingBurger) {
        ui::drawBurger(c.sx(x + pixel(f.aim.x * 9)), c.sy(shoulder + pixel(f.aim.y * 9)));
    } else if (weapon == Weapon::Knife) {
        const int blade = f.flash ? 17 : 12;
        const int tipX = x + pixel(f.aim.x * blade), tipY = shoulder + pixel(f.aim.y * blade);
        const int gripX = x + pixel(f.aim.x * 4), gripY = shoulder + pixel(f.aim.y * 4);
        c.drawLine(x, shoulder, gripX, gripY, kShade[team]);
        c.drawLine(gripX, gripY, tipX, tipY, kMetalLight);
        c.drawLine(gripX - pixel(f.aim.y), gripY + pixel(f.aim.x), tipX, tipY, kWarmWhite);
        c.drawLine(gripX - pixel(f.aim.y * 2), gripY + pixel(f.aim.x * 2),
                   gripX + pixel(f.aim.y * 2), gripY - pixel(f.aim.x * 2), kGold);
        if (f.flash) {
            c.drawLine(tipX - pixel(f.aim.y * 5), tipY + pixel(f.aim.x * 5), tipX, tipY, kGold);
            c.drawLine(tipX, tipY, tipX + pixel(f.aim.y * 4), tipY - pixel(f.aim.x * 4), kWarmWhite);
        }
    } else {
        const int barrel = weapon == Weapon::Sniper ? 17 : weapon == Weapon::Pistol ? 8 : weapon == Weapon::Shotgun ? 13 : 11;
        const float kick = float(f.flash) / Game::kRecoilTicks;
        const float recoil = 3.f * kick * kick;
        const float lift = 2.5f * kick * kick * (f.aim.x >= 0 ? 1 : -1);
        const int stockX = x + pixel(f.aim.x * (2 - recoil));
        const int stockY = shoulder + pixel(f.aim.y * (2 - recoil));
        const int endX = x + pixel(f.aim.x * (barrel - recoil) + f.aim.y * lift);
        const int endY = shoulder + pixel(f.aim.y * (barrel - recoil) - f.aim.x * lift);
        c.drawLine(stockX, stockY + 1, endX, endY + 1, kInk);
        c.drawLine(stockX, stockY, endX, endY, kInk);
        c.drawLine(stockX, stockY - 1, endX, endY - 1, kMetalLight);
        const int gripX = x + pixel(f.aim.x * (5 - recoil));
        const int gripY = shoulder + pixel(f.aim.y * (5 - recoil));
        c.fillRect(gripX - 1, gripY + 1, 2, 2, light);
        c.drawPixel(endX, endY, kMetalLight);

        if (f.flash) {
            const int age = Game::kRecoilTicks - f.flash;
            const int puffX = endX + pixel(f.aim.x * (3 + age));
            const int puffY = endY + pixel(f.aim.y * (3 + age)) - age / 2;
            if (age < 2) {
                muzzleFlash(c.sx(puffX), c.sy(puffY), age == 0);
            } else {
                c.drawPixel(puffX, puffY, age < 4 ? kMetalLight : kMetal);
                c.drawPixel(puffX - facing * 2, puffY - 1, kMetal);
            }
            c.drawPixel(x - facing * (4 + age), shoulder - 4 + age * age / 5, kGold);
        }
    }
    if (!local && f.hurt && f.health < Game::kHealth) {
        c.fillRect(x - 6, feet - 21 + drop, 12, 2, kInk);
        c.drawFastHLine(x - 5, feet - 21 + drop, std::max(1, f.health / 10), kTeam[team]);
    }
    if (f.shield && (ms / 75) % 2 == 0) {
        c.drawFastVLine(x - 7, feet - 14, 10, kPale[team]);
        c.drawFastVLine(x + 7, feet - 14, 10, kPale[team]);
    }
}

void sights(const Camera& camera, const Game::Fighter& fighter, Weapon weapon, int team) {
    auto& c = display::canvas();
    const Vec origin = fighter.shoulder();
    const float length = Game::sightDistance(fighter, weapon);
    const auto x = [&](float d) { return camera.x(origin.x + fighter.aim.x * d); };
    const auto y = [&](float d) { return camera.y(origin.y + fighter.aim.y * d); };
    const int start = weapon == Weapon::Sniper ? 19 : weapon == Weapon::Knife ? 9 : 15;
    for (int d = start; d < length; d += 6) {
        const float end = std::min(length, float(d + 2));
        c.drawLine(x(d), y(d), x(end), y(end), fighter.holdingBurger ? kGold : kPale[team]);
    }
    if (length >= start) c.drawPixel(x(length), y(length), kTeam[team]);
    if (weapon == Weapon::Knife && !fighter.holdingBurger && length >= Game::kKnifeReach) {
        const int tipX = x(Game::kKnifeReach), tipY = y(Game::kKnifeReach);
        const int dx = pixel(-fighter.aim.y * 2), dy = pixel(fighter.aim.x * 2);
        c.drawLine(tipX - dx, tipY - dy, tipX + dx, tipY + dy, kGold);
    }
}

void edgeArrow(bool right, int team) {
    auto& c = display::canvas();
    const int x = right ? kW - 3 : 2;
    const int s = right ? -1 : 1;
    constexpr int y = kTopHud + 9;
    c.fillTriangle(x, y, x + s * 8, y - 5, x + s * 8, y + 5, kInk);
    c.fillTriangle(x + s, y, x + s * 7, y - 3, x + s * 7, y + 3, kTeam[team]);
}

void verticalArrow(int x, bool below, int team) {
    auto& c = display::canvas();
    const int y = below ? kBottomHud - 2 : kTopHud + 2;
    const int s = below ? -1 : 1;
    x = std::max(7, std::min(x, kW - 8));
    c.fillTriangle(x, y, x - 5, y + s * 8, x + 5, y + s * 8, kInk);
    c.fillTriangle(x, y + s, x - 3, y + s * 7, x + 3, y + s * 7, kTeam[team]);
}

void hud(const Game& game, int local) {
    auto& c = display::canvas();
    c.fillRect(0, 0, kW, kTopHud, kInk);
    c.drawFastHLine(0, kTopHud - 1, kW, rgb(100, 81, 63));
    for (int i = 0; i < 2; ++i) {
        const int origin = i ? 182 : 12;
        char label[20];
        std::snprintf(label, sizeof(label), "P%d %s %u", i + 1,
                      weaponSpec(weaponAt(game.score[i])).label, unsigned(game.score[i]));
        ui::shadowText(label, i ? 197 : 43, 5, 1, kTeam[i]);
        if (i == local) c.drawFastHLine(origin, 13, 20, kTeam[i]);
        for (int j = 0; j < Game::kWinScore; ++j)
            c.fillRect(origin + 4 * j, 10, 3, 2, j < game.score[i] ? kTeam[i] : rgb(64, 57, 59));
    }
    ui::shadowText("ARMS RACE", kW / 2, 7, 1, kWarmWhite);

    const auto& f = game.fighters[local];
    c.fillRect(0, kBottomHud, kW, kH - kBottomHud, kInk);
    c.drawFastHLine(0, kBottomHud, kW, rgb(100, 81, 63));
    ui::shadowText("HP", 12, 130, 1, kWarmWhite);
    c.fillRect(23, 127, 49, 5, rgb(62, 55, 60));
    if (f.health) c.fillRect(23, 127, 49 * f.health / Game::kHealth, 5, kTeam[local]);
    ui::drawBurger(90, 129);
    char burgers[12];
    const int digits = std::snprintf(burgers, sizeof(burgers), "%lu", static_cast<unsigned long>(f.burgers));
    ui::shadowText(burgers, 99 + 3 * digits, 130, 1, f.holdingBurger ? kGold : kWarmWhite);
    const auto& spec = weaponSpec(weaponAt(game.score[local]));
    if (!spec.magazine) {
        ui::shadowText(spec.label, 202, 130, 1, kWarmWhite);
        return;
    }
    char ammo[12];
    std::snprintf(ammo, sizeof(ammo), "%02u/%02u", unsigned(f.ammo), unsigned(spec.magazine));
    ui::shadowText(f.reload ? "RELOAD" : ammo, 202, 130, 1, f.reload ? kGold : kWarmWhite);
    c.fillRect(224, 127, 11, 5, rgb(62, 55, 60));
    const int rounds = f.reload ? 11 * (spec.reload - f.reload) / spec.reload : 11 * f.ammo / spec.magazine;
    if (rounds) c.fillRect(224, 127, rounds, 5, kGold);
}

void drawPreview(int x, int y, int w, int h, uint32_t ms, bool lobby) {
    auto& c = display::canvas();
    c.setClipRect(x, y, w, h);
    backdrop(x, y, w, h, 68, ms);
    const int floor = y + (lobby ? 100 : h - 16);
    ground(x, floor, w, h - (floor - y), 0);
    structure(x + w / 2 - 10, floor - 10, 21, 10, Surface::Press);
    structure(x + w / 2 + 17, floor - 21, w / 4, 6, Surface::Catwalk);
    Game::Fighter left;
    left.aim = {.962f, -.273f};
    left.flash = ms % 460 < 63 ? Game::kRecoilTicks : 0;
    Game::Fighter right;
    right.aim = {-.962f, .273f};
    right.facing = -1;
    right.flash = (ms + 230) % 460 < 63 ? Game::kRecoilTicks : 0;
    trooper(x + w / 4, floor, left, 0, ms, false);
    trooper(x + w * 4 / 5, floor - 21, right, 1, ms, false);
    const int flight = int(ms / 5 % 26);
    c.drawFastHLine(x + w / 4 + 15 + flight, floor - 15 - flight / 4, 5, kGold);
    c.clearClipRect();
}

}  // namespace

namespace fragfest {

void Game::draw(int local, const arcade::DrawCtx& ctx) {
    viewLocal_ = local;
    const auto& me = fighters[local];
    const auto& spec = weaponSpec(weaponAt(score[local]));
    const uint32_t elapsed = lastDrawMs_ ? ctx.nowMs - lastDrawMs_ : 16;
    lastDrawMs_ = ctx.nowMs;
    const float blend = float(std::min<uint32_t>(elapsed, 50)) / 70.f;
    viewWidth_ += (spec.viewWidth - viewWidth_) * blend;
    if (std::fabs(viewWidth_ - spec.viewWidth) < .25f) viewWidth_ = spec.viewWidth;
    const float scale = kW / viewWidth_;
    const float left = std::max(0.f, std::min(me.feet.x - viewWidth_ / 2, kWidth - viewWidth_));
    const float high = kTopHud + 3.f - (me.feet.y - me.height()) * scale;
    const float low = kBottomHud - 2.f - me.feet.y * scale;
    const Camera camera{left, scale, std::max(high, std::min(68.5f * (1 - scale), low))};
    auto& c = display::canvas();
    c.setClipRect(0, kTopHud, kW, kBottomHud - kTopHud);
    const int floor = camera.y(kFloor);
    const int backdropY = floor - kH * 9 / 10;
    if (backdropY > kTopHud) c.fillRect(0, kTopHud, kW, backdropY - kTopHud, rgb(38, 37, 46));
    backdrop(0, backdropY, kW, kH, pixel(left), ctx.nowMs);
    if (floor < kBottomHud) ground(0, floor, kW, kH - floor, pixel(left * scale));
    for (const Block& block : blocks) {
        if (block.right <= left || block.left >= left + viewWidth_) continue;
        const int x = camera.x(block.left), y = camera.y(block.top);
        structure(x, y, camera.x(block.right) - x, camera.y(block.bottom) - y, block.kind);
    }
    pickups(camera, *this);
    for (int i = 0; i < 2; ++i) {
        auto fighter = fighters[i];
        const int x = camera.x(fighter.feet.x);
        if (x < -24 || x >= kW + 24) continue;
        if (i == local && mode_ == arcade::Mode::Client && phase_ != arcade::MatchPhase::MatchEnd)
            aimFromPad(fighter, localPad_);
        const Weapon weapon = weaponAt(score[i]);
        if (i == local && !fighter.dead && phase_ != arcade::MatchPhase::MatchEnd) sights(camera, fighter, weapon, i);
        trooper(x, camera.y(fighter.feet.y), fighter, i, ctx.nowMs, i == local, weapon, scale);
    }
    for (const Bullet& bullet : bullets) {
        if (!bullet.life) continue;
        const int x = camera.x(bullet.pos.x), y = camera.y(bullet.pos.y);
        if (x < -10 || x >= kW + 10) continue;
        const int length = std::min(8, (weaponSpec(bullet.weapon).life - bullet.life) * 3);
        c.drawLine(camera.x(bullet.pos.x - bullet.direction.x * length),
                   camera.y(bullet.pos.y - bullet.direction.y * length), x, y,
                   bullet.owner ? kTeam[1] : kGold);
        c.drawPixel(x, y, kWarmWhite);
    }
    for (const Bomb& bomb : bombs) if (bomb.ticks) bombView(camera, bomb);
    if (impact.ticks) hitEffect(camera.x(impact.pos.x), camera.y(impact.pos.y), impact);
    const Fighter& foe = fighters[1 - local];
    const int foeX = camera.x(foe.feet.x);
    if (!foe.dead) {
        if (foeX < 0 || foeX >= kW) edgeArrow(foeX >= kW, 1 - local);
        else if (camera.y(foe.feet.y) < kTopHud) verticalArrow(foeX, false, 1 - local);
        else if (camera.y(foe.feet.y - foe.height()) >= kBottomHud) verticalArrow(foeX, true, 1 - local);
    }
    c.clearClipRect();
    hud(*this, local);

    if (phase_ == arcade::MatchPhase::MatchEnd) {
        ui::matchResult(winner(), local, kW / 2, 43, 3);
    } else if (fighters[0].dead >= kRespawn - 24 && fighters[1].dead >= kRespawn - 24 &&
               (fighters[0].hurt || fighters[1].hurt)) {
        ui::shadowText("DOUBLE KO", kW / 2, 42, 2, kGold);
    } else if (me.dead) {
        if (phase_ == arcade::MatchPhase::RoundEnd) {
            if (me.hurt) ui::hitNotice(true, kW / 2, 42, 3);
        } else {
            char countdown[16];
            std::snprintf(countdown, sizeof(countdown), "RESPAWN %u", unsigned((me.dead + 59) / 60));
            ui::shadowText(countdown, kW / 2, 43, 2, kWarmWhite);
        }
    } else if (foe.dead && foe.hurt) {
        ui::hitNotice(false, kW / 2, 42, 3);
    }
}

void Game::sfx(uint32_t events) {
    using sound::Note;
    static const Note shot[] = {{1460, 7}, {310, 15}, {168, 14}}, clang[] = {{2380, 9}, {1700, 17}},
        hit[] = {{495, 12}, {185, 23}}, down[] = {{210, 45}, {112, 80}},
        sniper[] = {{1720, 9}, {285, 24}, {145, 30}}, shotgun[] = {{920, 8}, {220, 25}, {140, 22}},
        pistol[] = {{1830, 7}, {400, 11}, {180, 9}}, slash[] = {{560, 12}, {330, 15}},
        blast[] = {{880, 10}, {160, 38}, {85, 72}},
        jump[] = {{360, 12}, {530, 16}}, ready[] = {{740, 24}, {1140, 23}},
        win[] = {{650, 70}, {875, 70}, {1310, 115}}, lose[] = {{440, 70}, {330, 70}, {220, 115}};
    if (events & Finish) sound::play(winner() < 0 || winner() == viewLocal_ ? win : lose, 3, 5);
    else if (events & Explosion) sound::play(blast, 3, 4);
    else if (events & Knockout) sound::play(down, 2, 4);
    else if (events & BodyHit) sound::play(hit, 2, 3);
    else if (events & SteelHit) sound::play(clang, 2, 2);
    else if (events & Shot) {
        const int other = 1 - viewLocal_;
        const int shooter = fighters[viewLocal_].flash >= fighters[other].flash ? viewLocal_ : other;
        switch (weaponAt(score[shooter])) {
            case Weapon::Sniper: sound::play(sniper, 3, 2); break;
            case Weapon::Shotgun: sound::play(shotgun, 3, 2); break;
            case Weapon::Pistol: sound::play(pistol, 3, 2); break;
            case Weapon::Knife: sound::play(slash, 2, 2); break;
            case Weapon::Rifle: sound::play(shot, 3, 2); break;
        }
    }
    else if (events & Ready) sound::play(ready, 2, 2);
    else if (events & Jump) sound::play(jump, 2, 1);
}

}  // namespace fragfest

namespace fragfest_view {

void drawCard(int x, int y, int w, int h, uint32_t ms) { drawPreview(x, y, w, h, ms, false); }

void drawLobby(uint32_t ms) {
    drawPreview(0, 0, kW, kH, ms, true);
    ui::shadowText("STICK MOVE/JUMP/DUCK  TILT AIM", kW / 2, 106, 1, kWarmWhite);
    ui::shadowText("A FIRE  B THROW  STICK PRESS RELOAD", kW / 2, 114, 1, kWarmWhite);
}

}  // namespace fragfest_view
