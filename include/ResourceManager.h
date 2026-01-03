#ifndef RESOURCE_MANAGER_H
#define RESOURCE_MANAGER_H

#include <glad/glad.h>
#include <string>
#include <unordered_map>
#include <vector>
#include <memory>
#include "Shader.h"
#include "Model.h"

class ResourceManager {
public:
    // 单例模式
    static ResourceManager& GetInstance();

    // 着色器管理
    Shader* LoadShader(const std::string& name, 
                       const std::string& vsPath, 
                       const std::string& fsPath);
    Shader* GetShader(const std::string& name);

    // 纹理管理
    unsigned int LoadTexture2D(const std::string& path, 
                               bool srgb = false, 
                               bool generateMipmaps = true);
    unsigned int LoadCubemap(const std::string& name, 
                             const std::vector<std::string>& faces);
    unsigned int GetTexture(const std::string& name);

    // 模型管理
    Model* LoadModel(const std::string& name, const std::string& path);
    Model* GetModel(const std::string& name);

    // 内置几何体
    struct Geometry {
        unsigned int VAO;
        unsigned int vertexCount;
        // 包围盒等信息
    };

    const Geometry& GetSphereGeometry();
    const Geometry& GetCubeGeometry();
    const Geometry& GetPlaneGeometry();
    const Geometry& GetQuadGeometry();
    const Geometry& GetSkyboxCubeGeometry();

    // 帧缓冲纹理创建
    unsigned int CreateFramebufferTexture(int width, int height, 
                                         GLenum internalFormat, 
                                         GLenum format, 
                                         GLenum type);

    // 资源清理
    void ClearUnused();
    void ClearAll();

private:
    ResourceManager();
    ~ResourceManager();

    // 内置几何体初始化
    void InitializeBuiltinGeometries();

    ResourceManager(const ResourceManager&) = delete;
    ResourceManager& operator=(const ResourceManager&) = delete;

private:
    // 资源缓存
    std::unordered_map<std::string, std::unique_ptr<Shader>> m_Shaders;
    std::unordered_map<std::string, unsigned int> m_Textures; // name -> textureID
    std::unordered_map<std::string, std::unique_ptr<Model>> m_Models;

    // 内置几何体
    Geometry m_Sphere;
    Geometry m_Cube;
    Geometry m_Plane;
    Geometry m_Quad;
    Geometry m_SkyboxCube;

    // 引用计数（可选）
    std::unordered_map<std::string, int> m_RefCounts;
};

#endif
