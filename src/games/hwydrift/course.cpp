#include "games/hwydrift/course.h"
#include <cmath>

namespace hwy {
namespace {
constexpr CourseNode mill[] = {
#include "course_data.inc"
};
constexpr CourseNode coast[] = {
#include "coast_course.inc"
};
constexpr Course courses[] = {
    {"COPPER MILL",600,338,3,mill,sizeof(mill)/sizeof(*mill)-1,
     {{425,272},{550,175},{365,194},{220,92},{90,188}}},
    {"LOW TIDE LIGHT",1024,548,2,coast,sizeof(coast)/sizeof(*coast)-1,
     {{581,495},{854,453},{596,148},{982,195},{115,267}}}
};
static_assert(sizeof(courses)/sizeof(*courses)==int(Track::Count),"Missing course");
}
const Course& course(Track track) { return courses[int(track)]; }
Road Course::nearestRoad(Vec p) const {
    Road result{};
    float best = 1e9f;
    for (int i=0; i<sections; ++i) {
        const Vec offset = p-nodes[i].center;
        // Bound expensive projections once a nearby segment has been found.
        if (best<1600 && (std::fabs(offset.x)>56 || std::fabs(offset.y)>56)) continue;
        const Vec axis = nodes[i+1].center-nodes[i].center;
        const float len2 = axis.dot(axis);
        const float t = std::fmax(0.f, std::fmin(1.f, offset.dot(axis)/len2));
        const Vec center = nodes[i].center+axis*t;
        const Vec delta = p-center;
        const float d2 = delta.dot(delta);
        if (d2 < best) {
            best = d2;
            result = {center, axis, i+t, nodes[i].halfWidth+t*(nodes[i+1].halfWidth-nodes[i].halfWidth)};
        }
    }
    result.tangent = result.tangent*(1.f/std::sqrt(result.tangent.dot(result.tangent)));
    if (result.section>=sections) result.section=0;
    return result;
}
}

