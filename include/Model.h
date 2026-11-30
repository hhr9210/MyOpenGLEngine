#ifndef MODEL_H
#define MODEL_H

#include "Mesh.h"
#include "Shader.h"

#include <glm/glm.hpp>
#include <set>
#include <string>
#include <vector>

struct RawTexture {
    std::string path;  // path usable by TextureCache (project-relative or absolute)
    std::string type;  // texture_diffuse / texture_specular / texture_normal / texture_height
    bool srgb = false; // true for colour maps
};

struct RawMesh {
    std::vector<Vertex> vertices;
    std::vector<unsigned int> indices;
    std::vector<RawTexture> textures;
};

// CPU-only parse result. Contains no GL objects, so it can be produced on a
// worker thread and uploaded later on the render thread.
struct ModelSource {
    std::vector<RawMesh> meshes;
    glm::vec3 boundsMin{-1.0f};
    glm::vec3 boundsMax{1.0f};
    bool hasBounds = false;
    std::string sourcePath;
};

class Model {
public:
    // Parse a model file with assimp. No OpenGL calls — safe off-thread.
    static ModelSource Parse(const std::string& path);

    // Upload CPU mesh data to the GPU (requires a current GL context).
    explicit Model(const ModelSource& source);
    // Convenience: Parse + upload synchronously.
    explicit Model(const std::string& path);

    void Draw(Shader& shader);

    const std::vector<Mesh>& Meshes() const { return meshes; }
    const glm::vec3& BoundsMin() const { return boundsMin; }
    const glm::vec3& BoundsMax() const { return boundsMax; }
    bool HasBounds() const { return hasBounds; }
    const std::string& SourcePath() const { return sourcePath; }
    int TriangleCount() const;
    void CollectTextureIds(std::set<unsigned int>& out) const;

private:
    std::vector<Mesh> meshes;
    glm::vec3 boundsMin{-1.0f};
    glm::vec3 boundsMax{1.0f};
    bool hasBounds = false;
    std::string sourcePath;
};

#endif
