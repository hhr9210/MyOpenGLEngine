#include "Model.h"
#include "Log.h"
#include "PathUtil.h"
#include "TextureCache.h"

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <glm/glm.hpp>

#include <algorithm>
#include <iterator>

namespace {

// assimp gives texture names relative to the model file; some files use absolute
// paths or embedded "*0" placeholders. Keep whatever we can resolve.
std::string JoinTexturePath(const std::string& directory, const char* name) {
    if (!name || !name[0]) return "";
    std::string n(name);
    if (n.find(':') != std::string::npos || n[0] == '/' || n[0] == '\\')
        return PathUtil::NormalizeSlashes(n);
    if (directory.empty())
        return PathUtil::NormalizeSlashes(n);
    return PathUtil::NormalizeSlashes(directory + "/" + n);
}

std::vector<RawTexture> LoadMaterialTextures(aiMaterial* mat, aiTextureType type,
                                             const char* typeName, bool srgb,
                                             const std::string& directory) {
    std::vector<RawTexture> out;
    for (unsigned int i = 0; i < mat->GetTextureCount(type); i++) {
        aiString str;
        if (mat->GetTexture(type, i, &str) != AI_SUCCESS) continue;
        // Embedded textures ("*0") can't be loaded from disk; skip them.
        if (str.C_Str()[0] == '*') continue;
        RawTexture tex;
        tex.path = JoinTexturePath(directory, str.C_Str());
        tex.type = typeName;
        tex.srgb = srgb;
        if (!tex.path.empty())
            out.push_back(std::move(tex));
    }
    return out;
}

RawMesh ProcessMesh(aiMesh* mesh, const aiScene* scene, const std::string& directory,
                    glm::vec3& boundsMin, glm::vec3& boundsMax, bool& hasBounds) {
    RawMesh out;
    out.vertices.reserve(mesh->mNumVertices);

    for (unsigned int i = 0; i < mesh->mNumVertices; i++) {
        Vertex vertex{};
        glm::vec3 p(mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z);
        vertex.Position = p;

        if (!hasBounds) {
            boundsMin = boundsMax = p;
            hasBounds = true;
        } else {
            boundsMin = glm::min(boundsMin, p);
            boundsMax = glm::max(boundsMax, p);
        }

        if (mesh->HasNormals())
            vertex.Normal = glm::vec3(mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z);

        if (mesh->mTextureCoords[0]) {
            vertex.TexCoords = glm::vec2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y);
            if (mesh->HasTangentsAndBitangents()) {
                vertex.Tangent = glm::vec3(mesh->mTangents[i].x, mesh->mTangents[i].y, mesh->mTangents[i].z);
                vertex.Bitangent = glm::vec3(mesh->mBitangents[i].x, mesh->mBitangents[i].y, mesh->mBitangents[i].z);
            }
        }

        out.vertices.push_back(vertex);
    }

    for (unsigned int i = 0; i < mesh->mNumFaces; i++) {
        const aiFace& face = mesh->mFaces[i];
        for (unsigned int j = 0; j < face.mNumIndices; j++)
            out.indices.push_back(face.mIndices[j]);
    }

    if (mesh->mMaterialIndex < scene->mNumMaterials) {
        aiMaterial* material = scene->mMaterials[mesh->mMaterialIndex];
        auto append = [&](aiTextureType type, const char* name, bool srgb) {
            std::vector<RawTexture> maps =
                LoadMaterialTextures(material, type, name, srgb, directory);
            out.textures.insert(out.textures.end(),
                                std::make_move_iterator(maps.begin()),
                                std::make_move_iterator(maps.end()));
        };
        append(aiTextureType_DIFFUSE, "texture_diffuse", true);   // colour
        append(aiTextureType_SPECULAR, "texture_specular", false); // data
        append(aiTextureType_HEIGHT, "texture_normal", false);     // data
        append(aiTextureType_AMBIENT, "texture_height", false);    // data
    }

    return out;
}

void ProcessNode(aiNode* node, const aiScene* scene, const std::string& directory,
                 ModelSource& source) {
    for (unsigned int i = 0; i < node->mNumMeshes; i++) {
        aiMesh* mesh = scene->mMeshes[node->mMeshes[i]];
        source.meshes.push_back(ProcessMesh(mesh, scene, directory,
                                            source.boundsMin, source.boundsMax,
                                            source.hasBounds));
    }
    for (unsigned int i = 0; i < node->mNumChildren; i++)
        ProcessNode(node->mChildren[i], scene, directory, source);
}

} // namespace

ModelSource Model::Parse(const std::string& path) {
    ModelSource source;
    source.sourcePath = path;

    Assimp::Importer importer;
    const aiScene* scene = importer.ReadFile(
        path, aiProcess_Triangulate | aiProcess_GenSmoothNormals | aiProcess_FlipUVs |
              aiProcess_CalcTangentSpace | aiProcess_PreTransformVertices);
    if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode) {
        Log::Error("Model parse failed: " + path + " (" + importer.GetErrorString() + ")");
        return source;
    }

    std::string directory;
    const size_t lastSlash = path.find_last_of("/\\");
    if (lastSlash != std::string::npos)
        directory = path.substr(0, lastSlash);

    ProcessNode(scene->mRootNode, scene, directory, source);
    Log::Info("Loaded model: " + path + " (" + std::to_string(source.meshes.size()) + " meshes)");
    return source;
}

Model::Model(const ModelSource& source) : sourcePath(source.sourcePath) {
    boundsMin = source.boundsMin;
    boundsMax = source.boundsMax;
    hasBounds = source.hasBounds;

    meshes.reserve(source.meshes.size());
    for (const RawMesh& raw : source.meshes) {
        std::vector<Texture> textures;
        textures.reserve(raw.textures.size());
        for (const RawTexture& rt : raw.textures) {
            unsigned int id = TextureCache::Load(rt.path, rt.srgb);
            if (id)
                textures.push_back(Texture{ id, rt.type, rt.path });
        }
        meshes.emplace_back(raw.vertices, raw.indices, textures);
    }
}

Model::Model(const std::string& path) : Model(Parse(path)) {
}

void Model::Draw(Shader& shader) {
    for (Mesh& mesh : meshes)
        mesh.Draw(shader);
}

int Model::TriangleCount() const {
    int tris = 0;
    for (const Mesh& mesh : meshes)
        tris += static_cast<int>(mesh.indices.size() / 3);
    return tris;
}

void Model::CollectTextureIds(std::set<unsigned int>& out) const {
    for (const Mesh& mesh : meshes)
        for (const Texture& tex : mesh.textures)
            if (tex.id) out.insert(tex.id);
}
