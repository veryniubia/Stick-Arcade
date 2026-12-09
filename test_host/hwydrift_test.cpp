#include "games/hwydrift/hwydrift.h"
#include "core/sound.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <vector>

void hwy::Race::draw(int,const arcade::DrawCtx&) {}
namespace {
std::vector<uint8_t> pcm;
bool room;
}
namespace sound {
void play(const Note*,int,uint8_t,uint16_t) {}
bool hasPcmRoom() { return room; }
void queuePcm(const uint8_t* block,unsigned length,unsigned rate) {
    assert(room && rate==12000);
    pcm.assign(block,block+length);
    room=false;
}
}
using namespace hwy;
constexpr float dt=1.f/60;
constexpr float pi=3.14159265f;

static void startRace(Race& race,arcade::Mode mode,Track track=Track::CopperMill,uint32_t seed=0) {
    race.begin(mode,seed);
    PadInput pads[2]={};
    race.prime(pads);
    pads[0].bCount=uint8_t(track);
    ++pads[0].aCount;
    assert(race.prepareStart(pads) && race.track==track);
}

static void checkSnapshot(const Race& source) {
    arcade::Writer data;
    source.encode(data);
    Race copy;
    arcade::Reader good(data.buf,data.n);
    assert(copy.decode(good));
    arcade::Writer before;
    copy.encode(before);
    assert(before.n==data.n && !std::memcmp(before.buf,data.buf,data.n));
    for (size_t size=0;size<data.n;++size) {
        arcade::Reader truncated(data.buf,size);
        assert(!copy.decode(truncated));
    }
    data.buf[13]=data.buf[14]=0xff; // Y position outside either atlas.
    arcade::Reader invalid(data.buf,data.n);
    assert(!copy.decode(invalid));
    arcade::Writer after;
    copy.encode(after);
    assert(after.n==before.n && !std::memcmp(after.buf,before.buf,after.n));
}

static void follow(Race& race,PadInput pads[2],int direction) {
    const Kart& k=race.cars[0];
    const int n=race.circuit().sections;
    const int ahead=(int(std::lround(k.section))+direction*3+n)%n;
    const Vec target=race.circuit().nodes[ahead].center-k.pos;
    const float error=std::remainder(std::atan2(target.y,target.x)-k.heading,2*pi);
    pads[0].a=true;
    pads[0].aim=error*65;
    race.step(dt,pads);
}
static float turningRadius(float speed,bool drift) {
    Race r;
    startRace(r,arcade::Mode::Host);
    PadInput pads[2];
    pads[0].aim=28;
    pads[0].b=drift;
    r.cars[0].vel={speed,0};
    r.step(dt,pads);
    return speed*dt/r.cars[0].heading;
}

static float slideAngle(const Kart& k) {
    return std::remainder(k.heading-std::atan2(k.vel.y,k.vel.x),2*pi)*180.f/pi;
}

static void checkDriftExit() {
    Race r;
    startRace(r,arcade::Mode::Host);
    auto& k=r.cars[0];
    k.pos.x+=60;
    k.vel={70,0};
    PadInput pads[2];
    pads[0].a=true;
    pads[0].aim=20;
    Race grip=r;
    for (int i=0;i<18;++i) grip.step(dt,pads);
    pads[0].b=true;
    for (int i=0;i<18;++i) r.step(dt,pads);
    const float held=slideAngle(k);
    assert(held>slideAngle(grip.cars[0])+10 && held<55);
    checkSnapshot(r);
    Race opposite=r;
    pads[0].b=false;
    pads[0].aim=0;
    for (int i=0;i<6;++i) r.step(dt,pads);
    const float released=slideAngle(k);
    assert(!k.drift && released>4 && released<held);
    checkSnapshot(r);
    pads[0].aim=-16;
    for (int i=0;i<6;++i) opposite.step(dt,pads);
    const float caught=slideAngle(opposite.cars[0]);
    assert(std::fabs(caught)<released);
    pads[0].aim=0;
    for (int i=0;i<60;++i) r.step(dt,pads);
    assert(std::fabs(k.slip)<.03f);
    std::printf("Slide angle: held %.1f deg, 0.1s after release %.1f, with countersteer %.1f\n",held,released,caught);
}

static float magnitude(Vec v) { return std::sqrt(v.dot(v)); }

static void checkCornerSpeed() {
    for (float tilt : {0.f,10.f,16.f,22.f}) {
        float speed[2],direction[2];
        for (int drift=0;drift<2;++drift) {
            Race race;
            startRace(race,arcade::Mode::Solo);
            race.introTicks=0;
            auto& k=race.cars[0];
            k.vel={kEngineAcceleration/kPoweredDrag,0};
            const Vec clear=race.circuit().nodes[0].center+Vec{50,0};
            PadInput pads[2]={};
            pads[0].aim=tilt;
            pads[0].a=true;
            pads[0].b=drift;
            for (int n=0;n<30;++n) {
                k.pos=clear; // Isolate the turn from collisions, retaining the full velocity vector.
                race.step(dt,pads);
            }
            speed[drift]=speedKmh(magnitude(k.vel));
            direction[drift]=std::atan2(k.vel.y,k.vel.x);
            assert(!k.impact && speed[drift]<=150.01f);
            const float before=magnitude(k.vel);
            pads[0].aim=0;
            pads[0].b=false;
            race.step(dt,pads);
            assert(magnitude(k.vel)<=before+(kEngineAcceleration-kPoweredDrag*before)*dt+.03f);
        }
        if (tilt) {
            assert(speed[0]-speed[1]>8 && direction[1]>direction[0]);
            if (tilt==22) assert(speed[1]>100 && speed[1]<125);
        } else assert(std::fabs(speed[0]-speed[1])<.01f);
    }
}

static std::vector<uint8_t> capture(Race& race,unsigned events=0) {
    pcm.clear();
    room=true;
    race.sfx(events);
    return pcm;
}

static void checkDrivingSounds() {
    Race host;
    startRace(host,arcade::Mode::Host);
    host.tick=1;
    auto& k=host.cars[1];
    k.throttle=true;
    k.vel={80,0};
    // Render the second player's actual decoded state through the client audio path.
    auto listen=[&](unsigned event=0,int blocks=1) {
        Race client;
        client.begin(arcade::Mode::Client,0);
        std::vector<uint8_t> result;
        for (int i=0;i<blocks;++i) {
            ++host.tick;
            arcade::Writer packet;
            host.encode(packet);
            arcade::Reader reader(packet.buf,packet.n);
            assert(client.decode(reader));
            result=capture(client,i==0 ? event<<4 : 0);
            assert(capture(client).empty());
        }
        return result;
    };
    const auto motor=listen();
    assert(!motor.empty());
    const auto peaks=std::minmax_element(motor.begin(),motor.end());
    assert(*peaks.second-*peaks.first>45);
    k.drift=true;
    assert(listen()==motor); // Pressing B alone has no tyre noise.
    k.slip=.4f;
    const auto sliding=listen(0,8);
    k.slip=0;
    const auto cruising=listen(0,8);
    assert(sliding!=cruising);
    k.boostTicks=110;
    const auto ignition=listen();
    assert(ignition!=motor && listen(0,8)!=cruising);
    k.boostTicks=0;
    k.onRail=true;
    assert(listen()!=motor);
    k.onRail=false;
    k.hitSpeed=12;
    const auto tap=listen(Race::Hit);
    k.hitSpeed=65;
    const auto crash=listen(Race::Hit);
    assert(tap!=motor && crash!=tap);
    k.hitSurface=Surface::Tyre;
    assert(listen(Race::Hit)!=crash);
    k.finish=host.tick;
    k.laps=host.circuit().laps;
    assert(listen().empty());
}

static void checkSlideControl() {
    Race r;
    startRace(r,arcade::Mode::Host);
    auto& k=r.cars[0];
    k.pos.x+=60;
    k.vel={76,0};
    PadInput pads[2];
    pads[0].a=true;
    pads[0].aim=12;
    for (int i=0;i<12;++i) r.step(dt,pads);
    // Pressing B must not step the turning radius: the line bends a little more, not twice as much.
    auto course=[](const Kart& car) { return std::atan2(car.vel.y,car.vel.x); };
    float before=course(k);
    r.step(dt,pads);
    const float grip=course(k)-before;
    pads[0].b=true;
    before=course(k);
    r.step(dt,pads);
    const float first=course(k)-before;
    assert(first>0 && first<grip*1.5f);
    const float flick=std::fabs(k.slip);
    assert(flick>.08f && flick<.3f);
    for (int i=0;i<25;++i) r.step(dt,pads);
    const float held=k.slip;
    assert(held>.2f && std::fabs(k.pos.y-r.circuit().nodes[0].center.y)<10);
    // Light opposite lock trims the slide without ending it.
    Race trim=r;
    PadInput light[2]={};
    light[0].a=light[0].b=true;
    light[0].aim=-6.5f;
    for (int i=0;i<15;++i) trim.step(dt,light);
    assert(trim.cars[0].slip>.25f*held && trim.cars[0].slip<held);
    // Full opposite lock flicks the tail across.
    Race flicked=r;
    light[0].aim=-22;
    for (int i=0;i<30;++i) flicked.step(dt,light);
    assert(flicked.cars[0].slip<-.15f);
    std::printf("Slide control: kick %.2f rad, held %.2f, trimmed %.2f, flicked %.2f\n",
                flick,held,trim.cars[0].slip,flicked.cars[0].slip);
}

static void checkWalls() {
    const Vec start=course(Track::CopperMill).nodes[0].center+Vec{40,0};
    Race r;
    PadInput pads[2];
    pads[0].a=true;
    // Head on: stopped by the drawn wall, with an impact event.
    startRace(r,arcade::Mode::Host);
    auto& k=r.cars[0];
    k.pos=start;
    k.heading=pi/2;
    k.vel={0,45};
    uint32_t events=0;
    for (int i=0;i<60;++i) events|=r.step(dt,pads)&15;
    assert(events&Race::Hit);
    assert(std::fabs(k.pos.y-start.y)<=r.circuit().nodes[0].halfWidth);
    // Glancing: the kart keeps most of its speed and is steered along the wall.
    startRace(r,arcade::Mode::Host);
    k.pos=start+Vec{0,10};
    k.heading=.2f;
    k.vel={78,15.9f};
    pads[0].a=true;
    for (int i=0;i<40;++i) r.step(dt,pads);
    std::printf("Wall: glancing exit speed %.1f, heading %.3f, y offset %.1f\n",magnitude(k.vel),k.heading,k.pos.y-start.y);
    assert(std::fabs(k.pos.y-start.y)<=r.circuit().nodes[0].halfWidth);
    assert(std::fabs(k.heading)<.2f && magnitude(k.vel)>50);
}
static void checkCoast() {
    Race race;
    PadInput pads[2]={};
    race.begin(arcade::Mode::Solo,0);
    pads[0].a=pads[0].b=true;
    pads[0].aCount=pads[0].bCount=255;
    race.prime(pads);
    for (int i=0;i<400;++i) race.step(dt,pads);
    assert(race.selecting && race.tick==0 && race.choices[0]==Track::CopperMill);
    pads[0].a=pads[0].b=false;
    race.step(dt,pads);
    ++pads[0].bCount;
    race.step(dt,pads);
    assert(race.selecting && race.choices[0]==Track::LowTideLight);
    checkSnapshot(race);
    ++pads[0].aCount;
    race.step(dt,pads);
    assert(!race.selecting && race.introTicks==kGridTicks);
    while (!race.cars[0].finish && race.tick<9000) follow(race,pads,1);
    assert(race.cars[0].finish && race.cars[0].laps==2);
    checkSnapshot(race);
    std::printf("Low Tide Light: two laps %.2fs\n",race.tick/60.f);

    // A 20-unit offset is legal on the home straight but hits the northern sea wall.
    const Course& coast=race.circuit();
    for (int i=0;i<2;++i) {
        startRace(race,arcade::Mode::Host,Track::LowTideLight);
        auto& k=race.cars[0];
        const Vec center=coast.nearestRoad(i ? Vec{310,79} : Vec{430,475}).center;
        k.pos=center+Vec{0,20};
        const Vec before=k.pos;
        race.step(dt,pads);
        assert(i ? k.pos.y<before.y-3 : std::fabs(k.pos.y-before.y)<.1f);
    }
    race.begin(arcade::Mode::Host,0);
    race.prime(pads);
    ++pads[1].bCount;
    ++pads[0].aCount;
    ++pads[1].aCount;
    assert(race.prepareStart(pads) && race.track==Track::CopperMill);
    assert(std::fabs(speedKmh(kEngineAcceleration/kPoweredDrag)-150.f)<.001f);
}
static void checkBurgers() {
    Race race;
    PadInput pads[2]={};
    pads[0].aCount=1; // Selection consumed the first press.
    for (Track track:{Track::CopperMill,Track::LowTideLight}) {
        Vec last;
        for (unsigned seed=0;seed<100;++seed) {
            startRace(race,arcade::Mode::Host,track,seed*2654435761u);
            const Vec pos=race.burgerPos;
            const Road road=race.circuit().nearestRoad(pos);
            assert(race.burgerActive && magnitude(pos-road.center)<road.halfWidth-5);
            assert(magnitude(pos-race.circuit().nodes[0].center)>41.99f);
            for (const Body& prop:race.props) assert(magnitude(pos-prop.pos)>=12.f);
            assert(magnitude(pos-last)>.01f);
            last=pos;
        }
        checkSnapshot(race);
        const Vec pos=race.burgerPos;
        // Both cars are in reach without touching each other. The nearer car takes it.
        race.cars[0].pos=pos+Vec{-5,0};
        race.cars[1].pos=pos+Vec{3.5f,0};
        race.cars[1].charge=.5f;
        race.step(dt,pads);
        assert(!race.burgerActive && !race.cars[0].bottles && race.cars[1].bottles==1);
        assert(race.cars[1].charge==.5f);
        race.step(dt,pads);
        assert(race.cars[1].bottles==1 && !race.burgerActive);
        startRace(race,arcade::Mode::Host,track,99*2654435761u);
        assert(magnitude(race.burgerPos-pos)==0);
        race.cars[0].pos=pos;
        race.cars[0].bottles=kMaxBottles;
        race.step(dt,pads);
        assert(race.burgerActive && race.cars[0].bottles==kMaxBottles);
        race.cars[0].bottles=1;
        race.step(dt,pads);
        assert(!race.burgerActive && race.cars[0].bottles==kMaxBottles);
    }
}

static void checkDriftCharge() {
    Race race;
    startRace(race,arcade::Mode::Host);
    Kart& k=race.cars[0];
    const Vec straight=k.pos+Vec{60,0};
    PadInput pads[2]={};
    pads[0].a=pads[0].b=true;
    // Repeat real driving steps on a clear stretch to isolate the charge curve from walls.
    auto driveAt=[&](float speed,float steering,int frames) {
        pads[0].aim=steering;
        for (int n=0;n<frames;++n) {
            k.pos=straight;
            k.heading=0;
            k.vel={speed,0};
            race.step(dt,pads);
        }
    };
    driveAt(80,0,120);
    driveAt(10,22,120);
    assert(k.charge==0 && !k.bottles);
    driveAt(80,22,95);
    assert(k.charge>.45f && k.charge<.55f);
    const float saved=k.charge;
    pads[0].b=false;
    driveAt(80,0,60);
    assert(k.charge==saved);
    pads[0].b=true;
    driveAt(80,22,100);
    assert(k.bottles==1 && k.charge<.1f);
    driveAt(80,22,190);
    assert(k.bottles==2);
    const float full=k.charge;
    driveAt(80,22,200);
    assert(k.bottles==2 && k.charge==full);
}

static void checkNitro() {
    Race race;
    startRace(race,arcade::Mode::Solo,Track::LowTideLight);
    Kart& k=race.cars[0];
    PadInput pads[2]={};
    pads[0].a=true;
    pads[0].aCount=254;
    k.bottles=2;
    while (race.introTicks) race.step(dt,pads);
    auto step=[&]{race.step(dt,pads);};
    step();
    assert(k.vel.x>0 && k.bottles==2 && !k.boostTicks);
    ++pads[0].aCount;
    for (int n=0;n<19;++n) step();
    ++pads[0].aCount; // Wrap to zero. Late second press becomes a new first press.
    step();
    assert(!k.boostTicks && k.bottles==2);
    pads[0].a=false;
    for (int n=0;n<17;++n) step();
    k.pos=race.circuit().nodes[0].center-Vec{290,0};
    k.section=race.circuit().nearestRoad(k.pos).section;
    k.vel={kEngineAcceleration/kPoweredDrag,0};
    ++pads[0].aCount; // Exactly 18 ticks since the last press.
    step();
    assert(k.bottles==1 && k.boostTicks==119);
    checkSnapshot(race);
    pads[0].aCount+=2;
    for (int n=1;n<120;++n) {
        step();
        assert(k.boostTicks==119-n && k.bottles==1);
    }
    const float peak=speedKmh(magnitude(k.vel));
    assert(peak>=185 && peak<=195);
    step();
    assert(speedKmh(magnitude(k.vel))<peak);
    pads[0].aCount+=2; // Two taps coalesced into a single remote input update.
    pads[0].a=pads[0].b=true;
    pads[0].aim=16;
    step();
    assert(k.drift && k.slip>0 && k.boostTicks==119 && k.bottles==0);
    std::printf("Nitro: 120 ticks, %.1f km/h off throttle, 18-tick double tap\n",peak);
}

int main() {
    checkCornerSpeed();
    checkDrivingSounds();
    checkBurgers();
    checkDriftCharge();
    checkNitro();
    checkCoast();
    checkDriftExit();
    checkSlideControl();
    checkWalls();
    Race race;
    PadInput pads[2];
    startRace(race,arcade::Mode::Solo);
    const Vec grid=race.cars[0].pos;
    pads[0].stickX=pads[0].stickY=100;
    pads[0].b=pads[0].a=true;
    race.prime(pads);
    assert(race.cars[0].drift);
    assert(race.introTicks==330);
    while (race.introTicks) race.step(dt,pads);
    auto& k=race.cars[0];
    assert(k.pos.x==grid.x && k.pos.y==grid.y && k.heading==0 && race.tick==0 && k.drift);
    race.step(dt,pads);
    assert(k.drift && k.vel.x>0 && k.heading==0);
    pads[0].b=false;
    assert(turningRadius(12,false)<turningRadius(76,false));
    assert(turningRadius(76,true)<turningRadius(76,false));
    pads[0].a=true;
    for (int n=0;n<45;++n) race.step(dt,pads);
    assert(k.pos.x>grid.x+9 && k.heading==0);
    pads[0].b=true;
    pads[0].aim=22;
    float previous=k.heading;
    assert(race.step(dt,pads)&Race::Slide);
    assert(k.drift && k.heading>previous && std::atan2(k.vel.y,k.vel.x)<k.heading);
    pads[0].aim=0;
    previous=k.heading;
    pads[0].b=false;
    pads[0].a=false;
    float speed=k.vel.dot(k.vel);
    race.step(dt,pads);
    assert(std::fabs(k.heading-previous)<.01f && !k.drift && k.vel.dot(k.vel)<speed);
    startRace(race,arcade::Mode::Solo);
    pads[0].a=true;
    // Start the steering-only run on the centreline, ahead of the parked kart.
    k.pos = race.circuit().nodes[0].center + Vec{18,0};
    k.section = race.circuit().nearestRoad(k.pos).section;
    const float straightY = k.pos.y;
    for (int n=0;n<650 && k.pos.x<470;++n) {
        pads[0].aim=n%2 ? 3.9f : -3.9f;
        race.step(dt,pads);
        assert(k.heading==0 && k.pos.y==straightY && !k.impact);
    }
    assert(k.pos.x>=470);
    pads[0]={};
    for (int j=0;j<2;++j) {
        startRace(race,arcade::Mode::Solo);
        while (race.introTicks) race.step(dt,pads);
        Body& prop=race.props[j];
        prop.pos=grid+Vec{55,0};
        Vec initial=prop.pos;
        k.pos=prop.pos-Vec{7,0}; k.vel={45,0};
        uint32_t events=0;
        for (int n=0;n<8;++n) events|=race.step(dt,pads);
        assert((events&Race::Hit) && prop.pos.x>initial.x+1 && k.vel.x<40);
        checkSnapshot(race);
    }
    for (auto mode : {arcade::Mode::Host, arcade::Mode::Solo}) {
        startRace(race,mode);
        while (race.introTicks) race.step(dt,pads);
        race.cars[1].pos=k.pos+Vec{5.8f,0};
        k.vel={32,0};
        const unsigned bump=race.step(dt,pads);
        assert((bump&Race::Hit) && ((bump>>4)&Race::Hit));
        assert(race.cars[1].vel.x>10 && k.vel.x<25);
    }
    startRace(race,arcade::Mode::Solo);
    bool warned=false;
    while (race.tick<1800 && k.laps>=0) {
        follow(race,pads,-1);
        warned|=k.wrongWay;
    }
    assert(warned && k.laps==-1 && !k.finish);
    // Complete a whole wrong-way lap, then turn around and earn back the distance.
    while (race.tick<4000 && k.laps>-2) follow(race,pads,-1);
    assert(k.laps==-2 && !k.finish);
    while (race.tick<12000 && !k.finish) follow(race,pads,1);
    assert(k.finish && race.phase()==arcade::MatchPhase::RoundEnd);
    checkSnapshot(race);
    startRace(race,arcade::Mode::Solo);
    while (!k.finish && race.tick<6000) follow(race,pads,1);
    assert(k.finish && k.laps==3 && !race.cars[1].finish);
    const uint32_t finish=k.finish;
    assert(race.phase()==arcade::MatchPhase::RoundEnd);
    pads[1].a = true;
    pads[1].aCount = 2;
    for (uint32_t i=0;i<kFinishTicks;++i) race.step(dt,pads);
    assert(race.phase()==arcade::MatchPhase::MatchEnd && !race.cars[1].finish);
    assert(!race.cars[1].throttle);
    race.step(dt,pads);
    assert(race.tick==finish+kFinishTicks);
    checkSnapshot(race);
    std::printf("Copper Mill: three laps %.2fs, wheel, coast, slide, collisions, reverse lap and snapshot passed\n",finish/60.f);
}

