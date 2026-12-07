#include "games/snowduel/snowduel.h"

#include <algorithm>
#include <cstdio>

#include "core/display.h"
#include "core/sound.h"
#include "ui/gfx.h"

namespace {
using G = SnowDuelGame;
constexpr uint16_t night = 0x10E4, farIce = 0x19AA, cliff = 0x2B31, ice = 0x4C96;
constexpr uint16_t powder = 0xE75F, white = 0xFFFF, trail = 0x9DB8;
constexpr uint16_t coats[] = {0xE983, 0x04D4}, lightCoats[] = {0xFC08, 0x46BE};
constexpr float squash = .79f;
constexpr int cx = 120, cy = 70;

int px(float x) { return cx + int(lroundf(x)); }
int py(float y) { return cy + int(lroundf(y * squash)); }

void cylinder(int x, int y, int radius, int height, int depth) {
    auto& c = display::canvas();
    for (int dx = -radius; dx <= radius; ++dx) {
        const float t = float(dx) / radius;
        const int rim = int(height * sqrtf(1 - t * t));
        const int lip = std::max(2, depth / 4);
        c.drawFastVLine(x + dx, y + rim, depth, cliff);
        c.drawFastVLine(x + dx, y + rim, lip, ice);
        c.drawFastVLine(x + dx, y + rim + 2 * depth / 3, depth - 2 * depth / 3, farIce);
        if ((dx + radius) % 11 == 3 && rim > 3)
            c.drawFastVLine(x + dx, y + rim + lip + 2, std::max(1, depth / 5 + (dx + radius) % 7), farIce);
        c.drawFastVLine(x + dx, y - rim, rim * 2 + 1, powder);
        c.drawPixel(x + dx, y + rim, white);
    }
}

uint32_t hash(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    return x;
}

void flakes(int x, int y, int w, int h, uint32_t ms, uint32_t seed) {
    auto& c = display::canvas();
    for (unsigned i = 0; i < 42; ++i) {
        const uint32_t n = hash(seed + 1129 * i);
        const int dx = (n % 947 + ms / (100 + 11 * (i % 4))) % w;
        const int dy = ((n >> 12) + ms / (73 + 10 * (i % 5))) % h;
        c.drawPixel(x + dx, y + dy, (i % 5) ? 0x3475 : 0x8DD9);
    }
}

void ball(int x, int y, int r, bool falling) {
    auto& c = display::canvas();
    if (!falling) c.drawFastHLine(x - r, y + 2, 2 * r + 1, ice);
    y -= (r * 2) / 3 + 1;
    c.fillCircle(x, y, r, ice);
    c.fillCircle(x, y - 1, r - 1, 0xC69E);
    c.fillCircle(x - r / 4, y - r / 4 - 1, std::max(1, r * 2 / 3), white);
    c.drawFastHLine(x - 1, y - r / 3, std::max(2, r / 2), powder);
    if (r > 5) {
        c.drawFastHLine(x + 1, y + r / 3, r / 2, powder);
        c.drawPixel(x - r / 2, y + 1, white);
    }
}

// Eight deliberately snapped poses keep the face and mittens on whole pixels.
void fighter(int x, int y, int slot, float angle, bool pushing, bool falling,
             bool walking = false, bool released = false, uint32_t ms = 0, uint8_t brace = 0) {
    auto& c = display::canvas();
    static constexpr int dx[] = {1,1,0,-1,-1,-1,0,1}, dy[] = {0,1,1,1,0,-1,-1,-1};
    const int pose = (int(lroundf(angle / .78539816f)) + 8) % 8;
    const int fx = dx[pose], fy = dy[pose];
    const int step = walking ? ((ms / 125) % 2 ? 1 : -1) : 0;
    if (!falling) c.fillEllipse(x, y+2, 6, 2, ice);
    const int spread = brace ? 2 : 0;
    c.fillRect(x-4-spread, y+step, 3, 3, night);
    c.fillRect(x+2+spread, y-step, 3, 3, night);
    const int recoil = (brace+3)/4;
    x -= fx*recoil;
    y += (brace ? 1 : 0) - fy*recoil;
    c.fillRoundRect(x-5, y-7, 11, 9, 3, night);
    c.fillRoundRect(x-4, y-6, 9, 7, 2, coats[slot]);
    const int lean = released ? -1 : pushing ? 1 : 0;
    const int hx = x + fx*lean, hy = y-8 + fy*lean;
    // One hood, one solid face patch. The back shows only the coat colour.
    c.fillRoundRect(hx-5, hy-4, 11, 9, 3, night);
    c.fillRoundRect(hx-4, hy-3, 9, 7, 2, lightCoats[slot]);
    if (fy >= 0) {
        const int width = fx == 0 ? 7 : 4;
        c.fillRect(hx + fx*3 - width/2, hy + (fy > 0 ? 0 : -2), width, 4, 0xFE72);
    } else if (fx != 0) {
        c.fillRect(hx + fx*4 - 1, hy-2, 2, 3, 0xFE72);
    }
    const int reach = released ? 6 : pushing ? 5 : 2;
    for (int side : {-1,1}) {
        const int mx = x + fx*reach - fy*side*4;
        const int my = y-3 + fy*reach + fx*side*3;
        c.fillCircle(mx,my,2,night);
        c.fillRect(mx-1,my-1,3,2,lightCoats[slot]);
    }
}

void groundGuide(const G& game, const G::Player& p, int slot, bool own) {
    auto& c = display::canvas();
    const auto f = G::Vec{cosf(p.angle), sinf(p.angle)};
    const uint16_t ink = slot ? 0x02EB : 0xA2A1;
    if (own) {
        static constexpr int ring[][2] = {{9,0},{8,3},{5,5},{0,6},{-5,5},{-8,3},
                                          {-9,0},{-8,-3},{-5,-5},{0,-6},{5,-5},{8,-3}};
        for (int i=0; i<12; ++i) {
            const auto& next = ring[(i+1)%12];
            c.drawLine(px(p.pos.x)+ring[i][0], py(p.pos.y)+ring[i][1],
                       px(p.pos.x)+next[0], py(p.pos.y)+next[1], ink);
        }
    }
    if (p.packed <= 0) return;
    const auto center = G::heldCenter(p);
    const auto velocity = G::launchVelocity(p);
    const auto dir = velocity * (1.f / std::max(1.f,velocity.length()));
    // Project the launch ray onto the screen and start beyond the raised ball sprite.
    const float r = G::radius(p);
    const float screenY = dir.y * squash;
    const float scale = std::max(.01f, hypotf(dir.x, screenY));
    const float lift = floorf(r * 2.f / 3.f) + 1.f;
    const float guideStart = (r + 3.f + std::max(0.f, -lift * screenY / scale)) / scale;
    for (int i = 0; i < (p.walking ? 3 : 5); ++i) {
        const auto dot = center + dir * (guideStart + i*4);
        if (!game.onRink(dot)) break;
        c.drawFastHLine(px(dot.x),py(dot.y),2,ink);
    }
    // Mark the actual rim ahead of the held ball, even if it is moving sideways.
    if (!game.onRink(center + f*14) && game.onRink(center)) {
        auto rim = center;
        for (int i=0; i<14 && game.onRink(rim+f); ++i) rim = rim+f;
        const int x=px(rim.x), y=py(rim.y);
        c.drawLine(x-4,y-2,x,y+1,cliff);
        c.drawLine(x,y+1,x+2,y-2,cliff);
        c.drawLine(x+2,y-2,x+4,y-1,cliff);
    }
}

void headingMarker(const G::Player& p, int slot, bool own) {
    auto& c = display::canvas();
    const auto f = G::Vec{cosf(p.angle), sinf(p.angle)};
    const auto side = G::Vec{-f.y, f.x};
    const uint16_t ink = slot ? 0x02EB : 0xA2A1;
    // The head projects above the feet. Leave the tip visible past its silhouette.
    const float reach = 12.f + 9.f * std::max(0.f, -f.y);
    const auto point = p.pos + f*reach;
    const auto base = p.pos + f*(reach-5);
    const auto left = base + side*3, right = base - side*3;
    c.fillTriangle(px(point.x),py(point.y),px(left.x),py(left.y),px(right.x),py(right.y),ink);
    if (own && fabsf(p.steer) > .12f) {
        const float sign = p.steer > 0 ? 1 : -1;
        const auto bend = point + side*(5*sign) - f*2;
        c.drawLine(px(point.x),py(point.y),px(bend.x),py(bend.y),ink);
        c.drawPixel(px(bend.x),py(bend.y)+1,ink);
    }
}

uint16_t mixSnow(int opacity) {
    const int inverse = 15 - opacity;
    const int r = ((powder >> 11) * inverse + (trail >> 11) * opacity + 7) / 15;
    const int g = (((powder >> 5) & 63) * inverse + ((trail >> 5) & 63) * opacity + 7) / 15;
    const int b = ((powder & 31) * inverse + (trail & 31) * opacity + 7) / 15;
    return (r << 11) | (g << 5) | b;
}

void snowTracks(const G& game) {
    auto& c = display::canvas();
    uint16_t colors[16];
    for (int i = 0; i < 16; ++i) colors[i] = mixSnow(i);
    const float rx = G::kRinkX * game.rinkScale(), ry = G::kRinkY * game.rinkScale();
    const int extent = int(ry * squash) - 1;
    for (int dy = -extent; dy <= extent; ++dy) {
        const float worldY = dy / squash;
        const float t = worldY / ry;
        const int edge = int(rx * sqrtf(1 - t * t)) - 2;
        const float sampleY = worldY / G::kCell + G::kSnowHeight / 2 - .5f;
        const int y0 = int(sampleY);
        const float fy = sampleY - y0;
        const auto* top = game.snow + y0 * G::kSnowWidth;
        const auto* bottom = top + G::kSnowWidth;
        int start = -edge, last = 0;
        for (int x = -edge; x <= edge; ++x) {
            const float sampleX = x / G::kCell + G::kSnowWidth / 2 - .5f;
            const int i = std::max(0, std::min(G::kSnowWidth - 2, int(sampleX)));
            const float fx = std::max(0.f, std::min(1.f, sampleX - i));
            constexpr float fade = 72.f;
            const float a = std::min(fade, float(top[i])) * (1 - fy) + std::min(fade, float(bottom[i])) * fy;
            const float b = std::min(fade, float(top[i + 1])) * (1 - fy) + std::min(fade, float(bottom[i + 1])) * fy;
            const int opacity = int((a + (b - a) * fx) * (15.f / fade) + .5f);
            if (opacity == last) continue;
            if (last) c.drawFastHLine(cx + start, cy + dy, x - start, colors[last]);
            start = x;
            last = opacity;
        }
        if (last) c.drawFastHLine(cx + start, cy + dy, edge - start + 1, colors[last]);
    }
}

}

void SnowDuelGame::draw(int local, const arcade::DrawCtx& ctx) {
    auto& c = display::canvas();
    c.fillRect(0, 0, 240, 135, night);
    // Distant mountain silhouettes stay below the contrast of the playable ice.
    for (int i = 0; i < 8; ++i) {
        const int x = i * 37 - 11, y = 31 + int(hash(i + 19) % 21);
        c.fillTriangle(x-32, 84, x, y, x+39, 84, 0x1949);
        c.fillTriangle(x, y, x+39, 84, x+7, 72, 0x21AB);
        c.fillTriangle(x-6, y+10, x, y, x+8, y+11, 0x42D0);
    }
    flakes(0, 16, 240, 119, ctx.nowMs, seed);
    const float scale = rinkScale();
    const int rx = lroundf(kRinkX * scale), ry = lroundf(kRinkY * squash * scale);
    const int sinceDrop = roundTicks_ % kDropTicks;
    if (roundTicks_ >= kDropTicks && sinceDrop < 30 && rx > 0) {
        // Fragments fall behind the surviving shelf and disappear into the water.
        for (int i = 0; i < 18; ++i) {
            const float a = i * .349066f;
            const int spread = 2 + sinceDrop / 5;
            const int x = cx + lroundf((rx+spread)*cosf(a));
            const int y = cy + lroundf((ry+spread)*sinf(a)) + sinceDrop*sinceDrop/45;
            c.fillTriangle(x-3,y,x+3,y-1,x+1,y+3,ice);
            c.drawFastHLine(x-3,y,4,powder);
        }
    }
    if (rx > 0) cylinder(cx, cy, rx, ry, 17);
    const int untilDrop = kDropTicks - roundTicks_ % kDropTicks;
    const bool warning = phase_ == arcade::MatchPhase::Playing && untilDrop <= 120;
    snowTracks(*this);
    if (warning) {
        const int innerX = std::max(1, rx-5), innerY = std::max(1, ry-2);
        const uint16_t crack = (untilDrop / 15) % 2 ? 0x5B30 : 0xC481;
        // Trace the next edge, leaving the inner snow and aim guides clear.
        int lastX = cx + innerX, lastY = cy;
        for (int i = 1; i <= 48; ++i) {
            const float angle = i * .1308997f;
            const int x = cx + lroundf(innerX*cosf(angle)), y = cy + lroundf(innerY*sinf(angle));
            c.drawLine(lastX,lastY,x,y,crack);
            lastX = x;
            lastY = y;
        }
        for (int i = 0; i < 12; ++i) {
            const float a = i * .523599f;
            const int x = cx + lroundf(innerX*cosf(a)), y = cy + lroundf(innerY*sinf(a));
            c.drawLine(x,y,cx+lroundf(rx*cosf(a+.022f)),cy+lroundf(ry*sinf(a+.022f)),crack);
        }
    }
    for (const auto& p : players) {
        const float speed = p.drift.length();
        if (p.out || speed < 28) continue;
        const Vec slide = p.drift * (1.f / speed);
        for (float side : {-2.f, 2.f}) {
            const Vec foot = p.pos + Vec{-slide.y, slide.x} * side;
            const Vec tail = foot - slide * std::min(16.f, speed * .14f);
            if (onRink(foot) && onRink(tail))
                c.drawLine(px(foot.x), py(foot.y), px(tail.x), py(tail.y), 0x6494);
        }
    }
    for (int i=0; i<2; ++i) {
        if (players[i].out) continue;
        groundGuide(*this, players[i], i, i == local);
        headingMarker(players[i], i, i == local);
    }

    struct Sprite { Vec pos; float fall; float r; int player; int charge; };
    Sprite sprites[4 + kShots];
    int count = 0;
    for (int i = 0; i < 2; ++i) {
        const auto& p = players[i];
        if (!p.out || p.fall < .6f) {
            sprites[count++] = {p.pos, p.fall, 0, i, 0};
            if (p.packed > 0) sprites[count++] = {heldCenter(p), p.fall, radius(p), -1, p.charge};
        }
    }
    for (const auto& shot : shots)
        if (shot.radius > 0) sprites[count++] = {shot.pos, shot.fall, shot.radius, -1, 0};
    std::sort(sprites, sprites + count, [](const Sprite& a, const Sprite& b) {
        if ((a.fall > 0) != (b.fall > 0)) return a.fall > 0;
        return a.pos.y < b.pos.y;
    });
    for (int i = 0; i < count; ++i) {
        const auto& s = sprites[i];
        const int x = px(s.pos.x), y = py(s.pos.y) + int(s.fall * s.fall * 135);
        // Falling sprites pass below the top of the cliff on the back half.
        if (s.fall > 0 && s.pos.y < 0 && y < cy + ry + 16) continue;
        if (s.player >= 0) fighter(x, y, s.player, players[s.player].angle, players[s.player].packed > 0, s.fall > 0,
                                   players[s.player].walking, players[s.player].release > 0, ctx.nowMs, s.fall > 0 ? 0 : players[s.player].brace);
        else {
            const int r = std::max(2, int(lroundf(s.r)));
            ball(x, y, r, s.fall > 0);
            if (s.charge) {
                const int lineY = y - 2*r/3 - 1;
                c.drawFastHLine(x-r,lineY,2*r+1,cliff);
                c.drawFastHLine(x-r,lineY,std::max(1,(2*r+1)*s.charge/kChargeTicks),s.charge == kChargeTicks ? 0xFFE0 : white);
            }
        }
    }


    if (impactTime) {
        const float age = (15 - impactTime) / 14.f;
        const float angle = sprayAngle * .024543693f;
        const float dx = cosf(angle), dy = sinf(angle);
        const int count = shattered ? 11 : heavyImpact ? 7 : 3;
        for (int i = 0; i < count; ++i) {
            const float side = (i - (count-1)*.5f) * age * 3;
            const float reach = 2 + age * ((heavyImpact ? 13 : 7) - (i%3)*2);
            const int x = px(impactPos.x + dx*reach - dy*side);
            const int y = py(impactPos.y + dy*reach + dx*side) - 3 - int(10*age*(1-age));
            c.drawFastHLine(x,y+1,heavyImpact ? 3 : 2,ice);
            c.drawFastHLine(x,y,heavyImpact ? 3 : 2,white);
        }
    }
    c.fillRect(0, 0, 240, 15, night);
    c.drawFastHLine(0, 14, 240, cliff);
    for (int i = 0; i < 2; ++i) {
        const int x = i ? 177 : ctx.solo ? 53 : 38;
        char label[16];
        snprintf(label, sizeof(label), "P%d  %u", i + 1, unsigned(score[i]));
        ui::shadowText(label, x, 7, 1, lightCoats[i]);
        if (i == local) c.drawFastHLine(x - 12, 12, 25, lightCoats[i]);
    }
    ui::shadowText(warning ? (untilDrop > 60 ? "ICE  2" : "ICE  1") : "FIRST 5", cx, 7, 1, warning ? 0xFE49 : white);
    if (phase_ == arcade::MatchPhase::MatchEnd) ui::matchResult(winner, local, cx, 43, 3);
    else if (phase_ == arcade::MatchPhase::RoundEnd && players[0].out && players[1].out)
        ui::shadowText("DOUBLE KO", cx, 39, 2, white);
}

void SnowDuelGame::sfx(uint32_t events) {
    static const sound::Note finish[] = {{587, 65}, {784, 65}, {1175, 135}};
    static const sound::Note round[] = {{660, 45}, {880, 65}};
    static const sound::Note fall[] = {{320, 55}, {190, 65}};
    static const sound::Note impact[] = {{150, 33}, {100, 23}};
    static const sound::Note thump[] = {{195, 18}, {110, 40}, {70, 46}};
    static const sound::Note launch[] = {{520, 18}, {340, 32}};
    if (events & Finish) sound::play(finish, 3, 5);
    else if (events & Round) sound::play(round, 2, 4);
    else if (events & Fall) sound::play(fall, 2, 3);
    else if (events & BallDrop) { static const sound::Note plop[] = {{740, 18}, {410, 26}}; sound::play(plop, 2, 2); }
    else if (events & HeavyImpact) sound::play(thump, 3, 3);
    else if (events & Impact) sound::play(impact, 2, 3);
    else if (events & Charged) { static const sound::Note ready[] = {{960, 45}}; sound::play(ready, 1, 2); }
    else if (events & Launch) sound::play(launch, 2, 2);
}

namespace snowduel_view {
void drawCard(int x, int y, int w, int h, uint32_t ms) {
    auto& c = display::canvas();
    c.setClipRect(x, y, w, h);
    c.fillRect(x, y, w, h, night);
    flakes(x, y, w, h, ms, 31);
    const int r = std::max(10, std::min(w / 2 - 4, h * 3 / 5));
    const int midX = x + w / 2, midY = y + h / 2 - 4;
    cylinder(midX, midY, r, std::max(4, r * 46 / 100), std::max(6, r * 35 / 100));
    const int reach = r * 3 / 5;
    fighter(midX - reach, midY - 3, 0, .12f, false, false);
    fighter(midX + reach, midY + 7, 1, 3.26f, false, false);
    ball(midX - reach / 2 + int((ms / 67) % 6), midY, std::max(3, r / 7), false);
    ball(midX + reach / 2, midY + 5, std::max(3, r / 11), false);
    c.clearClipRect();
}
void drawLobby(uint32_t ms) {
    drawCard(0, 0, 240, 135, ms);
    ui::shadowText("A PUSH   HOLD B   RELEASE THROW", 120, 113, 1, white);
}
}
