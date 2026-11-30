#include "AssetManager.h"
#include "Model.h"
#include "PathUtil.h"

#include <chrono>
#include <future>
#include <map>
#include <utility>
#include <vector>

namespace {

struct PendingModel {
    std::string key;
    std::future<ModelSource> future;
};

std::map<std::string, std::shared_ptr<Model>>& Cache() {
    static std::map<std::string, std::shared_ptr<Model>> cache;
    return cache;
}

std::vector<PendingModel>& Pending() {
    static std::vector<PendingModel> pending;
    return pending;
}

std::vector<std::pair<std::string, std::shared_ptr<Model>>>& ReadyQueue() {
    static std::vector<std::pair<std::string, std::shared_ptr<Model>>> ready;
    return ready;
}

std::string Key(const std::string& path) {
    return PathUtil::Resolve(path);
}

} // namespace

std::shared_ptr<Model> AssetManager::LoadModel(const std::string& path) {
    if (path.empty()) return nullptr;

    const std::string key = Key(path);
    auto it = Cache().find(key);
    if (it != Cache().end())
        return it->second;

    ModelSource source = Model::Parse(key);
    auto model = std::make_shared<Model>(source);
    if (model->Meshes().empty())
        return nullptr;

    Cache()[key] = model;
    return model;
}

void AssetManager::RequestModel(const std::string& path) {
    if (path.empty()) return;

    const std::string key = Key(path);
    if (Cache().count(key) || IsPending(key))
        return;

    PendingModel pending;
    pending.key = key;
    pending.future = std::async(std::launch::async, [key]() {
        return Model::Parse(key);
    });
    Pending().push_back(std::move(pending));
}

void AssetManager::Poll() {
    auto& pending = Pending();
    for (auto it = pending.begin(); it != pending.end();) {
        if (it->future.wait_for(std::chrono::seconds(0)) != std::future_status::ready) {
            ++it;
            continue;
        }

        ModelSource source = it->future.get();
        if (!source.meshes.empty()) {
            auto model = std::make_shared<Model>(source);
            Cache()[it->key] = model;
            ReadyQueue().push_back({ it->key, model });
        }
        it = pending.erase(it);
    }
}

std::shared_ptr<Model> AssetManager::TakeReady(std::string& pathOut) {
    if (ReadyQueue().empty())
        return nullptr;

    auto entry = ReadyQueue().front();
    ReadyQueue().erase(ReadyQueue().begin());
    pathOut = entry.first;
    return entry.second;
}

bool AssetManager::IsPending(const std::string& path) {
    const std::string key = Key(path);
    for (const PendingModel& p : Pending())
        if (p.key == key) return true;
    return false;
}

void AssetManager::ClearCache() {
    Cache().clear();
}
