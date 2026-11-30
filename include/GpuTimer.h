#ifndef GPU_TIMER_H
#define GPU_TIMER_H

#include <glad/glad.h>

// Single-pass GPU timer using GL_TIME_ELAPSED. Results are read one or more
// frames later so the CPU never stalls; if a result isn't ready we skip that
// frame instead of blocking.
class GpuTimer {
public:
    GpuTimer() = default;
    GpuTimer(const GpuTimer&) = delete;
    GpuTimer& operator=(const GpuTimer&) = delete;

    ~GpuTimer() {
        if (query) glDeleteQueries(1, &query);
    }

    // Returns false when timing must be skipped this frame.
    bool Begin() {
        if (!query) glGenQueries(1, &query);

        if (pending) {
            GLuint available = 0;
            glGetQueryObjectuiv(query, GL_QUERY_RESULT_AVAILABLE, &available);
            if (!available) return false;

            GLuint64 elapsed = 0;
            glGetQueryObjectui64v(query, GL_QUERY_RESULT, &elapsed);
            milliseconds = static_cast<float>(elapsed) / 1.0e6f;
            pending = false;
        }

        glBeginQuery(GL_TIME_ELAPSED, query);
        active = true;
        return true;
    }

    void End() {
        if (!active) return;
        glEndQuery(GL_TIME_ELAPSED);
        active = false;
        pending = true;
    }

    float Milliseconds() const { return milliseconds; }
    bool HasResult() const { return milliseconds > 0.0f; }

private:
    unsigned int query = 0;
    bool active = false;
    bool pending = false;
    float milliseconds = 0.0f;
};

#endif
