#pragma once
#include <stdint.h>

namespace hwy {
struct Vec {
    float x, y;
    constexpr Vec(float x=0, float y=0) : x(x), y(y) {}
    Vec operator+(Vec b) const { return {x+b.x, y+b.y}; }
    Vec operator-(Vec b) const { return {x-b.x, y-b.y}; }
    Vec operator*(float scale) const { return {x*scale, y*scale}; }
    float dot(Vec b) const { return x*b.x+y*b.y; }
};
struct Road {
    Vec center, tangent;
    float section; // Continuous section index, zero at the timing line.
    float halfWidth;
};
enum class Track : uint8_t { CopperMill, LowTideLight, Count };
struct CourseNode { Vec center; float halfWidth; };
struct Course {
    const char* name;
    int width, height, laps;
    const CourseNode* nodes;
    int sections;
    Vec props[5];
    Road nearestRoad(Vec position) const;
};
const Course& course(Track track);
}

