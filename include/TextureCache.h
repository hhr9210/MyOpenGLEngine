#ifndef TEXTURE_CACHE_H
#define TEXTURE_CACHE_H

#include <cstddef>
#include <set>
#include <string>
#include <vector>

// Shared GPU texture cache. Loads once per path, hot-reloads in place, and can
// evict anything the scene no longer references.
class TextureCache {
public:
    // `srgb` selects an sRGB internal format (albedo/diffuse) instead of linear
    // (normal / roughness / metallic / AO / height).
    static unsigned int Load(const std::string& path, bool srgb = false);
    static unsigned int LoadCubemap(const std::vector<std::string>& faces);
    // Re-upload image into the existing GL texture id (handles stay valid).
    static bool Reload(const std::string& path);

    // Delete every cached texture whose GL id is not in `keep`.
    static void CollectGarbage(const std::set<unsigned int>& keep);
    static size_t Count();
};

#endif
