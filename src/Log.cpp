#include "Log.h"

#include <cstdio>
#include <deque>
#include <mutex>

namespace {
std::mutex g_Mutex;
std::deque<Log::Entry> g_Entries;
constexpr size_t kMaxEntries = 512;
}

void Log::Write(Level level, const std::string& message) {
    const char* tag = (level == Level::Error) ? "[ERROR] "
                    : (level == Level::Warn)  ? "[WARN]  "
                                              : "[INFO]  ";

    // Console output stays useful when running outside the editor.
    std::fputs(tag, stdout);
    std::fputs(message.c_str(), stdout);
    std::fputc('\n', stdout);
    std::fflush(stdout); // keep redirected logs usable (CI / crash reports)

    std::lock_guard<std::mutex> lock(g_Mutex);
    g_Entries.push_back(Entry{ level, message });
    while (g_Entries.size() > kMaxEntries)
        g_Entries.pop_front();
}

std::vector<Log::Entry> Log::Snapshot() {
    std::lock_guard<std::mutex> lock(g_Mutex);
    return std::vector<Entry>(g_Entries.begin(), g_Entries.end());
}

void Log::Clear() {
    std::lock_guard<std::mutex> lock(g_Mutex);
    g_Entries.clear();
}
