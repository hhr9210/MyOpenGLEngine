#ifndef LOG_H
#define LOG_H

#include <string>
#include <vector>

// Minimal thread-safe logger with an in-memory ring buffer for the editor panel.
namespace Log {

enum class Level { Info, Warn, Error };

struct Entry {
    Level level = Level::Info;
    std::string text;
};

void Write(Level level, const std::string& message);

inline void Info(const std::string& m)  { Write(Level::Info, m); }
inline void Warn(const std::string& m)  { Write(Level::Warn, m); }
inline void Error(const std::string& m) { Write(Level::Error, m); }

// Thread-safe copy of the buffered entries (oldest first).
std::vector<Entry> Snapshot();

void Clear();

} // namespace Log

#endif
