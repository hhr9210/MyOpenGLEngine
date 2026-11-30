#include "TextureCache.h"
#include "Log.h"
#include "PathUtil.h"

#include <glad/glad.h>
#include <chrono>
#include <map>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

namespace {

struct Entry {
    unsigned int id = 0;
    bool srgb = false;
};

std::map<std::string, Entry> g_Cache;
std::map<std::string, double> g_FailedAt; // retry cooldown for missing files

double NowSeconds() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

std::string CacheKey(const std::string& path, const std::string& resolved) {
    std::string key = PathUtil::MakeRelative(path);
    return key.empty() ? resolved : key;
}

GLenum InternalFormat(int channels, bool srgb) {
    if (channels == 1) return GL_RED;
    if (srgb) return (channels == 4) ? GL_SRGB8_ALPHA8 : GL_SRGB8;
    return (channels == 4) ? GL_RGBA : GL_RGB;
}

GLenum PixelFormat(int channels) {
    if (channels == 1) return GL_RED;
    if (channels == 4) return GL_RGBA;
    return GL_RGB;
}

void UploadImage(unsigned int id, const std::string& resolved, bool srgb) {
    int width = 0, height = 0, channels = 0;
    unsigned char* data = stbi_load(resolved.c_str(), &width, &height, &channels, 0);
    if (!data) {
        Log::Error("Texture failed to load: " + resolved);
        return;
    }

    glBindTexture(GL_TEXTURE_2D, id);
    glTexImage2D(GL_TEXTURE_2D, 0, InternalFormat(channels, srgb), width, height, 0,
                 PixelFormat(channels), GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    stbi_image_free(data);
}

} // namespace

unsigned int TextureCache::Load(const std::string& path, bool srgb) {
    if (path.empty()) return 0;

    const std::string resolved = PathUtil::Resolve(path);
    const std::string key = CacheKey(path, resolved);

    auto it = g_Cache.find(key);
    if (it != g_Cache.end())
        return it->second.id;
    auto it2 = g_Cache.find(resolved);
    if (it2 != g_Cache.end())
        return it2->second.id;

    // Don't hammer the disk for a file that just failed; retry after a while so
    // fixing the asset on disk works without restarting.
    auto fail = g_FailedAt.find(key);
    if (fail != g_FailedAt.end()) {
        if (NowSeconds() - fail->second < 2.0) return 0;
        g_FailedAt.erase(fail);
    }

    unsigned int textureID = 0;
    glGenTextures(1, &textureID);
    UploadImage(textureID, resolved, srgb);

    // Verify the upload actually happened (id is valid but untextured on failure).
    glBindTexture(GL_TEXTURE_2D, textureID);
    GLint width = 0;
    glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
    if (width <= 0) {
        glDeleteTextures(1, &textureID);
        g_FailedAt[key] = NowSeconds();
        return 0;
    }

    g_Cache[key] = Entry{ textureID, srgb };
    return textureID;
}

bool TextureCache::Reload(const std::string& path) {
    if (path.empty()) return false;

    const std::string resolved = PathUtil::Resolve(path);
    const std::string key = CacheKey(path, resolved);

    auto it = g_Cache.find(key);
    if (it == g_Cache.end())
        it = g_Cache.find(resolved);
    if (it == g_Cache.end() || it->second.id == 0)
        return false;

    UploadImage(it->second.id, resolved, it->second.srgb);
    return true;
}

unsigned int TextureCache::LoadCubemap(const std::vector<std::string>& faces) {
    unsigned int textureID = 0;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_CUBE_MAP, textureID);

    int width = 0, height = 0, channels = 0;
    for (unsigned int i = 0; i < faces.size(); i++) {
        const std::string resolved = PathUtil::Resolve(faces[i]);
        unsigned char* data = stbi_load(resolved.c_str(), &width, &height, &channels, 0);
        if (data) {
            glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0,
                         (channels == 4) ? GL_RGBA : GL_RGB,
                         width, height, 0, PixelFormat(channels), GL_UNSIGNED_BYTE, data);
            stbi_image_free(data);
        } else {
            Log::Error("Cubemap face failed to load: " + resolved);
        }
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);

    return textureID;
}

void TextureCache::CollectGarbage(const std::set<unsigned int>& keep) {
    for (auto it = g_Cache.begin(); it != g_Cache.end();) {
        if (keep.count(it->second.id) == 0) {
            if (it->second.id)
                glDeleteTextures(1, &it->second.id);
            it = g_Cache.erase(it);
        } else {
            ++it;
        }
    }
}

size_t TextureCache::Count() {
    size_t n = 0;
    for (const auto& kv : g_Cache)
        if (kv.second.id) ++n;
    return n;
}
