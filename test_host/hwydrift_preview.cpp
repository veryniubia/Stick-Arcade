#include "core/display.h"
#include "core/platform.h"
#include "core/sound.h"
#include "games/hwydrift/hwydrift.h"
#include "ui/gfx.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#define PROGMEM
#include "lgfx/Fonts/glcdfont.h"

namespace { M5Canvas canvas; }
namespace display { M5Canvas& canvas(){return ::canvas;} }
namespace sound {
void play(const Note*,int,uint8_t,uint16_t){}
bool hasPcmRoom(){return false;}
void queuePcm(const uint8_t*,unsigned,unsigned){}
}
namespace ui {
void shadowText(const char* text,int x,int y,int size,uint16_t color) {
    int start=x-int(strlen(text))*6*size/2,top=y-4*size;
    auto draw=[&](int offset,uint16_t col) {
        for(int i=0;text[i];++i)for(int cx=0;cx<5;++cx)for(int cy=0;cy<8;++cy)
            if(font[uint8_t(text[i])*5+cx]&(1<<cy))
                ::canvas.fillRect(start+(i*6+cx)*size+offset,top+cy*size+offset,size,size,col);
    };
    draw(size/2+1,0);draw(0,color);
}
}

// Drives the real simulation around the circuit with a simple pilot and saves portrait frames.
int main(int argc,char** argv) {
    if(argc!=2)return 1;
    auto save=[&](const std::string& name){canvas.save((std::string(argv[1])+"/"+name+".ppm").c_str());};
    canvas.setSize(240,135);
    for (uint32_t ms : {1200u,1700u}) {
        canvas.fillScreen(0);
        hwy::drawCard(60,28,120,78,ms);
        save("card_"+std::to_string(ms));
    }
    hwy::drawLobby(1200);save("lobby");
    canvas.setSize(135,240);
    hwy::Race race;
    PadInput pads[2]={};
    race.begin(arcade::Mode::Solo,0);

    arcade::DrawCtx ctx;
    ctx.solo=true;
    race.prime(pads);
    race.draw(0,ctx); save("select_mill");
    ++pads[0].bCount;
    race.step(1.f/60,pads);
    race.draw(0,ctx); save("select_coast");
    ++pads[0].aCount;
    race.step(1.f/60,pads);
    race.draw(0,ctx); save("coast_grid");
    race.introTicks=0;
    {
        hwy::Race pickup=race;
        const auto road=pickup.circuit().nearestRoad(pickup.burgerPos);
        auto& car=pickup.cars[0];
        car.pos=pickup.burgerPos-road.tangent*18.f;
        car.heading=std::atan2(road.tangent.y,road.tangent.x);
        car.vel=road.tangent*55.f;
        car.section=pickup.circuit().nearestRoad(car.pos).section;
        pickup.tick=60;
        PadInput gas[2]={pads[0],{}};
        gas[0].a=true;
        pickup.prime(gas);
        auto frame=[&] {
            pickup.step(1.f/60,gas);
            ctx.nowMs+=17;
            pickup.draw(0,ctx);
        };
        frame(); save("burger_approach");
        for (int i=0;i<40 && pickup.burgerActive;++i) frame();
        if (car.bottles!=1) return 2;
        ++gas[0].aCount;
        frame();
        gas[0].a=false;
        frame();
        gas[0].a=true;
        ++gas[0].aCount;
        frame();
        if (!car.boostTicks) return 3;
        save("nitro_spray");
    }
    uint32_t ms=1000;
    float topSlip=0, topKmh=0;
    bool savedSprint=false;
    for (int frame=0;frame<7200 && !race.cars[0].finish;++frame) {
        const auto& k=race.cars[0];
        const int ahead=(int(std::lround(k.section))+4)%race.circuit().sections;
        const hwy::Vec target=race.circuit().nodes[ahead].center-k.pos;
        const float error=std::remainder(std::atan2(target.y,target.x)-k.heading,6.2831853f);
        pads[0].a=true;
        pads[0].aim=std::max(-24.f,std::min(24.f,error*40));
        pads[0].b=std::fabs(error)>.3f;
        race.step(1.f/60,pads);
        ms+=17;ctx.nowMs=ms;
        race.draw(0,ctx);
        topSlip=std::max(topSlip,std::fabs(k.slip));
        topKmh=std::max(topKmh,hwy::speedKmh(std::sqrt(k.vel.dot(k.vel))));
        if (frame<2400 && frame%40==0) save("run_"+std::to_string(frame));
        if (!savedSprint && k.laps==race.circuit().laps-1 && k.section>race.circuit().sections-8) {
            save("finish_sprint");
            savedSprint=true;
        }
    }
    std::printf("laps %d, top slip %.2f rad, peak %.1f km/h\n",race.cars[0].laps,topSlip,topKmh);
    return race.cars[0].finish && savedSprint ? 0 : 1;
}
