#include "games/hwydrift/hwydrift.h"
#include "core/sound.h"
#include <algorithm>
#include <cmath>

namespace hwy {
namespace {
constexpr unsigned sampleRate=12000, blockSize=480; // 40 ms at the speaker
struct ImpactSound { float pitchHz, noiseGain; };
ImpactSound impactSound(Surface surface) {
    switch (surface) {
        case Surface::Rail:  return {375,36};
        case Surface::Crate: return {235,20};
        case Surface::Tyre:  return {145,6};
        default:             return {145,20}; // Kart bodywork
    }
}

float triangle(float phase) { return 1.f-4.f*std::fabs(phase-.5f); }

void advance(float& phase,float hz) {
    phase+=hz/sampleRate;
    if (phase>=1.f) phase-=1.f;
}
}

void Race::MotorAudio::render(uint8_t* out,unsigned count,const Kart& car,float speed) {
    const float pace=std::min(1.3f,speed/88.f);
    const float targetHz=64+110*pace+(car.throttle ? 22 : 0)+(car.boostTicks ? 28 : 0);
    const float skid=std::min(1.f,std::fabs(car.slip)*speed/32.f);
    const float rail=car.onRail ? std::min(1.f,speed/50.f) : 0.f;
    const float motorGain=14+9*pace+(car.throttle ? 9 : 0);
    const ImpactSound hit=impactSound(surface);
    for (unsigned i=0;i<count;++i) {
        noise=noise*1664525u+1013904223u;
        const float white=float(noise>>16)/32768.f-1.f;
        rumble+=.12f*(white-rumble);
        rpmHz+=.002f*(targetHz-rpmHz);
        tyre+=.002f*(skid-tyre);
        exhaust+=.004f*((car.boostTicks ? 1.f : 0.f)-exhaust);

        advance(motorPhase,rpmHz);
        const float harmonic=2*motorPhase-int(2*motorPhase);
        float mix=motorGain*(triangle(motorPhase)+.42f*triangle(harmonic));
        advance(tyrePhase,850+380*tyre+170*rumble);
        mix+=tyre*(24*triangle(tyrePhase)+10*white);
        mix+=rail*(32*rumble+12*white);
        // Ignition has a short bark, then a sustained broadband jet under the rising engine.
        mix+=exhaust*(23*white+24*rumble)+ignition*(36*white+36*rumble);
        ignition*=.998f;
        advance(hitPhase,hit.pitchHz*(.5f+impact));
        mix+=impact*(58*triangle(hitPhase)+hit.noiseGain*white);
        impact*=.9985f;
        out[i]=uint8_t(128+std::max(-127.f,std::min(127.f,mix)));
    }
}

void Race::sfx(uint32_t events) {
    events=(events>>(4*localPlayer_))&15;
    static const sound::Note lap[]={{650,45},{980,70}}, finish[]={{660,70},{880,70},{1320,135}};
    if (events&Finished) sound::play(finish,3,4);
    else if (events&Lap) sound::play(lap,2,2);

    const Kart& car=cars[localPlayer_];
    if (selecting || !tick || car.finish) return;
    if (events&Hit) {
        audio_.impact=std::min(1.f,.15f+car.hitSpeed/68.f);
        audio_.surface=car.hitSurface;
        audio_.hitPhase=0;
    }
    if (car.boostTicks>audio_.lastBoost) audio_.ignition=1;
    audio_.lastBoost=car.boostTicks;
    if (tick==audio_.tick) return; // A frozen network snapshot must go silent.
    audio_.tick=tick;

    // The device retains PCM pointers. Static storage also covers leaving mid-buffer.
    static uint8_t blocks[3][blockSize];
    static unsigned next=0;
    const float speed=std::sqrt(car.vel.dot(car.vel));
    for (int i=0;i<2 && sound::hasPcmRoom();++i) {
        audio_.render(blocks[next],blockSize,car,speed);
        sound::queuePcm(blocks[next],blockSize,sampleRate);
        next=(next+1)%3;
    }
}
}
