#include "ResourceManager.h"
#include "TextureCache.h"

TextureHandle ResourceManager::LoadTexture(const std::string& path, bool srgb) {
    TextureHandle h;
    h.id = TextureCache::Load(path, srgb);
    return h;
}

CubemapHandle ResourceManager::LoadCubemap(const std::vector<std::string>& faces) {
    CubemapHandle h;
    h.id = TextureCache::LoadCubemap(faces);
    return h;
}
