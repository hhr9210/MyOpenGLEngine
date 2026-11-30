#ifndef HOT_RELOAD_H
#define HOT_RELOAD_H

#include "Shader.h"
#include <filesystem>
#include <string>
#include <vector>

// Polls watched shader / texture files and reloads GPU resources in-place.
class HotReload {
public:
    void WatchShader(Shader* shader, const std::string& vsPath, const std::string& fsPath);
    void WatchTexturePath(const std::string& path);
    void WatchShaderDirectory(const std::string& dir);
    void WatchTextureDirectory(const std::string& dir);

    // Call once per frame. Returns true if anything reloaded.
    bool Update(float dt);

    const std::string& LastMessage() const { return lastMessage; }

private:
    struct ShaderWatch {
        Shader* shader = nullptr;
        std::string vsPath;
        std::string fsPath;
        std::filesystem::path vsAbs;
        std::filesystem::path fsAbs;
        std::filesystem::file_time_type vsTime{};
        std::filesystem::file_time_type fsTime{};
        bool hasTime = false;
    };
    struct TextureWatch {
        std::string path;
        std::filesystem::path abs;
        std::filesystem::file_time_type time{};
        bool hasTime = false;
    };

    std::vector<ShaderWatch> shaders;
    std::vector<TextureWatch> textures;
    size_t textureCursor = 0;
    float accum = 0.0f;
    float interval = 0.6f;
    std::string lastMessage;

    // Paths are resolved once at watch time; polling only does a stat on the
    // stored absolute path (PathUtil::Resolve walks the filesystem and is far
    // too slow to call per file per poll).
    static bool FileTime(const std::filesystem::path& path, std::filesystem::file_time_type& out);
};

#endif

