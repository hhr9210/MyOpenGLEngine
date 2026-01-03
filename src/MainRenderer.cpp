#include "../include/MainRenderer.h"
#include "../include/GlobalState.h"
#include "../include/ResourceManager.h"
#include <iostream>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

MainRenderer::MainRenderer() {
    
}

MainRenderer::~MainRenderer() {
    glDeleteFramebuffers(1, &m_Framebuffer);
    glDeleteTextures(1, &m_TextureColorBufferMultiSampled);
    glDeleteRenderbuffers(1, &m_RBO);
    glDeleteFramebuffers(1, &m_IntermediateFBO);
    glDeleteTextures(1, &m_ScreenTexture);
    glDeleteTextures(1, &m_BloomBlurTexture);
    glDeleteTextures(1, &m_IntermediateDepthTexture);
    glDeleteFramebuffers(1, &m_PickingFBO);
    glDeleteTextures(1, &m_PickingTexture);
    glDeleteRenderbuffers(1, &m_PickingDepthBuffer);
    
    // IBL Cleanup
    glDeleteTextures(1, &m_IrradianceMap);
    glDeleteTextures(1, &m_PrefilterMap);
    glDeleteTextures(1, &m_BRDFLUT);
}

void MainRenderer::Initialize(int width, int height) {
    m_ScrWidth = width;
    m_ScrHeight = height;

    // Initialize Sub-systems
    m_LightManager.Init();
    m_PostProcessor.Init();
    m_SSAORenderer.Resize(width, height);
    
    // Load Shaders via ResourceManager
    ResourceManager& rm = ResourceManager::GetInstance();
    m_PBRShader = rm.GetShader("pbr");
    m_SimpleDepthShader = rm.GetShader("shadow_depth");
    m_SSAOGeometryShader = rm.GetShader("ssao_geometry");
    
    // Try to load light source shader, fallback to PBR if not found
    m_LightSourceShader = rm.GetShader("light_source"); 
    if (!m_LightSourceShader) m_LightSourceShader = rm.GetShader("pbr");

    ConfigureFramebuffers(width, height);
    
    // Generate IBL Maps (One-time)
    GenerateIBLMaps();
}

void MainRenderer::Resize(int width, int height) {
    m_ScrWidth = width;
    m_ScrHeight = height;
    
    // Resize Sub-systems
    m_SSAORenderer.Resize(width, height);
    
    // Recreate Framebuffers
    ConfigureFramebuffers(width, height);
}

void MainRenderer::ConfigureFramebuffers(int width, int height) {
    // Delete old buffers if they exist
    if (m_Framebuffer) glDeleteFramebuffers(1, &m_Framebuffer);
    if (m_TextureColorBufferMultiSampled) glDeleteTextures(1, &m_TextureColorBufferMultiSampled);
    if (m_TextureColorBufferBlurMultiSampled) glDeleteTextures(1, &m_TextureColorBufferBlurMultiSampled);
    if (m_RBO) glDeleteRenderbuffers(1, &m_RBO);
    if (m_IntermediateFBO) glDeleteFramebuffers(1, &m_IntermediateFBO);
    if (m_ScreenTexture) glDeleteTextures(1, &m_ScreenTexture);
    if (m_BloomBlurTexture) glDeleteTextures(1, &m_BloomBlurTexture);
    if (m_IntermediateDepthTexture) glDeleteTextures(1, &m_IntermediateDepthTexture);
    if (m_PickingFBO) glDeleteFramebuffers(1, &m_PickingFBO);
    if (m_PickingTexture) glDeleteTextures(1, &m_PickingTexture);
    if (m_PickingDepthBuffer) glDeleteRenderbuffers(1, &m_PickingDepthBuffer);

    // 1. MSAA Framebuffer
    glGenFramebuffers(1, &m_Framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, m_Framebuffer);

    // Color attachment 0 (Scene)
    glGenTextures(1, &m_TextureColorBufferMultiSampled);
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, m_TextureColorBufferMultiSampled);
    glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE, 4, GL_RGBA16F, width, height, GL_TRUE);
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D_MULTISAMPLE, m_TextureColorBufferMultiSampled, 0);

    // Color attachment 1 (Bloom/Blur)
    glGenTextures(1, &m_TextureColorBufferBlurMultiSampled);
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, m_TextureColorBufferBlurMultiSampled);
    glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE, 4, GL_RGBA16F, width, height, GL_TRUE);
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D_MULTISAMPLE, m_TextureColorBufferBlurMultiSampled, 0);

    // Depth & Stencil RBO
    glGenRenderbuffers(1, &m_RBO);
    glBindRenderbuffer(GL_RENDERBUFFER, m_RBO);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, 4, GL_DEPTH24_STENCIL8, width, height);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_RBO);

    unsigned int attachments[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
    glDrawBuffers(2, attachments);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::cout << "ERROR::FRAMEBUFFER:: Framebuffer is not complete!" << std::endl;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // 2. Intermediate FBO (for resolving MSAA)
    glGenFramebuffers(1, &m_IntermediateFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, m_IntermediateFBO);

    // Screen Texture
    glGenTextures(1, &m_ScreenTexture);
    glBindTexture(GL_TEXTURE_2D, m_ScreenTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); 
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_ScreenTexture, 0);

    // Bloom Texture
    glGenTextures(1, &m_BloomBlurTexture);
    glBindTexture(GL_TEXTURE_2D, m_BloomBlurTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, m_BloomBlurTexture, 0);

    // Intermediate Depth Texture (for PostProcessing)
    glGenTextures(1, &m_IntermediateDepthTexture);
    glBindTexture(GL_TEXTURE_2D, m_IntermediateDepthTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, width, height, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, m_IntermediateDepthTexture, 0);

    glDrawBuffers(2, attachments);

    // 3. PingPong Buffers (for Blur)
    glGenFramebuffers(2, m_PingpongFBO);
    glGenTextures(2, m_PingpongColorbuffers);
    for (unsigned int i = 0; i < 2; i++) {
        glBindFramebuffer(GL_FRAMEBUFFER, m_PingpongFBO[i]);
        glBindTexture(GL_TEXTURE_2D, m_PingpongColorbuffers[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_PingpongColorbuffers[i], 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            std::cout << "ERROR::FRAMEBUFFER:: PingPong Framebuffer not complete!" << std::endl;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // 4. Picking Framebuffer
    glGenFramebuffers(1, &m_PickingFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, m_PickingFBO);

    // Picking Texture (Integer format for IDs)
    glGenTextures(1, &m_PickingTexture);
    glBindTexture(GL_TEXTURE_2D, m_PickingTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R32UI, width, height, 0, GL_RED_INTEGER, GL_UNSIGNED_INT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_PickingTexture, 0);

    // Picking Depth Buffer
    glGenRenderbuffers(1, &m_PickingDepthBuffer);
    glBindRenderbuffer(GL_RENDERBUFFER, m_PickingDepthBuffer);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_PickingDepthBuffer);

    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::cout << "ERROR::FRAMEBUFFER:: Picking Framebuffer is not complete!" << std::endl;

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void MainRenderer::Render(const Camera& camera, 
                         const std::vector<SceneObject>& sceneObjects, 
                         const SceneRenderRect& viewport,
                         float deltaTime, float currentFrame) {
    
    // Update Light Data
    m_LightManager.UpdateLights(sceneObjects);

    // 1. Shadow Pass
    RenderShadows(sceneObjects);

    const float sceneAspect = (float)m_ScrWidth / (float)m_ScrHeight;
    glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), sceneAspect, 0.1f, 100.0f);
    glm::mat4 view = camera.GetViewMatrix();

    // 2. SSAO Pass
    RenderSSAO(camera, sceneObjects, projection, view);

    // 3. Main Scene Pass
    RenderMainScene(camera, sceneObjects, viewport, projection, view);

    // 4. Post Processing
    RenderPostProcessing(camera, viewport, currentFrame);
    
    // 5. Point Light Overlays
    RenderPointLights(camera, sceneObjects, projection, view);
}

void MainRenderer::RenderShadows(const std::vector<SceneObject>& sceneObjects) {
    if (!m_SimpleDepthShader) return;
    
    m_LightManager.BeginShadowPass(*m_SimpleDepthShader);
    
    for (const auto& obj : sceneObjects) {
        if (obj.type == POINT_LIGHT || obj.type == DIRECTIONAL_LIGHT) continue;
        DrawSceneObject(obj, m_SimpleDepthShader);
    }
    
    m_LightManager.EndShadowPass();
}

void MainRenderer::RenderSSAO(const Camera& camera, const std::vector<SceneObject>& sceneObjects, const glm::mat4& projection, const glm::mat4& view) {
    if (!g_UseSSAO && !g_UseSSR) return;
    if (!m_SSAOGeometryShader) return;

    // 1. Geometry Pass
    glBindFramebuffer(GL_FRAMEBUFFER, m_SSAORenderer.gBuffer);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    
    m_SSAOGeometryShader->use();
    m_SSAOGeometryShader->setMat4("projection", projection);
    m_SSAOGeometryShader->setMat4("view", view);

    for (const auto& obj : sceneObjects) {
        if (obj.type == POINT_LIGHT || obj.type == DIRECTIONAL_LIGHT) continue;
        if (obj.material->type == TRANSPARENT_MATERIAL) continue;

        // Bind Albedo for G-Buffer
        m_SSAOGeometryShader->setVec3("albedo", obj.material->albedo);
        if (obj.material->albedoMap != 0) {
             glActiveTexture(GL_TEXTURE0);
             glBindTexture(GL_TEXTURE_2D, obj.material->albedoMap);
             m_SSAOGeometryShader->setBool("useAlbedoMap", true);
             m_SSAOGeometryShader->setInt("albedoMap", 0);
        } else {
             m_SSAOGeometryShader->setBool("useAlbedoMap", false);
        }

        DrawSceneObject(obj, m_SSAOGeometryShader);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    const auto& quad = ResourceManager::GetInstance().GetQuadGeometry();

    // 2. SSAO Compute & Blur
    if (g_UseSSAO) {
        // SSAO Compute
        glBindFramebuffer(GL_FRAMEBUFFER, m_SSAORenderer.ssaoFBO);
        glClear(GL_COLOR_BUFFER_BIT);
        Shader* ssaoShader = ResourceManager::GetInstance().GetShader("ssao");
        ssaoShader->use();
        glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, m_SSAORenderer.gPosition);
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, m_SSAORenderer.gNormal);
        glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, m_SSAORenderer.noiseTexture);
        
        for (unsigned int i = 0; i < 64; ++i)
            ssaoShader->setVec3("samples[" + std::to_string(i) + "]", m_SSAORenderer.ssaoKernel[i]);
        
        ssaoShader->setMat4("projection", projection);
        ssaoShader->setFloat("screenWidth", (float)m_ScrWidth);
        ssaoShader->setFloat("screenHeight", (float)m_ScrHeight);
        ssaoShader->setInt("kernelSize", g_SSAOKernelSize);
        ssaoShader->setFloat("radius", g_SSAORadius);
        ssaoShader->setFloat("bias", g_SSAOBias);
        ssaoShader->setFloat("power", g_SSAOPower);
        
        glBindVertexArray(quad.VAO);
        glDrawArrays(GL_TRIANGLES, 0, quad.vertexCount);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        // SSAO Blur
        glBindFramebuffer(GL_FRAMEBUFFER, m_SSAORenderer.ssaoBlurFBO);
        glClear(GL_COLOR_BUFFER_BIT);
        Shader* ssaoBlurShader = ResourceManager::GetInstance().GetShader("ssao_blur");
        ssaoBlurShader->use();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, m_SSAORenderer.ssaoColorBuffer);
        glBindVertexArray(quad.VAO);
        glDrawArrays(GL_TRIANGLES, 0, quad.vertexCount);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }


}

void MainRenderer::RenderMainScene(const Camera& camera, const std::vector<SceneObject>& sceneObjects, const SceneRenderRect& viewport, const glm::mat4& projection, const glm::mat4& view) {
    // 1. Setup Framebuffer
    glBindFramebuffer(GL_FRAMEBUFFER, m_Framebuffer);
    glViewport(0, 0, m_ScrWidth, m_ScrHeight); 
    
    // Clear
    glClearColor(0.1f, 0.1f, 0.1f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    
    // 2. Setup Shader
    Shader* pbrShader = ResourceManager::GetInstance().GetShader("pbr");
    Shader* blinnPhongShader = ResourceManager::GetInstance().GetShader("blinn_phong");
    Shader* toonShader = ResourceManager::GetInstance().GetShader("toon");
    
    if (!pbrShader) return;

    // Common PBR Setup
    pbrShader->use();
    pbrShader->setMat4("projection", projection);
    pbrShader->setMat4("view", view);
    pbrShader->setVec3("camPos", camera.Position);

    // Setup Blinn-Phong Shader Uniforms
    if (blinnPhongShader) {
        blinnPhongShader->use();
        blinnPhongShader->setInt("albedoMap", 0);
        blinnPhongShader->setInt("normalMap", 1);
        blinnPhongShader->setInt("shadowMap", 6);
        blinnPhongShader->setInt("skybox", 9);
    }

    // Setup Toon Shader Uniforms
    if (toonShader) {
        toonShader->use();
        toonShader->setInt("albedoMap", 0);
    }

    // Restore PBR for default
    pbrShader->use();

    // Upload Lights to PBR
    m_LightManager.UploadUniforms(*pbrShader);

    // Bind Maps (PBR specific mostly)
    pbrShader->setInt("albedoMap", 0);
    pbrShader->setInt("normalMap", 1);
    pbrShader->setInt("metallicMap", 2);
    pbrShader->setInt("roughnessMap", 3);
    pbrShader->setInt("aoMap", 4);
    pbrShader->setInt("heightMap", 5);

    glActiveTexture(GL_TEXTURE6);
    glBindTexture(GL_TEXTURE_2D, m_LightManager.GetDepthMap());
    pbrShader->setInt("shadowMap", 6);

    glActiveTexture(GL_TEXTURE7);
    glBindTexture(GL_TEXTURE_2D, g_UseSSAO ? m_SSAORenderer.ssaoColorBufferBlur : 0);
    pbrShader->setInt("ssaoMap", 7);
    pbrShader->setBool("useSSAO", g_UseSSAO);

    glActiveTexture(GL_TEXTURE9);
    glBindTexture(GL_TEXTURE_CUBE_MAP, ResourceManager::GetInstance().GetTexture("skybox_texture"));
    pbrShader->setInt("skybox", 9);
    pbrShader->setFloat("ambientIntensity", g_AmbientIntensity); 

    // Bind IBL Maps
    glActiveTexture(GL_TEXTURE10);
    glBindTexture(GL_TEXTURE_CUBE_MAP, m_IrradianceMap);
    pbrShader->setInt("irradianceMap", 10);
    
    glActiveTexture(GL_TEXTURE11);
    glBindTexture(GL_TEXTURE_CUBE_MAP, m_PrefilterMap);
    pbrShader->setInt("prefilterMap", 11);
    
    glActiveTexture(GL_TEXTURE12);
    glBindTexture(GL_TEXTURE_2D, m_BRDFLUT);
    pbrShader->setInt("brdfLUT", 12);

    // 3. Render Objects
    std::vector<const SceneObject*> opaqueObjects;
    std::vector<const SceneObject*> transparentObjects;

    for (const auto& obj : sceneObjects) {
        if (obj.type == POINT_LIGHT || obj.type == DIRECTIONAL_LIGHT) continue;
        if (obj.material->type == TRANSPARENT_MATERIAL || obj.material->opacity < 0.99f) {
            transparentObjects.push_back(&obj);
        } else {
            opaqueObjects.push_back(&obj);
        }
    }

    // Sort transparent objects back-to-front
    std::sort(transparentObjects.begin(), transparentObjects.end(),
        [&camera](const SceneObject* a, const SceneObject* b) {
            float distA = glm::length(camera.Position - a->position);
            float distB = glm::length(camera.Position - b->position);
            return distA > distB;
        });

    auto renderObject = [&](const SceneObject& obj, Shader* targetShader) {
        glm::mat4 model = glm::mat4(1.0f);
        model = glm::translate(model, obj.position);
        model = glm::rotate(model, glm::radians(obj.rotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
        model = glm::rotate(model, glm::radians(obj.rotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
        model = glm::rotate(model, glm::radians(obj.rotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
        model = glm::scale(model, obj.scale);
        targetShader->setMat4("model", model);

        // Determine Material Properties based on Type
        glm::vec3 color = obj.material->albedo;
        unsigned int albedoMap = obj.material->albedoMap;
        unsigned int normalMap = obj.material->normalMap;

        if (obj.material->type == BLINN_PHONG) {
            color = obj.material->diffuseColor;
            albedoMap = obj.material->diffuseMap;
            normalMap = obj.material->bpNormalMap;
        }

        targetShader->setVec3("albedo", color);

        // Bind Textures
        // 0: Albedo/Diffuse
        glActiveTexture(GL_TEXTURE0);
        if (albedoMap != 0) {
            glBindTexture(GL_TEXTURE_2D, albedoMap);
            targetShader->setBool("useAlbedoMap", true);
        } else {
            glBindTexture(GL_TEXTURE_2D, 0); // Unbind to be safe
            targetShader->setBool("useAlbedoMap", false);
        }

        // 1: Normal
        glActiveTexture(GL_TEXTURE1);
        if (normalMap != 0) {
            glBindTexture(GL_TEXTURE_2D, normalMap);
            targetShader->setBool("useNormalMap", true);
        } else {
            glBindTexture(GL_TEXTURE_2D, 0);
            targetShader->setBool("useNormalMap", false);
        }
        
        // PBR Specific Maps (Only relevant for PBR shader, but harmless to set if unused by others)
        if (obj.material->type == PBR || obj.material->type == TRANSPARENT_MATERIAL) {
            targetShader->setFloat("metallic", obj.material->metallic);
            targetShader->setFloat("roughness", obj.material->roughness);
            targetShader->setFloat("ao", obj.material->ao);

            glActiveTexture(GL_TEXTURE2);
            if (obj.material->metallicMap != 0) {
                glBindTexture(GL_TEXTURE_2D, obj.material->metallicMap);
                targetShader->setBool("useMetallicMap", true);
            } else targetShader->setBool("useMetallicMap", false);

            glActiveTexture(GL_TEXTURE3);
            if (obj.material->roughnessMap != 0) {
                glBindTexture(GL_TEXTURE_2D, obj.material->roughnessMap);
                targetShader->setBool("useRoughnessMap", true);
            } else targetShader->setBool("useRoughnessMap", false);

            glActiveTexture(GL_TEXTURE4);
            if (obj.material->aoMap != 0) {
                glBindTexture(GL_TEXTURE_2D, obj.material->aoMap);
                targetShader->setBool("useAoMap", true);
            } else targetShader->setBool("useAoMap", false);

            glActiveTexture(GL_TEXTURE5);
            if (obj.material->heightMap != 0 && obj.material->useHeightMap) {
                glBindTexture(GL_TEXTURE_2D, obj.material->heightMap);
                targetShader->setBool("useHeightMap", true);
                targetShader->setFloat("heightScale", obj.material->heightScale);
            } else targetShader->setBool("useHeightMap", false);
        }

        // Emission (Common)
        if (obj.material->emission > 0.0f) {
            targetShader->setVec3("emissionColor", obj.material->emissionColor * obj.material->emission);
        } else {
            targetShader->setVec3("emissionColor", glm::vec3(0.0f));
        }

        // Opacity (Common)
        targetShader->setFloat("opacity", obj.material->opacity);

        DrawSceneObject(obj, targetShader);
    };

    auto renderObjectWithMaterial = [&](const SceneObject& obj) {
         Shader* currentShader = pbrShader;
         if (obj.material->type == BLINN_PHONG && blinnPhongShader) {
             currentShader = blinnPhongShader;
             currentShader->use();
              currentShader->setMat4("view", view);
              currentShader->setMat4("projection", projection);
              currentShader->setVec3("viewPos", camera.Position);
              
              // Upload lights to BlinnPhong
              m_LightManager.UploadUniforms(*currentShader);
              currentShader->setFloat("shininess", obj.material->shininess);

         } else if (obj.material->type == TOON && toonShader) {
             currentShader = toonShader;
             currentShader->use();
              currentShader->setMat4("view", view);
              currentShader->setMat4("projection", projection);
              currentShader->setVec3("viewPos", camera.Position);
              
              // Upload lights to Toon
               m_LightManager.UploadUniforms(*currentShader);
               
               // Toon Uniforms from Material
               currentShader->setFloat("threshold", obj.material->toonThreshold);
               currentShader->setFloat("specularSize", obj.material->toonSpecularSize);
               currentShader->setVec3("specularColor", obj.material->toonSpecularColor);
               currentShader->setFloat("outlineWidth", obj.material->toonOutlineWidth);
               currentShader->setVec3("outlineColor", obj.material->toonOutlineColor);
          } else {
             // PBR or Transparent (uses PBR shader)
             currentShader = pbrShader;
             currentShader->use(); // Ensure PBR is active
         }
         
         renderObject(obj, currentShader);
         
         // If we switched shader, restore global texture bindings if necessary for PBR
         // Actually renderObject sets shader specific textures.
         // But global maps like IBL (slot 10,11,12) are bound globally.
         // If other shaders mess with slots > 10 it's an issue, but they probably don't.
     };

    // Render Opaque
    glDisable(GL_BLEND);
    for (const auto* obj : opaqueObjects) {
        renderObjectWithMaterial(*obj);
    }

    // 4. Render Skybox (Before Transparent to allow blending)
    glDepthFunc(GL_LEQUAL);
    Shader* skyboxShader = ResourceManager::GetInstance().GetShader("skybox");
    if (skyboxShader) {
        skyboxShader->use();
        skyboxShader->setMat4("view", glm::mat4(glm::mat3(view))); 
        skyboxShader->setMat4("projection", projection);
        
        const auto& cube = ResourceManager::GetInstance().GetSkyboxCubeGeometry();
        glBindVertexArray(cube.VAO);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_CUBE_MAP, ResourceManager::GetInstance().GetTexture("skybox_texture"));
        glDrawArrays(GL_TRIANGLES, 0, cube.vertexCount);
        glBindVertexArray(0);
    }
    glDepthFunc(GL_LESS);

    // Render Transparent
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (const auto* obj : transparentObjects) {
        if (obj->type == SPHERE) {
            glEnable(GL_CULL_FACE);
            glCullFace(GL_FRONT);
            renderObjectWithMaterial(*obj);
            glCullFace(GL_BACK);
            renderObjectWithMaterial(*obj);
        } else {
            // For complex meshes or planes, just render once for now, or assume sorting handles most.
            // If it's a closed mesh like Cube, we can do the same.
            if (obj->type == CUBE || obj->type == MODEL) {
                glEnable(GL_CULL_FACE);
                glCullFace(GL_FRONT);
                renderObjectWithMaterial(*obj);
                glCullFace(GL_BACK);
                renderObjectWithMaterial(*obj);
            } else {
                renderObjectWithMaterial(*obj);
            }
        }
    }
    glDisable(GL_BLEND);
    glCullFace(GL_BACK); // Restore default

    // 5. Blit MSAA to Intermediate FBO
    glBindFramebuffer(GL_READ_FRAMEBUFFER, m_Framebuffer);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_IntermediateFBO);
    
    // Blit Scene Color
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glDrawBuffer(GL_COLOR_ATTACHMENT0);
    glBlitFramebuffer(0, 0, m_ScrWidth, m_ScrHeight, 0, 0, m_ScrWidth, m_ScrHeight, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    
    // Blit Bloom Color
    glReadBuffer(GL_COLOR_ATTACHMENT1);
    glDrawBuffer(GL_COLOR_ATTACHMENT1);
    glBlitFramebuffer(0, 0, m_ScrWidth, m_ScrHeight, 0, 0, m_ScrWidth, m_ScrHeight, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    
    // Blit Depth Buffer
    glBlitFramebuffer(0, 0, m_ScrWidth, m_ScrHeight, 0, 0, m_ScrWidth, m_ScrHeight, GL_DEPTH_BUFFER_BIT, GL_NEAREST);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void MainRenderer::RenderPostProcessing(const Camera& camera, const SceneRenderRect& viewport, float currentFrame) {
    if (viewport.renderWGL <= 0 || viewport.renderHGL <= 0) return;

    const float sceneAspect = (float)viewport.renderWGL / (float)viewport.renderHGL;
    glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), sceneAspect, 0.1f, 100.0f);
    glm::mat4 view = camera.GetViewMatrix();
    
    unsigned int colorBuffers[2] = { m_ScreenTexture, m_BloomBlurTexture };
    
    m_PostProcessor.ExecutePostProcessing(colorBuffers, m_PingpongFBO, m_PingpongColorbuffers,
        m_IntermediateDepthTexture,
        m_SSAORenderer.gNormal,
        view, projection, camera.Position,
        currentFrame, viewport.renderXGL, viewport.renderYGL, viewport.renderWGL, viewport.renderHGL);
}

void MainRenderer::RenderPointLights(const Camera& camera, const std::vector<SceneObject>& sceneObjects, const glm::mat4& projection, const glm::mat4& view) {
    // Not implemented in detail as main.cpp didn't explicitly render lights as meshes
    // But we can add it here if needed.
}

void MainRenderer::DrawSceneObject(const SceneObject& obj, Shader* shader) {
    glm::mat4 model = glm::mat4(1.0f);
    model = glm::translate(model, obj.position);
    model = glm::rotate(model, glm::radians(obj.rotation.x), glm::vec3(1.0f, 0.0f, 0.0f));
    model = glm::rotate(model, glm::radians(obj.rotation.y), glm::vec3(0.0f, 1.0f, 0.0f));
    model = glm::rotate(model, glm::radians(obj.rotation.z), glm::vec3(0.0f, 0.0f, 1.0f));
    model = glm::scale(model, obj.scale);
    shader->setMat4("model", model);

    if (obj.type == SPHERE) {
        const auto& geo = ResourceManager::GetInstance().GetSphereGeometry();
        glBindVertexArray(geo.VAO);
        glDrawElements(GL_TRIANGLES, geo.vertexCount, GL_UNSIGNED_INT, 0);
    }
    else if (obj.type == CUBE) {
        const auto& geo = ResourceManager::GetInstance().GetCubeGeometry();
        glBindVertexArray(geo.VAO);
        glDrawArrays(GL_TRIANGLES, 0, geo.vertexCount);
    }
    else if (obj.type == PLANE) {
        const auto& geo = ResourceManager::GetInstance().GetPlaneGeometry();
        glBindVertexArray(geo.VAO);
        glDrawArrays(GL_TRIANGLES, 0, geo.vertexCount);
    }
    else if (obj.type == MODEL && obj.modelPtr) {
        obj.modelPtr->Draw(*shader);
    }
}

void MainRenderer::GenerateIBLMaps() {
    ResourceManager& rm = ResourceManager::GetInstance();
    Shader* irradianceShader = rm.GetShader("irradiance");
    Shader* prefilterShader = rm.GetShader("prefilter");
    Shader* brdfShader = rm.GetShader("brdf");
    
    if (!irradianceShader || !prefilterShader || !brdfShader) {
        std::cout << "IBL Shaders not found!" << std::endl;
        return;
    }

    unsigned int captureFBO, captureRBO;
    glGenFramebuffers(1, &captureFBO);
    glGenRenderbuffers(1, &captureRBO);

    glBindFramebuffer(GL_FRAMEBUFFER, captureFBO);
    glBindRenderbuffer(GL_RENDERBUFFER, captureRBO);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, 512, 512);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, captureRBO);

    // Projection and Views for capturing data onto the 6 cubemap faces
    glm::mat4 captureProjection = glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, 10.0f);
    glm::mat4 captureViews[] = {
        glm::lookAt(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3( 1.0f,  0.0f,  0.0f), glm::vec3(0.0f, -1.0f,  0.0f)),
        glm::lookAt(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(-1.0f,  0.0f,  0.0f), glm::vec3(0.0f, -1.0f,  0.0f)),
        glm::lookAt(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3( 0.0f,  1.0f,  0.0f), glm::vec3(0.0f,  0.0f,  1.0f)),
        glm::lookAt(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3( 0.0f, -1.0f,  0.0f), glm::vec3(0.0f,  0.0f, -1.0f)),
        glm::lookAt(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3( 0.0f,  0.0f,  1.0f), glm::vec3(0.0f, -1.0f,  0.0f)),
        glm::lookAt(glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3( 0.0f,  0.0f, -1.0f), glm::vec3(0.0f, -1.0f,  0.0f))
    };

    unsigned int envCubemap = rm.GetTexture("skybox_texture"); // Using loaded skybox as environment map

    // 1. Irradiance Map
    glGenTextures(1, &m_IrradianceMap);
    glBindTexture(GL_TEXTURE_CUBE_MAP, m_IrradianceMap);
    for (unsigned int i = 0; i < 6; ++i) {
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGB16F, 32, 32, 0, GL_RGB, GL_FLOAT, nullptr);
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glBindFramebuffer(GL_FRAMEBUFFER, captureFBO);
    glBindRenderbuffer(GL_RENDERBUFFER, captureRBO);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, 32, 32);

    irradianceShader->use();
    irradianceShader->setInt("environmentMap", 0);
    irradianceShader->setMat4("projection", captureProjection);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, envCubemap);

    glViewport(0, 0, 32, 32); 
    glBindVertexArray(rm.GetSkyboxCubeGeometry().VAO);
    for (unsigned int i = 0; i < 6; ++i) {
        irradianceShader->setMat4("view", captureViews[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, m_IrradianceMap, 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glDrawArrays(GL_TRIANGLES, 0, 36);
    }

    // 2. Prefilter Map
    glGenTextures(1, &m_PrefilterMap);
    glBindTexture(GL_TEXTURE_CUBE_MAP, m_PrefilterMap);
    for (unsigned int i = 0; i < 6; ++i) {
        glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, 0, GL_RGB16F, 128, 128, 0, GL_RGB, GL_FLOAT, nullptr);
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); 
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);

    prefilterShader->use();
    prefilterShader->setInt("environmentMap", 0);
    prefilterShader->setMat4("projection", captureProjection);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_CUBE_MAP, envCubemap);

    glBindVertexArray(rm.GetSkyboxCubeGeometry().VAO);
    unsigned int maxMipLevels = 5;
    for (unsigned int mip = 0; mip < maxMipLevels; ++mip) {
        // Resize framebuffer according to mip-level size.
        unsigned int mipWidth = 128 * std::pow(0.5, mip);
        unsigned int mipHeight = 128 * std::pow(0.5, mip);
        glBindRenderbuffer(GL_RENDERBUFFER, captureRBO);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, mipWidth, mipHeight);
        glViewport(0, 0, mipWidth, mipHeight);

        float roughness = (float)mip / (float)(maxMipLevels - 1);
        prefilterShader->setFloat("roughness", roughness);
        for (unsigned int i = 0; i < 6; ++i) {
            prefilterShader->setMat4("view", captureViews[i]);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_CUBE_MAP_POSITIVE_X + i, m_PrefilterMap, mip);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glDrawArrays(GL_TRIANGLES, 0, 36);
        }
    }

    // 3. BRDF LUT
    glGenTextures(1, &m_BRDFLUT);
    glBindTexture(GL_TEXTURE_2D, m_BRDFLUT);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RG16F, 512, 512, 0, GL_RG, GL_FLOAT, 0);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glBindFramebuffer(GL_FRAMEBUFFER, captureFBO);
    glBindRenderbuffer(GL_RENDERBUFFER, captureRBO);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, 512, 512);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_BRDFLUT, 0);

    glViewport(0, 0, 512, 512);
    brdfShader->use();
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    
    // Render Quad
    glBindVertexArray(rm.GetQuadGeometry().VAO);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    glBindVertexArray(0);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &captureFBO);
    glDeleteRenderbuffers(1, &captureRBO);
    
    // Restore Viewport
    glViewport(0, 0, m_ScrWidth, m_ScrHeight);
}

// Picking
void MainRenderer::RenderPicking(const Camera& camera, const std::vector<SceneObject>& sceneObjects) {
    if (m_PickingFBO == 0) return;

    glBindFramebuffer(GL_FRAMEBUFFER, m_PickingFBO);
    glViewport(0, 0, m_ScrWidth, m_ScrHeight);
    
    unsigned int clearId = 0;
    glClearBufferuiv(GL_COLOR, 0, &clearId);
    glClear(GL_DEPTH_BUFFER_BIT);
    
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);

    Shader* pickingShader = ResourceManager::GetInstance().GetShader("picking");
    if (!pickingShader) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glEnable(GL_BLEND);
        return;
    }
    
    pickingShader->use();
    const float sceneAspect = (float)m_ScrWidth / (float)m_ScrHeight;
    glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), sceneAspect, 0.1f, 100.0f);
    glm::mat4 view = camera.GetViewMatrix();
    
    pickingShader->setMat4("projection", projection);
    pickingShader->setMat4("view", view);

    for (size_t i = 0; i < sceneObjects.size(); ++i) {
        const SceneObject& obj = sceneObjects[i];
        if (obj.type == POINT_LIGHT || obj.type == DIRECTIONAL_LIGHT) continue;

        pickingShader->setInt("objectId", (int)i + 1); 
        DrawSceneObject(obj, pickingShader);
    }
    
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glEnable(GL_BLEND);
}

int MainRenderer::GetEntityIDAt(int x, int y) {
    if (m_PickingFBO == 0) return -1;

    glBindFramebuffer(GL_READ_FRAMEBUFFER, m_PickingFBO);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    
    unsigned int id = 0;
    int readY = m_ScrHeight - y - 1;
    if (readY < 0) readY = 0;
    if (readY >= m_ScrHeight) readY = m_ScrHeight - 1;
    
    glReadPixels(x, readY, 1, 1, GL_RED_INTEGER, GL_UNSIGNED_INT, &id);
    
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    
    return (int)id - 1;
}
