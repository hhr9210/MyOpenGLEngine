#include "HotReload.h"
#include "Log.h"
#include "TextureCache.h"
#include "PathUtil.h"

#include <algorithm>
#include <cctype>

bool HotReload::FileTime(const std::filesystem::path& path, std::filesystem::file_time_type& out) {
    // last_write_time already fails for missing files; a separate exists() call
    // would double the syscall count on every poll.
    std::error_code ec;
    out = std::filesystem::last_write_time(path, ec);
    return !ec;
}

void HotReload::WatchShader(Shader* shader, const std::string& vsPath, const std::string& fsPath) {
    if (!shader) return;
    ShaderWatch w;
    w.shader = shader;
    w.vsPath = vsPath;
    w.fsPath = fsPath;
    w.vsAbs = PathUtil::Resolve(vsPath);
    w.fsAbs = PathUtil::Resolve(fsPath);
    w.hasTime = FileTime(w.vsAbs, w.vsTime) && FileTime(w.fsAbs, w.fsTime);
    shaders.push_back(std::move(w));
}

void HotReload::WatchTexturePath(const std::string& path) {
    if (path.empty()) return;
    for (auto& t : textures)
        if (t.path == path) return;
    TextureWatch w;
    w.path = path;
    w.abs = PathUtil::Resolve(path);
    w.hasTime = FileTime(w.abs, w.time);
    textures.push_back(std::move(w));
}

void HotReload::WatchShaderDirectory(const std::string& dir) {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path root = PathUtil::Resolve(dir);
    if (!fs::exists(root, ec)) return;
    // Directory watching is handled by explicit WatchShader registrations from Renderer.
    (void)root;
}

void HotReload::WatchTextureDirectory(const std::string& dir) {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::path root = PathUtil::Resolve(dir);
    if (!fs::exists(root, ec)) return;
    for (auto& ent : fs::recursive_directory_iterator(root, ec)) {
        if (!ent.is_regular_file(ec)) continue;
        auto ext = ent.path().extension().string();
        for (char& c : ext) c = (char)tolower(c);
        if (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".tga" || ext == ".bmp") {
            WatchTexturePath(PathUtil::MakeRelative(ent.path().string()));
        }
    }
}

bool HotReload::Update(float dt) {
    accum += dt;
    if (accum < interval) return false;
    accum = 0.0f;

    bool any = false;

    for (auto& w : shaders) {
        std::filesystem::file_time_type vsT{}, fsT{};
        bool vsOk = FileTime(w.vsAbs, vsT);
        bool fsOk = FileTime(w.fsAbs, fsT);
        if (!vsOk || !fsOk) continue;

        bool changed = !w.hasTime || vsT != w.vsTime || fsT != w.fsTime;
        w.vsTime = vsT;
        w.fsTime = fsT;
        w.hasTime = true;
        if (!changed) continue;

        if (w.shader->Reload()) {
            any = true;
            lastMessage = "Reloaded shader: " + w.vsPath;
            Log::Info(lastMessage);
        } else {
            lastMessage = "Shader reload FAILED: " + w.vsPath;
            Log::Error(lastMessage);
        }
    }

    // Texture edits are rare, and a project can watch hundreds of images, so
    // only inspect a slice of the list each poll (round-robin).
    const size_t count = textures.size();
    const size_t budget = std::min<size_t>(count, 64);
    for (size_t i = 0; i < budget; ++i) {
        TextureWatch& w = textures[(textureCursor + i) % count];
        std::filesystem::file_time_type t{};
        if (!FileTime(w.abs, t)) continue;
        bool changed = !w.hasTime || t != w.time;
        w.time = t;
        w.hasTime = true;
        if (!changed) continue;

        if (TextureCache::Reload(w.path)) {
            any = true;
            lastMessage = "Reloaded texture: " + w.path;
            Log::Info(lastMessage);
        }
    }
    if (count > 0)
        textureCursor = (textureCursor + budget) % count;

    return any;
}

