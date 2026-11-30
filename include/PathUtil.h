#ifndef PATH_UTIL_H
#define PATH_UTIL_H

#include <string>
#include <filesystem>
#include <algorithm>
#include <cctype>

namespace PathUtil {

inline std::filesystem::path& ProjectRoot() {
    static std::filesystem::path root;
    static bool initialized = false;
    if (!initialized) {
        namespace fs = std::filesystem;
        fs::path cwd = fs::current_path();
        // Prefer cwd if it already looks like the project root
        if (fs::exists(cwd / "Resource") && fs::exists(cwd / "shaders")) {
            root = cwd;
        } else if (fs::exists(cwd / ".." / "Resource") && fs::exists(cwd / ".." / "shaders")) {
            root = (cwd / "..").lexically_normal();
        } else {
            root = cwd; // fallback
        }
        initialized = true;
    }
    return root;
}

inline void SetProjectRoot(const std::filesystem::path& path) {
    ProjectRoot() = path.lexically_normal();
}

inline std::string NormalizeSlashes(std::string path) {
    std::replace(path.begin(), path.end(), '\\', '/');
    return path;
}

// Extract "Resource/..." or "shaders/..." / "scene/..." from absolute or mixed paths
inline std::string StripToProjectRelative(const std::string& input) {
    if (input.empty()) return input;
    std::string normalized = NormalizeSlashes(input);

    auto findAnchor = [&](const char* anchor) -> std::string {
        std::string lower = normalized;
        std::transform(lower.begin(), lower.end(), lower.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        std::string needle = anchor;
        std::transform(needle.begin(), needle.end(), needle.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        size_t pos = lower.find(needle);
        if (pos != std::string::npos)
            return normalized.substr(pos);
        return "";
    };

    for (const char* anchor : {"Resource/", "shaders/", "scene/"}) {
        std::string hit = findAnchor(anchor);
        if (!hit.empty()) return hit;
    }

    // Already relative-looking
    if (normalized.find(':') == std::string::npos)
        return normalized;

    return normalized; // last resort keep as-is
}

inline std::string MakeRelative(const std::string& input) {
    if (input.empty()) return input;
    namespace fs = std::filesystem;

    std::string stripped = StripToProjectRelative(input);
    fs::path p(stripped);
    if (p.is_relative())
        return NormalizeSlashes(p.generic_string());

    std::error_code ec;
    fs::path rel = fs::relative(p, ProjectRoot(), ec);
    if (!ec)
        return NormalizeSlashes(rel.generic_string());

    return NormalizeSlashes(stripped);
}

// Resolve a stored path to an absolute filesystem path for loading
inline std::string Resolve(const std::string& stored) {
    if (stored.empty()) return stored;
    namespace fs = std::filesystem;

    std::string relative = MakeRelative(stored);
    fs::path p(relative);
    if (p.is_absolute())
        return NormalizeSlashes(p.lexically_normal().string());

    fs::path resolved = (ProjectRoot() / p).lexically_normal();
    if (fs::exists(resolved))
        return NormalizeSlashes(resolved.string());

    // Fallback: try cwd-relative (build tree copies)
    if (fs::exists(p))
        return NormalizeSlashes(fs::absolute(p).lexically_normal().string());

    return NormalizeSlashes(resolved.string());
}

} // namespace PathUtil

#endif
