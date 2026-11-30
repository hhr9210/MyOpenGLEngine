#ifndef RENDER_STATS_H
#define RENDER_STATS_H

#include <string>
#include <vector>

// Per-frame counters. The engine is single-threaded around the GL context, so
// plain globals are enough; Renderer resets these at the start of every frame.
namespace RenderStats {

inline int drawCalls = 0;
inline int triangles = 0;

struct PassTiming {
    std::string name;
    float ms = 0.0f;
};

// Sorted descending (most expensive first), refreshed once per frame.
inline std::vector<PassTiming> passTimings;

inline void Reset() {
    drawCalls = 0;
    triangles = 0;
}

inline void AddDraw(int tris) {
    ++drawCalls;
    triangles += tris;
}

inline void SetPassTimings(std::vector<PassTiming> timings) {
    passTimings = std::move(timings);
}

} // namespace RenderStats

#endif
