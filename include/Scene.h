#ifndef SCENE_H
#define SCENE_H

#include "Components.h"
#include <set>
#include <unordered_map>
#include <vector>
#include <string>

struct SceneGlobals {
    float ambientIntensity = 0.082f;
    float exposure = 1.0f;
    float gamma = 2.2f;
    bool useACES = true;
    bool bloom = true;
    bool fxaa = true;
    bool taa = true;
    float taaFeedback = 0.9f;
    float bloomThreshold = 0.1f;
    float bloomIntensity = 0.05f;
    int bloomBlurIterations = 3;

    bool showGrid = true;
    int debugView = 0; // 0 off, 1 normals, 2 depth, 3 SSAO, 4 HDR colour
    float renderScale = 1.0f; // 0.5 - 1.0 internal resolution multiplier

    bool ssao = true;
    float ssaoRadius = 0.5f;
    float ssaoBias = 0.025f;
    float ssaoStrength = 1.0f;
    int ssaoKernelSize = 32;

    // Screen-space reflections
    bool ssr = true;
    float ssrIntensity = 0.85f;
    float ssrMaxDistance = 40.0f;
    float ssrThickness = 0.55f; // slightly thicker → fewer missed crossings / bands
    int ssrMaxSteps = 48;

    int csmCascades = 4;
    float csmLambda = 0.75f;
    float csmMaxDistance = 100.0f;
    float csmBias = 0.005f;
    bool csmShowCascades = false;
};

class Scene {
public:
    std::vector<Entity> entities;
    Entity selected = NullEntity;
    std::string currentPath;
    SceneGlobals globals;

    std::unordered_map<Entity, NameComponent> names;
    std::unordered_map<Entity, Transform> transforms;
    std::unordered_map<Entity, Hierarchy> hierarchies;
    std::unordered_map<Entity, MeshComponent> meshes;
    std::unordered_map<Entity, MaterialComponent> materials;
    std::unordered_map<Entity, LightComponent> lights;

    Entity CreateEntity(const std::string& name);
    void DestroyEntity(Entity e);
    void Clear();

    bool HasMesh(Entity e) const { return meshes.count(e) > 0; }
    bool HasMaterial(Entity e) const { return materials.count(e) > 0; }
    bool HasLight(Entity e) const { return lights.count(e) > 0; }
    bool Valid(Entity e) const;

    NameComponent& Name(Entity e) { return names.at(e); }
    Transform& Xform(Entity e) { return transforms.at(e); }
    const Transform& Xform(Entity e) const { return transforms.at(e); }

    // ---- Hierarchy ----
    Entity Parent(Entity e) const;
    const std::vector<Entity>& Children(Entity e) const;
    bool IsAncestorOf(Entity ancestor, Entity descendant) const;
    // keepWorld: preserve world pose when reparenting (decomposes into new local TRS)
    bool SetParent(Entity child, Entity newParent, bool keepWorld = true);
    void CollectRoots(std::vector<Entity>& out) const;

    glm::mat4 LocalMatrix(Entity e) const;
    glm::mat4 WorldMatrix(Entity e) const;
    glm::vec3 WorldPosition(Entity e) const;
    void SetWorldPosition(Entity e, const glm::vec3& worldPos);

    Entity AddMeshEntity(const std::string& name, MeshType mesh, const glm::vec3& pos,
                         const glm::vec3& scale = glm::vec3(1.0f));
    Entity AddLightEntity(const std::string& name, LightType light, const glm::vec3& pos);
    Entity AddEmptyEntity(const std::string& name, const glm::vec3& pos = glm::vec3(0.0f));

    void New();
    void CreateDefaultDemo();

    // Text serialisation (used by save/load and by undo snapshots).
    std::string Serialize() const;
    bool Deserialize(const std::string& text);

    bool Save(const std::string& path);
    bool Load(const std::string& path);

    // All texture GL ids referenced by this scene (materials + loaded models).
    void CollectTextureIds(std::set<unsigned int>& out) const;

private:
    Entity nextId = 1;
    static std::vector<Entity> s_emptyChildren;

    void DetachFromParent(Entity e);
    void AttachChild(Entity parent, Entity child);
    static bool DecomposeTRS(const glm::mat4& m, glm::vec3& pos, glm::vec3& eulerDeg, glm::vec3& scale);
};

#endif
