#ifndef ASSET_MANAGER_H
#define ASSET_MANAGER_H

#include <memory>
#include <string>

class Model;

// Path-keyed model cache plus a background parse queue.
// GPU upload always happens on the thread that calls Poll() (the render thread).
class AssetManager {
public:
    // Synchronous load with caching. Requires a current GL context.
    static std::shared_ptr<Model> LoadModel(const std::string& path);

    // Kick off assimp parsing on a worker thread. Call Poll() each frame.
    static void RequestModel(const std::string& path);

    // Upload any finished parses (call once per frame on the render thread).
    static void Poll();

    // Pop one uploaded model; returns nullptr when nothing is ready.
    static std::shared_ptr<Model> TakeReady(std::string& pathOut);

    static bool IsPending(const std::string& path);

    static void ClearCache();
};

#endif
