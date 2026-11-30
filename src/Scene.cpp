#include "Scene.h"
#include "AssetManager.h"
#include "Log.h"
#include "PathUtil.h"
#include "ResourceManager.h"
#include "stb_image.h"

#include <fstream>
#include <sstream>
#include <algorithm>
#include <cmath>
#include <set>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/matrix_decompose.hpp>

std::vector<Entity> Scene::s_emptyChildren;

Entity Scene::CreateEntity(const std::string& name) {
    Entity e = nextId++;
    entities.push_back(e);
    names[e] = NameComponent{ name };
    transforms[e] = Transform{};
    hierarchies[e] = Hierarchy{};
    return e;
}

void Scene::DestroyEntity(Entity e) {
    if (!Valid(e)) return;

    // Reparent children to this entity's parent (keep world pose)
    Entity oldParent = Parent(e);
    std::vector<Entity> kids = Children(e); // copy
    for (Entity c : kids)
        SetParent(c, oldParent, true);

    DetachFromParent(e);
    entities.erase(std::remove(entities.begin(), entities.end(), e), entities.end());
    names.erase(e);
    transforms.erase(e);
    hierarchies.erase(e);
    meshes.erase(e);
    materials.erase(e);
    lights.erase(e);
    if (selected == e) selected = NullEntity;
}

void Scene::Clear() {
    entities.clear();
    names.clear();
    transforms.clear();
    hierarchies.clear();
    meshes.clear();
    materials.clear();
    lights.clear();
    selected = NullEntity;
    nextId = 1;
}

bool Scene::Valid(Entity e) const {
    return e != NullEntity && names.count(e) > 0;
}

Entity Scene::Parent(Entity e) const {
    auto it = hierarchies.find(e);
    return it != hierarchies.end() ? it->second.parent : NullEntity;
}

const std::vector<Entity>& Scene::Children(Entity e) const {
    auto it = hierarchies.find(e);
    return it != hierarchies.end() ? it->second.children : s_emptyChildren;
}

bool Scene::IsAncestorOf(Entity ancestor, Entity descendant) const {
    Entity cur = Parent(descendant);
    while (cur != NullEntity) {
        if (cur == ancestor) return true;
        cur = Parent(cur);
    }
    return false;
}

void Scene::DetachFromParent(Entity e) {
    Entity p = Parent(e);
    if (p == NullEntity) return;
    auto& kids = hierarchies[p].children;
    kids.erase(std::remove(kids.begin(), kids.end(), e), kids.end());
    hierarchies[e].parent = NullEntity;
}

void Scene::AttachChild(Entity parent, Entity child) {
    hierarchies[child].parent = parent;
    auto& kids = hierarchies[parent].children;
    if (std::find(kids.begin(), kids.end(), child) == kids.end())
        kids.push_back(child);
}

bool Scene::DecomposeTRS(const glm::mat4& m, glm::vec3& pos, glm::vec3& eulerDeg, glm::vec3& scale) {
    glm::vec3 skew;
    glm::vec4 persp;
    glm::quat rot;
    if (!glm::decompose(m, scale, rot, pos, skew, persp))
        return false;
    rot = glm::normalize(rot);
    glm::vec3 euler = glm::eulerAngles(rot); // radians, pitch/yaw/roll order depends on glm
    eulerDeg = glm::degrees(euler);
    return true;
}

bool Scene::SetParent(Entity child, Entity newParent, bool keepWorld) {
    if (!Valid(child)) return false;
    if (newParent != NullEntity && !Valid(newParent)) return false;
    if (child == newParent) return false;
    if (newParent != NullEntity && IsAncestorOf(child, newParent)) return false; // cycle
    if (Parent(child) == newParent) return true;

    glm::mat4 world = keepWorld ? WorldMatrix(child) : glm::mat4(1.0f);
    DetachFromParent(child);
    if (newParent != NullEntity)
        AttachChild(newParent, child);
    else
        hierarchies[child].parent = NullEntity;

    if (keepWorld) {
        glm::mat4 parentW = (newParent != NullEntity) ? WorldMatrix(newParent) : glm::mat4(1.0f);
        glm::mat4 local = glm::inverse(parentW) * world;
        glm::vec3 pos, euler, scl;
        if (DecomposeTRS(local, pos, euler, scl)) {
            auto& t = transforms[child];
            t.position = pos;
            t.rotation = euler;
            t.scale = scl;
            t.MarkDirty();
        }
    }
    return true;
}

void Scene::CollectRoots(std::vector<Entity>& out) const {
    out.clear();
    for (Entity e : entities)
        if (Parent(e) == NullEntity)
            out.push_back(e);
}

glm::mat4 Scene::LocalMatrix(Entity e) const {
    return transforms.at(e).Matrix();
}

glm::mat4 Scene::WorldMatrix(Entity e) const {
    Entity p = Parent(e);
    glm::mat4 local = LocalMatrix(e);
    if (p == NullEntity) return local;
    return WorldMatrix(p) * local;
}

glm::vec3 Scene::WorldPosition(Entity e) const {
    return glm::vec3(WorldMatrix(e)[3]);
}

void Scene::SetWorldPosition(Entity e, const glm::vec3& worldPos) {
    Entity p = Parent(e);
    auto& t = transforms.at(e);
    if (p == NullEntity) {
        t.position = worldPos;
    } else {
        glm::mat4 invParent = glm::inverse(WorldMatrix(p));
        t.position = glm::vec3(invParent * glm::vec4(worldPos, 1.0f));
    }
    t.MarkDirty();
}

Entity Scene::AddMeshEntity(const std::string& name, MeshType mesh, const glm::vec3& pos, const glm::vec3& scale) {
    Entity e = CreateEntity(name);
    transforms[e].position = pos;
    transforms[e].scale = scale;
    transforms[e].MarkDirty();
    meshes[e] = MeshComponent{ mesh, nullptr, {} };
    materials[e] = MaterialComponent{};
    return e;
}

Entity Scene::AddLightEntity(const std::string& name, LightType light, const glm::vec3& pos) {
    Entity e = CreateEntity(name);
    transforms[e].position = pos;
    LightComponent lc;
    lc.type = light;
    if (light == LightType::Point) {
        lc.intensity = 50.0f;
        lc.range = 25.0f;
        transforms[e].scale = glm::vec3(0.2f);
    } else if (light == LightType::Spot) {
        lc.intensity = 80.0f;
        lc.range = 30.0f;
        lc.direction = glm::vec3(0.0f, -1.0f, 0.0f);
        transforms[e].scale = glm::vec3(0.25f);
    } else {
        lc.intensity = 3.0f;
    }
    transforms[e].MarkDirty();
    lights[e] = lc;
    return e;
}

Entity Scene::AddEmptyEntity(const std::string& name, const glm::vec3& pos) {
    Entity e = CreateEntity(name);
    transforms[e].position = pos;
    transforms[e].MarkDirty();
    return e;
}

void Scene::New() {
    Clear();
    currentPath.clear();
    globals = SceneGlobals{};
    Entity sun = AddLightEntity("Sun (Directional)", LightType::Directional, glm::vec3(0.0f));
    lights[sun].direction = glm::vec3(-0.2f, -1.0f, -0.3f);
    lights[sun].color = glm::vec3(2.0f);
}

void Scene::CreateDefaultDemo() {
    Clear();
    currentPath.clear();
    globals = SceneGlobals{};

    stbi_set_flip_vertically_on_load(true);
    TextureHandle commonAlbedo = ResourceManager::LoadTexture("Resource/Texture/PBR/albedo.png", true);
    TextureHandle commonNormal = ResourceManager::LoadTexture("Resource/Texture/PBR/normal.png", false);
    TextureHandle commonMetallic = ResourceManager::LoadTexture("Resource/Texture/PBR/metallic.png", false);
    TextureHandle commonAO = ResourceManager::LoadTexture("Resource/Texture/PBR/ao.png", false);
    stbi_set_flip_vertically_on_load(false);

    Entity group = AddEmptyEntity("Spheres (Group)", glm::vec3(0.0f, 0.0f, 0.0f));

    Entity s1 = AddMeshEntity("Sphere 1 (Textured)", MeshType::Sphere, glm::vec3(-2.0f, 1.0f, 0.0f));
    {
        auto& m = materials[s1];
        m.albedo = glm::vec3(1.0f);
        m.metallic = 0.9f;
        m.roughness = 0.1f;
        m.albedoMap = commonAlbedo;
        m.normalMap = commonNormal;
        m.metallicMap = commonMetallic;
        m.aoMap = commonAO;
        m.albedoPath = "Resource/Texture/PBR/albedo.png";
        m.normalPath = "Resource/Texture/PBR/normal.png";
        m.metallicPath = "Resource/Texture/PBR/metallic.png";
        m.aoPath = "Resource/Texture/PBR/ao.png";
    }

    Entity s2 = AddMeshEntity("Sphere 2 (Plastic Red)", MeshType::Sphere, glm::vec3(0.0f, 1.0f, 0.0f));
    materials[s2].albedo = glm::vec3(1.0f, 0.0f, 0.0f);
    materials[s2].metallic = 0.0f;
    materials[s2].roughness = 0.5f;

    Entity s3 = AddMeshEntity("Sphere 3 (Rough Gold)", MeshType::Sphere, glm::vec3(2.0f, 1.0f, 0.0f));
    materials[s3].albedo = glm::vec3(1.0f, 0.8f, 0.1f);
    materials[s3].metallic = 1.0f;
    materials[s3].roughness = 0.8f;

    SetParent(s1, group, true);
    SetParent(s2, group, true);
    SetParent(s3, group, true);
    selected = group;

    Entity floor = AddMeshEntity("Floor", MeshType::Cube, glm::vec3(0.0f, -1.0f, 0.0f), glm::vec3(10.0f, 0.1f, 10.0f));
    materials[floor].type = BLINN_PHONG;
    materials[floor].albedo = glm::vec3(0.5f);
    materials[floor].diffuseColor = glm::vec3(0.5f);
    materials[floor].metallic = 0.0f;
    materials[floor].roughness = 0.8f;

    Entity sun = AddLightEntity("Sun (Directional)", LightType::Directional, glm::vec3(0.0f));
    lights[sun].direction = glm::vec3(-0.2f, -1.0f, -0.3f);
    lights[sun].color = glm::vec3(1.0f);
    lights[sun].intensity = 2.5f;

    Entity pointR = AddLightEntity("Point Light (Red)", LightType::Point, glm::vec3(-4.0f, 2.5f, 2.0f));
    lights[pointR].color = glm::vec3(1.0f, 0.25f, 0.1f);
    lights[pointR].intensity = 60.0f;
    lights[pointR].range = 18.0f;

    Entity pointB = AddLightEntity("Point Light (Blue)", LightType::Point, glm::vec3(4.0f, 2.0f, -1.5f));
    lights[pointB].color = glm::vec3(0.2f, 0.4f, 1.0f);
    lights[pointB].intensity = 55.0f;
    lights[pointB].range = 18.0f;

    Entity spot = AddLightEntity("Spot Light", LightType::Spot, glm::vec3(0.0f, 5.0f, 3.0f));
    lights[spot].direction = glm::vec3(0.0f, -1.0f, -0.35f);
    lights[spot].color = glm::vec3(1.0f, 0.95f, 0.8f);
    lights[spot].intensity = 120.0f;
    lights[spot].range = 25.0f;
    lights[spot].spotInnerDeg = 12.0f;
    lights[spot].spotOuterDeg = 20.0f;
}

std::string Scene::Serialize() const {
    std::ostringstream out;

    out << "Version 2\n";
    out << "Global\n";
    out << "Ambient " << globals.ambientIntensity << "\n";
    out << "Exposure " << globals.exposure << "\n";
    out << "Gamma " << globals.gamma << "\n";
    out << "ACES " << (globals.useACES ? 1 : 0) << "\n";
    out << "Bloom " << globals.bloom << "\n";
    out << "BloomThreshold " << globals.bloomThreshold << "\n";
    out << "BloomIntensity " << globals.bloomIntensity << "\n";
    out << "BloomBlur " << globals.bloomBlurIterations << "\n";
    out << "FXAA " << globals.fxaa << "\n";
    out << "TAA " << (globals.taa ? 1 : 0) << "\n";
    out << "TAAFeedback " << globals.taaFeedback << "\n";
    out << "SSAO " << (globals.ssao ? 1 : 0) << "\n";
    out << "SSAORadius " << globals.ssaoRadius << "\n";
    out << "SSAOBias " << globals.ssaoBias << "\n";
    out << "SSAOStrength " << globals.ssaoStrength << "\n";
    out << "SSAOKernel " << globals.ssaoKernelSize << "\n";
    out << "SSR " << (globals.ssr ? 1 : 0) << "\n";
    out << "SSRIntensity " << globals.ssrIntensity << "\n";
    out << "SSRMaxDistance " << globals.ssrMaxDistance << "\n";
    out << "SSRThickness " << globals.ssrThickness << "\n";
    out << "SSRMaxSteps " << globals.ssrMaxSteps << "\n";
    out << "CSMCascades " << globals.csmCascades << "\n";
    out << "CSMLambda " << globals.csmLambda << "\n";
    out << "CSMMaxDistance " << globals.csmMaxDistance << "\n";
    out << "CSMBias " << globals.csmBias << "\n";
    out << "CSMShowCascades " << (globals.csmShowCascades ? 1 : 0) << "\n";
    out << "ShowGrid " << (globals.showGrid ? 1 : 0) << "\n";
    out << "DebugView " << globals.debugView << "\n";
    out << "RenderScale " << globals.renderScale << "\n";

    int selectedIndex = -1;
    for (size_t i = 0; i < entities.size(); ++i)
        if (entities[i] == selected) selectedIndex = static_cast<int>(i);

    for (Entity e : entities) {
        const Transform& t = transforms.at(e);
        bool hasL = HasLight(e);
        bool hasM = HasMesh(e);
        ObjectType legacy = LegacyTypeFromComponents(
            hasM, hasM ? meshes.at(e).type : MeshType::Sphere,
            hasL, hasL ? lights.at(e).type : LightType::Point);

        out << "Object\n";
        out << "Id " << e << "\n";
        out << "Parent " << Parent(e) << "\n";
        out << "Name " << names.at(e).value << "\n";
        if (!hasL && !hasM)
            out << "Empty 1\n";
        else
            out << "Type " << (int)legacy << "\n";
        out << "Pos " << t.position.x << " " << t.position.y << " " << t.position.z << "\n";
        out << "Rot " << t.rotation.x << " " << t.rotation.y << " " << t.rotation.z << "\n";
        out << "Scale " << t.scale.x << " " << t.scale.y << " " << t.scale.z << "\n";

        if (hasL) {
            const auto& L = lights.at(e);
            out << "LightColor " << L.color.x << " " << L.color.y << " " << L.color.z << "\n";
            out << "Intensity " << L.intensity << "\n";
            if (L.type == LightType::Directional || L.type == LightType::Spot)
                out << "Direction " << L.direction.x << " " << L.direction.y << " " << L.direction.z << "\n";
            if (L.type == LightType::Point || L.type == LightType::Spot)
                out << "LightRange " << L.range << "\n";
            if (L.type == LightType::Spot) {
                out << "SpotInner " << L.spotInnerDeg << "\n";
                out << "SpotOuter " << L.spotOuterDeg << "\n";
            }
        }

        if (hasM && HasMaterial(e)) {
            const auto& mat = materials.at(e);
            out << "MatType " << (int)mat.type << "\n";
            out << "Transparent " << (mat.transparent ? 1 : 0) << "\n";
            out << "Opacity " << mat.opacity << "\n";
            if (mat.type == PBR) {
                out << "Albedo " << mat.albedo.x << " " << mat.albedo.y << " " << mat.albedo.z << "\n";
                out << "Metallic " << mat.metallic << "\n";
                out << "Roughness " << mat.roughness << "\n";
                out << "AO " << mat.ao << "\n";
                out << "NormalStrength " << mat.normalStrength << "\n";
                out << "HeightScale " << mat.heightScale << "\n";
                out << "UseHeightMap " << mat.useHeightMap << "\n";
                if (!mat.albedoPath.empty()) out << "AlbedoPath " << PathUtil::MakeRelative(mat.albedoPath) << "\n";
                if (!mat.normalPath.empty()) out << "NormalPath " << PathUtil::MakeRelative(mat.normalPath) << "\n";
                if (!mat.metallicPath.empty()) out << "MetallicPath " << PathUtil::MakeRelative(mat.metallicPath) << "\n";
                if (!mat.roughnessPath.empty()) out << "RoughnessPath " << PathUtil::MakeRelative(mat.roughnessPath) << "\n";
                if (!mat.aoPath.empty()) out << "AOPath " << PathUtil::MakeRelative(mat.aoPath) << "\n";
                if (!mat.heightPath.empty()) out << "HeightPath " << PathUtil::MakeRelative(mat.heightPath) << "\n";
            } else if (mat.type == TOON) {
                out << "Diffuse " << mat.diffuseColor.x << " " << mat.diffuseColor.y << " " << mat.diffuseColor.z << "\n";
                out << "Shininess " << mat.shininess << "\n";
                out << "ToonShadow " << mat.toonShadowTint.x << " " << mat.toonShadowTint.y << " " << mat.toonShadowTint.z << "\n";
                out << "ToonSpecColor " << mat.toonSpecularColor.x << " " << mat.toonSpecularColor.y << " " << mat.toonSpecularColor.z << "\n";
                out << "ToonOutlineColor " << mat.toonOutlineColor.x << " " << mat.toonOutlineColor.y << " " << mat.toonOutlineColor.z << "\n";
                out << "ToonShadeTh " << mat.toonShadeThreshold << "\n";
                out << "ToonSpecTh " << mat.toonSpecularThreshold << "\n";
                out << "ToonOutlineW " << mat.toonOutlineWidth << "\n";
                if (!mat.diffusePath.empty()) out << "DiffusePath " << PathUtil::MakeRelative(mat.diffusePath) << "\n";
            } else {
                out << "Diffuse " << mat.diffuseColor.x << " " << mat.diffuseColor.y << " " << mat.diffuseColor.z << "\n";
                out << "Shininess " << mat.shininess << "\n";
                if (!mat.diffusePath.empty()) out << "DiffusePath " << PathUtil::MakeRelative(mat.diffusePath) << "\n";
                if (!mat.normalPath.empty()) out << "NormalPath " << PathUtil::MakeRelative(mat.normalPath) << "\n";
            }
            if (meshes.at(e).type == MeshType::Model && !meshes.at(e).modelPath.empty())
                out << "ModelPath " << PathUtil::MakeRelative(meshes.at(e).modelPath) << "\n";
        }

        out << "EndObject\n";
    }

    out << "SelectedIndex " << selectedIndex << "\n";
    return out.str();
}

bool Scene::Save(const std::string& path) {
    std::ofstream out(path);
    if (!out.is_open()) return false;
    out << Serialize();
    currentPath = path;
    return true;
}

bool Scene::Deserialize(const std::string& text) {
    std::istringstream in(text);
    Clear();
    globals = SceneGlobals{};

    std::string line;
    Entity cur = NullEntity;
    int pendingType = (int)SPHERE;
    std::unordered_map<Entity, Entity> idRemap;
    std::vector<std::pair<Entity, Entity>> pendingParents; // (newChild, oldParentId)
    Entity pendingLoadId = NullEntity;
    int selectedIndex = -1;

    auto readPath = [](std::stringstream& ss) -> std::string {
        std::string p;
        std::getline(ss, p);
        if (p.empty()) return "";
        if (p[0] == ' ') p = p.substr(1);
        return PathUtil::MakeRelative(p);
    };

    auto ensureMaterial = [&]() {
        if (cur != NullEntity && !HasMaterial(cur))
            materials[cur] = MaterialComponent{};
    };

    while (std::getline(in, line)) {
        if (line.empty()) continue;
        std::stringstream ss(line);
        std::string key;
        ss >> key;

        if (key == "Global") continue;
        if (key == "Version") continue;
        if (key == "Ambient") ss >> globals.ambientIntensity;
        else if (key == "Exposure") ss >> globals.exposure;
        else if (key == "Gamma") ss >> globals.gamma;
        else if (key == "ACES") { int v; ss >> v; globals.useACES = (v != 0); }
        else if (key == "Bloom") ss >> globals.bloom;
        else if (key == "BloomThreshold") ss >> globals.bloomThreshold;
        else if (key == "BloomIntensity") ss >> globals.bloomIntensity;
        else if (key == "BloomBlur") ss >> globals.bloomBlurIterations;
        else if (key == "FXAA") ss >> globals.fxaa;
        else if (key == "TAA") { int v; ss >> v; globals.taa = (v != 0); }
        else if (key == "TAAFeedback") ss >> globals.taaFeedback;
        else if (key == "SSAO") { int v; ss >> v; globals.ssao = (v != 0); }
        else if (key == "SSAORadius") ss >> globals.ssaoRadius;
        else if (key == "SSAOBias") ss >> globals.ssaoBias;
        else if (key == "SSAOStrength") ss >> globals.ssaoStrength;
        else if (key == "SSAOKernel") ss >> globals.ssaoKernelSize;
        else if (key == "SSR") { int v; ss >> v; globals.ssr = (v != 0); }
        else if (key == "SSRIntensity") ss >> globals.ssrIntensity;
        else if (key == "SSRMaxDistance") ss >> globals.ssrMaxDistance;
        else if (key == "SSRThickness") ss >> globals.ssrThickness;
        else if (key == "SSRMaxSteps") ss >> globals.ssrMaxSteps;
        else if (key == "CSMCascades") ss >> globals.csmCascades;
        else if (key == "CSMLambda") ss >> globals.csmLambda;
        else if (key == "CSMMaxDistance") ss >> globals.csmMaxDistance;
        else if (key == "CSMBias") ss >> globals.csmBias;
        else if (key == "CSMShowCascades") { int v; ss >> v; globals.csmShowCascades = (v != 0); }
        else if (key == "ShowGrid") { int v; ss >> v; globals.showGrid = (v != 0); }
        else if (key == "DebugView") ss >> globals.debugView;
        else if (key == "RenderScale") ss >> globals.renderScale;
        else if (key == "SelectedIndex") ss >> selectedIndex;
        else if (key == "Object") {
            cur = CreateEntity("Temp");
            pendingType = (int)SPHERE;
            pendingLoadId = NullEntity;
        }
        else if (key == "EndObject") {
            cur = NullEntity;
            pendingLoadId = NullEntity;
        }
        else if (cur != NullEntity) {
            if (key == "Id") {
                ss >> pendingLoadId;
                if (pendingLoadId != NullEntity)
                    idRemap[pendingLoadId] = cur;
            }
            else if (key == "Parent") {
                Entity oldParent = NullEntity;
                ss >> oldParent;
                if (oldParent != NullEntity)
                    pendingParents.push_back({ cur, oldParent });
            }
            else if (key == "Empty") {
                // Transform-only node: strip mesh/light if Type arrived first
                meshes.erase(cur);
                materials.erase(cur);
                lights.erase(cur);
            }
            else if (key == "Name") {
                std::string n;
                std::getline(ss, n);
                if (!n.empty()) names[cur].value = n.substr(1);
            }
            else if (key == "Type") {
                ss >> pendingType;
                ObjectType ot = (ObjectType)pendingType;
                if (ot == POINT_LIGHT || ot == DIRECTIONAL_LIGHT || ot == SPOT_LIGHT) {
                    LightComponent lc;
                    if (ot == DIRECTIONAL_LIGHT) { lc.type = LightType::Directional; lc.intensity = 3.0f; }
                    else if (ot == SPOT_LIGHT) { lc.type = LightType::Spot; lc.intensity = 80.0f; lc.range = 30.0f; }
                    else { lc.type = LightType::Point; lc.intensity = 50.0f; lc.range = 25.0f; }
                    lights[cur] = lc;
                    meshes.erase(cur);
                    materials.erase(cur);
                } else {
                    MeshComponent mc;
                    if (ot == CUBE) mc.type = MeshType::Cube;
                    else if (ot == MODEL) mc.type = MeshType::Model;
                    else mc.type = MeshType::Sphere;
                    meshes[cur] = mc;
                    ensureMaterial();
                    lights.erase(cur);
                }
            }
            else if (key == "Pos") { ss >> transforms[cur].position.x >> transforms[cur].position.y >> transforms[cur].position.z; transforms[cur].MarkDirty(); }
            else if (key == "Rot") { ss >> transforms[cur].rotation.x >> transforms[cur].rotation.y >> transforms[cur].rotation.z; transforms[cur].MarkDirty(); }
            else if (key == "Scale") { ss >> transforms[cur].scale.x >> transforms[cur].scale.y >> transforms[cur].scale.z; transforms[cur].MarkDirty(); }
            else if (key == "MatType") {
                ensureMaterial();
                int t; ss >> t; materials[cur].type = (MaterialType)t;
            }
            else if (key == "Transparent") { ensureMaterial(); int v; ss >> v; materials[cur].transparent = (v != 0); }
            else if (key == "Opacity") { ensureMaterial(); ss >> materials[cur].opacity; }
            else if (key == "LightColor" && HasLight(cur))
                ss >> lights[cur].color.x >> lights[cur].color.y >> lights[cur].color.z;
            else if (key == "Intensity" && HasLight(cur)) ss >> lights[cur].intensity;
            else if (key == "Direction" && HasLight(cur))
                ss >> lights[cur].direction.x >> lights[cur].direction.y >> lights[cur].direction.z;
            else if (key == "LightRange" && HasLight(cur)) ss >> lights[cur].range;
            else if (key == "SpotInner" && HasLight(cur)) ss >> lights[cur].spotInnerDeg;
            else if (key == "SpotOuter" && HasLight(cur)) ss >> lights[cur].spotOuterDeg;
            else if (key == "Albedo") { ensureMaterial(); ss >> materials[cur].albedo.x >> materials[cur].albedo.y >> materials[cur].albedo.z; }
            else if (key == "Metallic") { ensureMaterial(); ss >> materials[cur].metallic; }
            else if (key == "Roughness") { ensureMaterial(); ss >> materials[cur].roughness; }
            else if (key == "AO") { ensureMaterial(); ss >> materials[cur].ao; }
            else if (key == "NormalStrength") { ensureMaterial(); ss >> materials[cur].normalStrength; }
            else if (key == "HeightScale") { ensureMaterial(); ss >> materials[cur].heightScale; }
            else if (key == "UseHeightMap") { ensureMaterial(); ss >> materials[cur].useHeightMap; }
            else if (key == "Diffuse") { ensureMaterial(); ss >> materials[cur].diffuseColor.x >> materials[cur].diffuseColor.y >> materials[cur].diffuseColor.z; }
            else if (key == "Shininess") { ensureMaterial(); ss >> materials[cur].shininess; }
            else if (key == "ToonShadow") { ensureMaterial(); ss >> materials[cur].toonShadowTint.x >> materials[cur].toonShadowTint.y >> materials[cur].toonShadowTint.z; }
            else if (key == "ToonSpecColor") { ensureMaterial(); ss >> materials[cur].toonSpecularColor.x >> materials[cur].toonSpecularColor.y >> materials[cur].toonSpecularColor.z; }
            else if (key == "ToonOutlineColor") { ensureMaterial(); ss >> materials[cur].toonOutlineColor.x >> materials[cur].toonOutlineColor.y >> materials[cur].toonOutlineColor.z; }
            else if (key == "ToonShadeTh") { ensureMaterial(); ss >> materials[cur].toonShadeThreshold; }
            else if (key == "ToonSpecTh") { ensureMaterial(); ss >> materials[cur].toonSpecularThreshold; }
            else if (key == "ToonOutlineW") { ensureMaterial(); ss >> materials[cur].toonOutlineWidth; }
            else if (key == "AlbedoPath") {
                ensureMaterial();
                materials[cur].albedoPath = readPath(ss);
                materials[cur].albedoMap = ResourceManager::LoadTexture(materials[cur].albedoPath, true);
            }
            else if (key == "NormalPath") {
                ensureMaterial();
                materials[cur].normalPath = readPath(ss);
                materials[cur].normalMap = ResourceManager::LoadTexture(materials[cur].normalPath, false);
                if (materials[cur].type == BLINN_PHONG)
                    materials[cur].bpNormalMap = materials[cur].normalMap;
            }
            else if (key == "MetallicPath") {
                ensureMaterial();
                materials[cur].metallicPath = readPath(ss);
                materials[cur].metallicMap = ResourceManager::LoadTexture(materials[cur].metallicPath, false);
            }
            else if (key == "RoughnessPath") {
                ensureMaterial();
                materials[cur].roughnessPath = readPath(ss);
                materials[cur].roughnessMap = ResourceManager::LoadTexture(materials[cur].roughnessPath, false);
            }
            else if (key == "AOPath") {
                ensureMaterial();
                materials[cur].aoPath = readPath(ss);
                materials[cur].aoMap = ResourceManager::LoadTexture(materials[cur].aoPath, false);
            }
            else if (key == "HeightPath") {
                ensureMaterial();
                materials[cur].heightPath = readPath(ss);
                materials[cur].heightMap = ResourceManager::LoadTexture(materials[cur].heightPath, false);
            }
            else if (key == "DiffusePath") {
                ensureMaterial();
                materials[cur].diffusePath = readPath(ss);
                materials[cur].diffuseMap = ResourceManager::LoadTexture(materials[cur].diffusePath, true);
            }
            else if (key == "ModelPath" && HasMesh(cur)) {
                meshes[cur].modelPath = readPath(ss);
                meshes[cur].type = MeshType::Model;
                meshes[cur].model = AssetManager::LoadModel(meshes[cur].modelPath);
                if (meshes[cur].model && meshes[cur].model->HasBounds()) {
                    meshes[cur].boundsMin = meshes[cur].model->BoundsMin();
                    meshes[cur].boundsMax = meshes[cur].model->BoundsMax();
                }
            }
        }
    }

    for (const auto& pp : pendingParents) {
        Entity child = pp.first;
        Entity oldParent = pp.second;
        auto it = idRemap.find(oldParent);
        if (it != idRemap.end())
            SetParent(child, it->second, false); // poses already local
    }

    if (selectedIndex >= 0 && selectedIndex < static_cast<int>(entities.size()))
        selected = entities[static_cast<size_t>(selectedIndex)];
    else if (!entities.empty())
        selected = entities.front();
    return true;
}

bool Scene::Load(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) return false;
    std::ostringstream buffer;
    buffer << in.rdbuf();
    if (!Deserialize(buffer.str()))
        return false;
    currentPath = path;
    return true;
}

void Scene::CollectTextureIds(std::set<unsigned int>& out) const {
    for (const auto& kv : materials) {
        const MaterialComponent& m = kv.second;
        const unsigned int ids[] = {
            m.albedoMap.id, m.normalMap.id, m.metallicMap.id, m.roughnessMap.id,
            m.aoMap.id, m.heightMap.id, m.diffuseMap.id, m.bpNormalMap.id
        };
        for (unsigned int id : ids)
            if (id) out.insert(id);
    }
    for (const auto& kv : meshes)
        if (kv.second.model)
            kv.second.model->CollectTextureIds(out);
}

