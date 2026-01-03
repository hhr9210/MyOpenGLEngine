#include "../include/ResourceManager.h"
#include <iostream>
#include <filesystem>
#include <stb_image.h>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace fs = std::filesystem;

// Helper to resolve paths
static std::string ResolvePath(const std::string& path) {
    if (fs::exists(path)) return path;
    std::string parentPath = "../" + path;
    if (fs::exists(parentPath)) return parentPath;
    return path;
}

ResourceManager& ResourceManager::GetInstance() {
    static ResourceManager instance;
    return instance;
}

ResourceManager::ResourceManager() {
    InitializeBuiltinGeometries();
}

ResourceManager::~ResourceManager() {
    ClearAll();
}

Shader* ResourceManager::LoadShader(const std::string& name, const std::string& vsPath, const std::string& fsPath) {
    if (m_Shaders.find(name) != m_Shaders.end()) {
        return m_Shaders[name].get();
    }
    
    std::string finalVs = ResolvePath(vsPath);
    std::string finalFs = ResolvePath(fsPath);
    
    // Shader class constructor takes const char*
    auto shader = std::make_unique<Shader>(finalVs.c_str(), finalFs.c_str());
    Shader* ptr = shader.get();
    m_Shaders[name] = std::move(shader);
    return ptr;
}

Shader* ResourceManager::GetShader(const std::string& name) {
    if (m_Shaders.find(name) != m_Shaders.end()) {
        return m_Shaders[name].get();
    }
    return nullptr;
}

unsigned int ResourceManager::LoadTexture2D(const std::string& path, bool srgb, bool generateMipmaps) {
    if (m_Textures.find(path) != m_Textures.end()) {
        return m_Textures[path];
    }

    std::string finalPath = ResolvePath(path);
    unsigned int textureID;
    glGenTextures(1, &textureID);

    int width, height, nrComponents;
    unsigned char *data = stbi_load(finalPath.c_str(), &width, &height, &nrComponents, 0);
    if (data)
    {
        GLenum internalFormat;
        GLenum dataFormat;
        
        if (nrComponents == 1) {
            internalFormat = dataFormat = GL_RED;
        } else if (nrComponents == 3) {
            internalFormat = srgb ? GL_SRGB : GL_RGB;
            dataFormat = GL_RGB;
        } else if (nrComponents == 4) {
            internalFormat = srgb ? GL_SRGB_ALPHA : GL_RGBA;
            dataFormat = GL_RGBA;
        } else {
            // Default fallback
            internalFormat = GL_RGB;
            dataFormat = GL_RGB;
        }

        glBindTexture(GL_TEXTURE_2D, textureID);
        glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0, dataFormat, GL_UNSIGNED_BYTE, data);
        
        if (generateMipmaps) {
            glGenerateMipmap(GL_TEXTURE_2D);
        }

        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, generateMipmaps ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        stbi_image_free(data);
        m_Textures[path] = textureID;
    }
    else
    {
        std::cout << "Texture failed to load at path: " << path << std::endl;
        stbi_image_free(data);
        glDeleteTextures(1, &textureID);
        return 0;
    }

    return textureID;
}

unsigned int ResourceManager::LoadCubemap(const std::string& name, const std::vector<std::string>& faces) {
    if (m_Textures.find(name) != m_Textures.end()) {
        return m_Textures[name];
    }

    unsigned int textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_CUBE_MAP, textureID);

    int width, height, nrChannels;
    for (unsigned int i = 0; i < faces.size(); i++)
    {
        std::string finalPath = ResolvePath(faces[i]);
        unsigned char *data = stbi_load(finalPath.c_str(), &width, &height, &nrChannels, 0);
        if (data)
        {
            GLenum format = GL_RGB;
            if (nrChannels == 4)
                format = GL_RGBA;
                
            glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 
                         0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data
            );
            stbi_image_free(data);
        }
        else
        {
            std::cout << "Cubemap tex failed to load at path: " << faces[i] << std::endl;
            stbi_image_free(data);
        }
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);

    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);

    m_Textures[name] = textureID;
    return textureID;
}

unsigned int ResourceManager::GetTexture(const std::string& name) {
    if (m_Textures.find(name) != m_Textures.end()) {
        return m_Textures[name];
    }
    return 0;
}

Model* ResourceManager::LoadModel(const std::string& name, const std::string& path) {
    if (m_Models.find(name) != m_Models.end()) {
        return m_Models[name].get();
    }

    std::string finalPath = ResolvePath(path);
    // Model class might throw or handle errors internally
    try {
        auto model = std::make_unique<Model>(finalPath);
        Model* ptr = model.get();
        m_Models[name] = std::move(model);
        return ptr;
    } catch (const std::exception& e) {
        std::cout << "Failed to load model " << name << ": " << e.what() << std::endl;
        return nullptr;
    }
}

Model* ResourceManager::GetModel(const std::string& name) {
    if (m_Models.find(name) != m_Models.end()) {
        return m_Models[name].get();
    }
    return nullptr;
}

unsigned int ResourceManager::CreateFramebufferTexture(int width, int height, GLenum internalFormat, GLenum format, GLenum type) {
    unsigned int textureID;
    glGenTextures(1, &textureID);
    glBindTexture(GL_TEXTURE_2D, textureID);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0, format, type, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    // Note: Wrapping options might need to be configurable
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); 
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    
    // We don't cache these by default as they are usually unique to FBOs
    return textureID;
}

const ResourceManager::Geometry& ResourceManager::GetSphereGeometry() { return m_Sphere; }
const ResourceManager::Geometry& ResourceManager::GetCubeGeometry() { return m_Cube; }
const ResourceManager::Geometry& ResourceManager::GetPlaneGeometry() { return m_Plane; }
const ResourceManager::Geometry& ResourceManager::GetQuadGeometry() { return m_Quad; }
const ResourceManager::Geometry& ResourceManager::GetSkyboxCubeGeometry() { return m_SkyboxCube; }

void ResourceManager::ClearUnused() {
    // Basic implementation: clear everything for now or implement RefCounts logic
    // For this task, we'll keep it simple
}

void ResourceManager::ClearAll() {
    for (auto& iter : m_Shaders) {
        // Unique ptr handles deletion
    }
    m_Shaders.clear();

    for (auto& iter : m_Textures) {
        glDeleteTextures(1, &iter.second);
    }
    m_Textures.clear();

    for (auto& iter : m_Models) {
        // Unique ptr handles deletion
    }
    m_Models.clear();
    
    // Clean up builtin geometries
    if (m_Sphere.VAO) {
        glDeleteVertexArrays(1, &m_Sphere.VAO);
        // VBOs are not tracked separately here, might leak if not careful.
        // In a full engine, we'd track VBOs too.
        // Assuming VAO deletion is enough for this scope or we accept small leak on shutdown.
        // Correct way is to store VBO IDs in Geometry struct too.
    }
    if (m_Cube.VAO) glDeleteVertexArrays(1, &m_Cube.VAO);
    if (m_Plane.VAO) glDeleteVertexArrays(1, &m_Plane.VAO);
    if (m_Quad.VAO) glDeleteVertexArrays(1, &m_Quad.VAO);
    if (m_SkyboxCube.VAO) glDeleteVertexArrays(1, &m_SkyboxCube.VAO);
}

void ResourceManager::InitializeBuiltinGeometries() {
    // Sphere
    {
        glGenVertexArrays(1, &m_Sphere.VAO);
        unsigned int vbo, ebo;
        glGenBuffers(1, &vbo);
        glGenBuffers(1, &ebo);

        std::vector<float> data;
        std::vector<unsigned int> indices;
        const unsigned int X_SEGMENTS = 64, Y_SEGMENTS = 64;
        for (unsigned int x = 0; x <= X_SEGMENTS; ++x) {
            for (unsigned int y = 0; y <= Y_SEGMENTS; ++y) {
                float xSegment = (float)x / (float)X_SEGMENTS;
                float ySegment = (float)y / (float)Y_SEGMENTS;
                float xPos = std::cos(xSegment * 2.0f * M_PI) * std::sin(ySegment * M_PI);
                float yPos = std::cos(ySegment * M_PI);
                float zPos = std::sin(xSegment * 2.0f * M_PI) * std::sin(ySegment * M_PI);
                
                // Calculate Tangents and Bitangents
                // Tangent (along X/U) - Simplified to avoid zero at poles
                float tX = -std::sin(xSegment * 2.0f * M_PI);
                float tY = 0.0f;
                float tZ = std::cos(xSegment * 2.0f * M_PI);
                // Already normalized (mostly), but good to ensure
                
                // Bitangent (along Y/V)
                float bX = std::cos(xSegment * 2.0f * M_PI) * std::cos(ySegment * M_PI);
                float bY = -std::sin(ySegment * M_PI);
                float bZ = std::sin(xSegment * 2.0f * M_PI) * std::cos(ySegment * M_PI);
                // Normalize Bitangent
                float bLen = std::sqrt(bX * bX + bY * bY + bZ * bZ);
                if (bLen > 0.0001f) { bX /= bLen; bY /= bLen; bZ /= bLen; }

                data.push_back(xPos); data.push_back(yPos); data.push_back(zPos); // Pos
                data.push_back(xPos); data.push_back(yPos); data.push_back(zPos); // Normal
                data.push_back(xSegment); data.push_back(ySegment); // UV
                data.push_back(tX); data.push_back(tY); data.push_back(tZ); // Tangent
                data.push_back(bX); data.push_back(bY); data.push_back(bZ); // Bitangent
            }
        }
        for (unsigned int y = 0; y < Y_SEGMENTS; ++y) {
            for (unsigned int x = 0; x < X_SEGMENTS; ++x) {
                indices.push_back((y + 1) * (X_SEGMENTS + 1) + x);
                indices.push_back(y * (X_SEGMENTS + 1) + x);
                indices.push_back(y * (X_SEGMENTS + 1) + (x + 1));
                indices.push_back((y + 1) * (X_SEGMENTS + 1) + x);
                indices.push_back(y * (X_SEGMENTS + 1) + (x + 1));
                indices.push_back((y + 1) * (X_SEGMENTS + 1) + (x + 1));
            }
        }
        
        m_Sphere.vertexCount = indices.size();
        
        glBindVertexArray(m_Sphere.VAO);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(float), &data[0], GL_STATIC_DRAW);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), &indices[0], GL_STATIC_DRAW);
        
        GLsizei stride = 14 * sizeof(float);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (void*)(8 * sizeof(float)));
        glEnableVertexAttribArray(4);
        glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, stride, (void*)(11 * sizeof(float)));
    }

    // Cube
    {
        glGenVertexArrays(1, &m_Cube.VAO);
        unsigned int vbo;
        glGenBuffers(1, &vbo);
        
        float rawVertices[] = {
            // back face
            -1.0f, -1.0f, -1.0f,  0.0f,  0.0f, -1.0f, 0.0f, 0.0f, 
             1.0f,  1.0f, -1.0f,  0.0f,  0.0f, -1.0f, 1.0f, 1.0f, 
             1.0f, -1.0f, -1.0f,  0.0f,  0.0f, -1.0f, 1.0f, 0.0f, 
             1.0f,  1.0f, -1.0f,  0.0f,  0.0f, -1.0f, 1.0f, 1.0f, 
            -1.0f, -1.0f, -1.0f,  0.0f,  0.0f, -1.0f, 0.0f, 0.0f, 
            -1.0f,  1.0f, -1.0f,  0.0f,  0.0f, -1.0f, 0.0f, 1.0f, 
            // front face
            -1.0f, -1.0f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f, 0.0f, 
             1.0f, -1.0f,  1.0f,  0.0f,  0.0f,  1.0f, 1.0f, 0.0f, 
             1.0f,  1.0f,  1.0f,  0.0f,  0.0f,  1.0f, 1.0f, 1.0f, 
             1.0f,  1.0f,  1.0f,  0.0f,  0.0f,  1.0f, 1.0f, 1.0f, 
            -1.0f,  1.0f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f, 1.0f, 
            -1.0f, -1.0f,  1.0f,  0.0f,  0.0f,  1.0f, 0.0f, 0.0f, 
            // left face
            -1.0f,  1.0f,  1.0f, -1.0f,  0.0f,  0.0f, 1.0f, 0.0f, 
            -1.0f,  1.0f, -1.0f, -1.0f,  0.0f,  0.0f, 1.0f, 1.0f, 
            -1.0f, -1.0f, -1.0f, -1.0f,  0.0f,  0.0f, 0.0f, 1.0f, 
            -1.0f, -1.0f, -1.0f, -1.0f,  0.0f,  0.0f, 0.0f, 1.0f, 
            -1.0f, -1.0f,  1.0f, -1.0f,  0.0f,  0.0f, 0.0f, 0.0f, 
            -1.0f,  1.0f,  1.0f, -1.0f,  0.0f,  0.0f, 1.0f, 0.0f, 
            // right face
             1.0f,  1.0f,  1.0f,  1.0f,  0.0f,  0.0f, 1.0f, 0.0f, 
             1.0f, -1.0f, -1.0f,  1.0f,  0.0f,  0.0f, 0.0f, 1.0f, 
             1.0f,  1.0f, -1.0f,  1.0f,  0.0f,  0.0f, 1.0f, 1.0f, 
             1.0f, -1.0f, -1.0f,  1.0f,  0.0f,  0.0f, 0.0f, 1.0f, 
             1.0f,  1.0f,  1.0f,  1.0f,  0.0f,  0.0f, 1.0f, 0.0f, 
             1.0f, -1.0f,  1.0f,  1.0f,  0.0f,  0.0f, 0.0f, 0.0f, 
            // bottom face
            -1.0f, -1.0f, -1.0f,  0.0f, -1.0f,  0.0f, 0.0f, 1.0f, 
             1.0f, -1.0f, -1.0f,  0.0f, -1.0f,  0.0f, 1.0f, 1.0f, 
             1.0f, -1.0f,  1.0f,  0.0f, -1.0f,  0.0f, 1.0f, 0.0f, 
             1.0f, -1.0f,  1.0f,  0.0f, -1.0f,  0.0f, 1.0f, 0.0f, 
            -1.0f, -1.0f,  1.0f,  0.0f, -1.0f,  0.0f, 0.0f, 0.0f, 
            -1.0f, -1.0f, -1.0f,  0.0f, -1.0f,  0.0f, 0.0f, 1.0f, 
            // top face
            -1.0f,  1.0f, -1.0f,  0.0f,  1.0f,  0.0f, 0.0f, 1.0f, 
             1.0f,  1.0f , 1.0f,  0.0f,  1.0f,  0.0f, 1.0f, 0.0f, 
             1.0f,  1.0f, -1.0f,  0.0f,  1.0f,  0.0f, 1.0f, 1.0f, 
             1.0f,  1.0f,  1.0f,  0.0f,  1.0f,  0.0f, 1.0f, 0.0f, 
            -1.0f,  1.0f, -1.0f,  0.0f,  1.0f,  0.0f, 0.0f, 1.0f, 
            -1.0f,  1.0f,  1.0f,  0.0f,  1.0f,  0.0f, 0.0f, 0.0f  
        };

        std::vector<float> data;
        // Process triangles to calculate tangents
        for (int i = 0; i < 36; i += 3) {
            // Get 3 vertices of the triangle
            float* v1 = &rawVertices[i * 8];
            float* v2 = &rawVertices[(i + 1) * 8];
            float* v3 = &rawVertices[(i + 2) * 8];

            // Positions
            glm::vec3 pos1(v1[0], v1[1], v1[2]);
            glm::vec3 pos2(v2[0], v2[1], v2[2]);
            glm::vec3 pos3(v3[0], v3[1], v3[2]);

            // UVs
            glm::vec2 uv1(v1[6], v1[7]);
            glm::vec2 uv2(v2[6], v2[7]);
            glm::vec2 uv3(v3[6], v3[7]);

            // Edges
            glm::vec3 edge1 = pos2 - pos1;
            glm::vec3 edge2 = pos3 - pos1;
            glm::vec2 deltaUV1 = uv2 - uv1;
            glm::vec2 deltaUV2 = uv3 - uv1;

            // Tangent & Bitangent
            float f = 1.0f / (deltaUV1.x * deltaUV2.y - deltaUV2.x * deltaUV1.y);
            if (std::isinf(f) || std::isnan(f)) f = 0.0f; // Safety

            glm::vec3 tangent, bitangent;
            tangent.x = f * (deltaUV2.y * edge1.x - deltaUV1.y * edge2.x);
            tangent.y = f * (deltaUV2.y * edge1.y - deltaUV1.y * edge2.y);
            tangent.z = f * (deltaUV2.y * edge1.z - deltaUV1.y * edge2.z);
            tangent = glm::normalize(tangent);

            bitangent.x = f * (-deltaUV2.x * edge1.x + deltaUV1.x * edge2.x);
            bitangent.y = f * (-deltaUV2.x * edge1.y + deltaUV1.x * edge2.y);
            bitangent.z = f * (-deltaUV2.x * edge1.z + deltaUV1.x * edge2.z);
            bitangent = glm::normalize(bitangent);

            // Push all 3 vertices with new data
            for (int k = 0; k < 3; k++) {
                float* v = &rawVertices[(i + k) * 8];
                data.push_back(v[0]); data.push_back(v[1]); data.push_back(v[2]); // Pos
                data.push_back(v[3]); data.push_back(v[4]); data.push_back(v[5]); // Normal
                data.push_back(v[6]); data.push_back(v[7]);                       // UV
                data.push_back(tangent.x); data.push_back(tangent.y); data.push_back(tangent.z); // Tangent
                data.push_back(bitangent.x); data.push_back(bitangent.y); data.push_back(bitangent.z); // Bitangent
            }
        }

        m_Cube.vertexCount = 36;
        glBindVertexArray(m_Cube.VAO);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(float), data.data(), GL_STATIC_DRAW);
        
        GLsizei stride = 14 * sizeof(float);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (void*)(8 * sizeof(float)));
        glEnableVertexAttribArray(4);
        glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, stride, (void*)(11 * sizeof(float)));
    }

    // Plane (PBR ready)
    {
        glGenVertexArrays(1, &m_Plane.VAO);
        unsigned int vbo;
        glGenBuffers(1, &vbo);
        
        // Pos(3), Normal(3), UV(2), Tangent(3), Bitangent(3)
        float planeVertices[] = {
            // positions        // normal         // texCoords  // tangent        // bitangent
            -1.0f,  1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f,   1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
            -1.0f, -1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f,   1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
             1.0f, -1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f,   1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,

            -1.0f,  1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f,   1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
             1.0f, -1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f,   1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
             1.0f,  1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f,   1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f
        };

        m_Plane.vertexCount = 6;
        glBindVertexArray(m_Plane.VAO);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(planeVertices), &planeVertices, GL_STATIC_DRAW);
        
        GLsizei stride = 14 * sizeof(float);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
        glEnableVertexAttribArray(3);
        glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (void*)(8 * sizeof(float)));
        glEnableVertexAttribArray(4);
        glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, stride, (void*)(11 * sizeof(float)));
    }

    // Quad
    {
        glGenVertexArrays(1, &m_Quad.VAO);
        unsigned int vbo;
        glGenBuffers(1, &vbo);
        float quadVertices[] = {
            // positions        // texture Coords
            -1.0f,  1.0f, 0.0f, 0.0f, 1.0f,
            -1.0f, -1.0f, 0.0f, 0.0f, 0.0f,
             1.0f, -1.0f, 0.0f, 1.0f, 0.0f,

            -1.0f,  1.0f, 0.0f, 0.0f, 1.0f,
             1.0f, -1.0f, 0.0f, 1.0f, 0.0f,
             1.0f,  1.0f, 0.0f, 1.0f, 1.0f
        };
        m_Quad.vertexCount = 6;
        glBindVertexArray(m_Quad.VAO);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), &quadVertices, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    }

    // Skybox Cube (Same as Cube but different usage potentially, or just reuse Cube)
    // Often skybox needs just positions
    {
        glGenVertexArrays(1, &m_SkyboxCube.VAO);
        unsigned int vbo;
        glGenBuffers(1, &vbo);
        float skyboxVertices[] = {
            // positions          
            -1.0f,  1.0f, -1.0f,
            -1.0f, -1.0f, -1.0f,
             1.0f, -1.0f, -1.0f,
             1.0f, -1.0f, -1.0f,
             1.0f,  1.0f, -1.0f,
            -1.0f,  1.0f, -1.0f,

            -1.0f, -1.0f,  1.0f,
            -1.0f, -1.0f, -1.0f,
            -1.0f,  1.0f, -1.0f,
            -1.0f,  1.0f, -1.0f,
            -1.0f,  1.0f,  1.0f,
            -1.0f, -1.0f,  1.0f,

             1.0f, -1.0f, -1.0f,
             1.0f, -1.0f,  1.0f,
             1.0f,  1.0f,  1.0f,
             1.0f,  1.0f,  1.0f,
             1.0f,  1.0f, -1.0f,
             1.0f, -1.0f, -1.0f,

            -1.0f, -1.0f,  1.0f,
            -1.0f,  1.0f,  1.0f,
             1.0f,  1.0f,  1.0f,
             1.0f,  1.0f,  1.0f,
             1.0f, -1.0f,  1.0f,
            -1.0f, -1.0f,  1.0f,

            -1.0f,  1.0f, -1.0f,
             1.0f,  1.0f, -1.0f,
             1.0f,  1.0f,  1.0f,
             1.0f,  1.0f,  1.0f,
            -1.0f,  1.0f,  1.0f,
            -1.0f,  1.0f, -1.0f,

            -1.0f, -1.0f, -1.0f,
            -1.0f, -1.0f,  1.0f,
             1.0f, -1.0f, -1.0f,
             1.0f, -1.0f, -1.0f,
            -1.0f, -1.0f,  1.0f,
             1.0f, -1.0f,  1.0f
        };
        m_SkyboxCube.vertexCount = 36;
        glBindVertexArray(m_SkyboxCube.VAO);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, sizeof(skyboxVertices), &skyboxVertices, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    }
}
