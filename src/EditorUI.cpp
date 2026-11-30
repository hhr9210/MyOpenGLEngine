#include "EditorUI.h"
#include "AssetManager.h"
#include "Log.h"
#include "PlatformDialog.h"
#include "RenderStats.h"
#include "ResourceManager.h"
#include "PathUtil.h"
#include "Model.h"
#include "ResourceHandle.h"
#include "Picking.h"
#include "Components.h"
#include "SceneCommands.h"
#include "TextureCache.h"

#include "imgui.h"
#include "imgui_internal.h"
#include "backends/imgui_impl_glfw.h"
#include "backends/imgui_impl_opengl3.h"

#include <filesystem>
#include <algorithm>
#include <cctype>
#include <cstring>
#include <cstdio>
#include <cmath>
#include <fstream>
#include <functional>
#include <memory>
#include <set>
#include <sstream>
#include <vector>

namespace fs = std::filesystem;

namespace {

// imgui.ini may come from an older build where panels were laid out differently.
// Only trust it when every one of our dock panels actually has a DockId.
bool IniHasDockFor(const char* windowName) {
    const char* ini = ImGui::GetIO().IniFilename;
    if (!ini || !*ini) return false;

    std::ifstream file(ini);
    if (!file.is_open()) return false;
    std::stringstream buffer;
    buffer << file.rdbuf();
    const std::string text = buffer.str();

    const std::string header = std::string("[Window][") + windowName + "]";
    const size_t pos = text.find(header);
    if (pos == std::string::npos) return false;

    const size_t end = text.find("\n[", pos + header.size());
    const std::string section =
        text.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
    return section.find("DockId=") != std::string::npos;
}

} // namespace

void EditorUI::Init(GLFWwindow* window) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigWindowsResizeFromEdges = true;
    io.ConfigDockingWithShift = false;

    ImGui::StyleColorsDark();
    // Larger base font for readability; prefer crisp glyph size over FontGlobalScale
    io.Fonts->AddFontFromFileTTF("c:\\Windows\\Fonts\\segoeui.ttf", 22.0f);

    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 6.0f;
    style.FrameRounding = 6.0f;
    style.PopupRounding = 6.0f;
    style.ScrollbarRounding = 6.0f;
    style.GrabRounding = 6.0f;
    style.TabRounding = 6.0f;
    style.FramePadding = ImVec2(10.0f, 6.0f);
    style.ItemSpacing = ImVec2(10.0f, 8.0f);
    style.ItemInnerSpacing = ImVec2(8.0f, 6.0f);
    style.WindowPadding = ImVec2(12.0f, 10.0f);
    style.ScrollbarSize = 16.0f;
    style.GrabMinSize = 14.0f;
    style.WindowMinSize = ImVec2(180.0f, 120.0f);
    style.ScaleAllSizes(1.15f);

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");
}

void EditorUI::Shutdown() {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

void EditorUI::BeginFrame() {
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void EditorUI::EndFrame(GLFWwindow* window) {
    int winW = 0, winH = 0;
    glfwGetFramebufferSize(window, &winW, &winH);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, winW, winH);
    glClearColor(0.12f, 0.12f, 0.14f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

void EditorUI::DrawPanels(Scene& scene, GLFWwindow* window, EditorLayout& layout) {
    // --- Async model uploads (assimp parsed off-thread) ---
    AssetManager::Poll();
    {
        std::string readyPath;
        while (auto model = AssetManager::TakeReady(readyPath)) {
            if (pendingModelEntity == NullEntity || !scene.Valid(pendingModelEntity))
                continue;
            if (!pendingModelPath.empty() &&
                PathUtil::Resolve(pendingModelPath) != readyPath)
                continue;

            auto& mesh = scene.meshes[pendingModelEntity];
            mesh.model = model;
            mesh.type = MeshType::Model;
            mesh.modelPath = PathUtil::MakeRelative(readyPath);
            if (model->HasBounds()) {
                mesh.boundsMin = model->BoundsMin();
                mesh.boundsMax = model->BoundsMax();
            }
            Transform& xf = scene.Xform(pendingModelEntity);
            if (xf.scale == glm::vec3(1.0f) || xf.scale == glm::vec3(0.5f)) {
                xf.scale = glm::vec3(0.5f);
                xf.MarkDirty();
            }
            pendingModelEntity = NullEntity;
            pendingModelPath.clear();
        }
    }

    auto snapshot = [&]() { return scene.Serialize(); };
    auto pushSnapshot = [&](std::string before, const char* label) {
        std::string after = scene.Serialize();
        auto cmd = std::make_unique<SceneSnapshotCommand>(scene, std::move(before),
                                                          std::move(after), label);
        if (!cmd->NoOp()) history.Push(std::move(cmd));
    };
    auto deleteSelected = [&]() {
        if (!scene.Valid(scene.selected)) return;
        std::string before = snapshot();
        scene.DestroyEntity(scene.selected);
        pushSnapshot(std::move(before), "Delete Entity");
    };

    ImGuiIO& io = ImGui::GetIO();
    if (!io.WantTextInput) {
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z, false)) {
            if (io.KeyShift) history.Redo();
            else history.Undo();
        } else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y, false)) {
            history.Redo();
        } else if (ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
            deleteSelected();
        }
    }

    // --- Main menu ---
    if (ImGui::BeginMainMenuBar()) {
        layout.menuBarHeight = ImGui::GetFrameHeight();
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("New Scene")) { scene.New(); history.Clear(); }
            if (ImGui::MenuItem("Save Scene")) {
                std::string path = SaveFileDialog();
                if (!path.empty()) scene.Save(path);
            }
            if (ImGui::MenuItem("Load Scene")) {
                std::string path = OpenFileDialog("Scene Files\0*.scene\0All Files\0*.*\0");
                if (!path.empty()) { scene.Load(path); history.Clear(); }
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Purge Unused Textures")) {
                std::set<unsigned int> keep;
                scene.CollectTextureIds(keep);
                TextureCache::CollectGarbage(keep);
            }
            if (ImGui::MenuItem("Exit")) glfwSetWindowShouldClose(window, true);
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Edit")) {
            if (ImGui::MenuItem("Undo", "Ctrl+Z", false, history.CanUndo())) history.Undo();
            if (ImGui::MenuItem("Redo", "Ctrl+Y", false, history.CanRedo())) history.Redo();
            ImGui::Separator();
            if (ImGui::MenuItem("Delete Selected", "Del", false, scene.Valid(scene.selected)))
                deleteSelected();
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("View")) {
            ImGui::MenuItem("Show Grid", nullptr, &scene.globals.showGrid);
            ImGui::MenuItem("Stats", nullptr, &showStats);
            ImGui::MenuItem("Log", nullptr, &showLog);
            const char* debugViews[] = { "Off", "Normals", "Depth", "SSAO", "HDR Color" };
            ImGui::SetNextItemWidth(170.0f);
            ImGui::Combo("Debug View", &scene.globals.debugView, debugViews, 5);
            if (ImGui::MenuItem("Reset Panel Layout"))
                layout.resetDockLayout = true;
            ImGui::EndMenu();
        }
        ImGui::TextDisabled("  |  ECS + HotReload");
        {
            char fps[32];
            snprintf(fps, sizeof(fps), "FPS: %.1f", ImGui::GetIO().Framerate);
            float textWidth = ImGui::CalcTextSize(fps).x;
            ImGui::SetCursorPosX(ImGui::GetWindowWidth() - textWidth - 16.0f);
            ImGui::TextUnformatted(fps);
        }
        ImGui::EndMainMenuBar();
    }

    // --- Dock space (panels are freely resizable by dragging borders) ---
    ImGuiID dockspaceId = ImGui::DockSpaceOverViewport(
        0, ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);

    const bool noIniYet = !ImGui::GetIO().IniFilename ||
                          !fs::exists(ImGui::GetIO().IniFilename);
    // Rebuild when the stored layout is missing any of our panels (stale ini
    // from an older editor version leaves windows floating).
    const bool layoutIncomplete = !IniHasDockFor("Scene Hierarchy") ||
                                  !IniHasDockFor("Inspector") ||
                                  !IniHasDockFor("Project") ||
                                  !IniHasDockFor("Viewport");
    if (layout.resetDockLayout || (!layout.dockLayoutBuilt && (noIniYet || layoutIncomplete))) {
        layout.resetDockLayout = false;
        layout.dockLayoutBuilt = true;

        ImGui::DockBuilderRemoveNode(dockspaceId);
        ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
        ImGui::DockBuilderSetNodeSize(dockspaceId, ImGui::GetMainViewport()->Size);

        ImGuiID dockMain = dockspaceId;
        ImGuiID dockLeft = 0, dockRight = 0, dockBottom = 0;
        ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Left, 0.20f, &dockLeft, &dockMain);
        ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Right, 0.24f, &dockRight, &dockMain);
        ImGui::DockBuilderSplitNode(dockMain, ImGuiDir_Down, 0.28f, &dockBottom, &dockMain);

        ImGui::DockBuilderDockWindow("Scene Hierarchy", dockLeft);
        ImGui::DockBuilderDockWindow("Inspector", dockRight);
        ImGui::DockBuilderDockWindow("Stats", dockRight);
        ImGui::DockBuilderDockWindow("Log", dockRight);
        ImGui::DockBuilderDockWindow("Project", dockBottom);
        ImGui::DockBuilderDockWindow("Viewport", dockMain);
        ImGui::DockBuilderFinish(dockspaceId);
    } else {
        layout.dockLayoutBuilt = true;
    }

    // --- Hierarchy ---
    if (ImGui::Begin("Scene Hierarchy")) {
        ImGui::Dummy(ImVec2(0.0f, 6.0f));
        ImGui::Text("Scene Hierarchy");
        ImGui::TextDisabled("Drag entities onto others to parent");
        ImGui::Separator();

        auto entityIcon = [&](Entity e) -> const char* {
            if (scene.HasLight(e)) return "[L] ";
            if (scene.HasMesh(e)) return "[M] ";
            return "[ ] ";
        };

        std::function<void(Entity)> drawNode = [&](Entity e) {
            if (!scene.Valid(e)) return;
            ImGui::PushID((int)e);
            const auto& kids = scene.Children(e);
            ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
            if (kids.empty()) flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
            if (scene.selected == e) flags |= ImGuiTreeNodeFlags_Selected;

            char label[160];
            std::snprintf(label, sizeof(label), "%s%s", entityIcon(e), scene.names[e].value.c_str());
            bool open = ImGui::TreeNodeEx((void*)(intptr_t)e, flags, "%s", label);
            if (ImGui::IsItemClicked())
                scene.selected = e;

            if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoDisableHover)) {
                ImGui::SetDragDropPayload("HIERARCHY_ENTITY", &e, sizeof(Entity));
                ImGui::Text("%s", scene.names[e].value.c_str());
                ImGui::EndDragDropSource();
            }
            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("HIERARCHY_ENTITY")) {
                    Entity child = *(const Entity*)payload->Data;
                    if (child != e) {
                        std::string before = snapshot();
                        scene.SetParent(child, e, true);
                        pushSnapshot(std::move(before), "Reparent Entity");
                    }
                }
                ImGui::EndDragDropTarget();
            }

            if (ImGui::BeginPopupContextItem()) {
                scene.selected = e;
                static char renameBuf[64];
                if (ImGui::IsWindowAppearing()) {
                    std::memset(renameBuf, 0, sizeof(renameBuf));
                    std::strncpy(renameBuf, scene.names[e].value.c_str(), sizeof(renameBuf) - 1);
                }
                ImGui::Text("Edit Entity");
                ImGui::Separator();
                if (ImGui::InputText("Name", renameBuf, IM_ARRAYSIZE(renameBuf), ImGuiInputTextFlags_EnterReturnsTrue)) {
                    std::string before = snapshot();
                    scene.names[e].value = renameBuf;
                    pushSnapshot(std::move(before), "Rename Entity");
                    ImGui::CloseCurrentPopup();
                }
                if (ImGui::MenuItem("Unparent")) {
                    std::string before = snapshot();
                    scene.SetParent(e, NullEntity, true);
                    pushSnapshot(std::move(before), "Unparent Entity");
                }
                if (ImGui::MenuItem("Delete")) {
                    std::string before = snapshot();
                    scene.DestroyEntity(e);
                    pushSnapshot(std::move(before), "Delete Entity");
                    ImGui::CloseCurrentPopup();
                    ImGui::EndPopup();
                    ImGui::PopID();
                    return;
                }
                ImGui::EndPopup();
            }

            if (open && !kids.empty()) {
                for (Entity c : kids)
                    drawNode(c);
                ImGui::TreePop();
            }
            ImGui::PopID();
        };

        // Drop on empty area → unparent to root
        ImGui::BeginChild("HierarchyTree", ImVec2(0, 220), true);
        std::vector<Entity> roots;
        scene.CollectRoots(roots);
        for (Entity e : roots)
            drawNode(e);
        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("HIERARCHY_ENTITY")) {
                Entity child = *(const Entity*)payload->Data;
                std::string before = snapshot();
                scene.SetParent(child, NullEntity, true);
                pushSnapshot(std::move(before), "Unparent Entity");
            }
            ImGui::EndDragDropTarget();
        }
        ImGui::EndChild();

        if (ImGui::BeginPopupContextWindow("SceneHierarchyContext",
                                          ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {
            if (ImGui::MenuItem("Create Empty")) {
                std::string before = snapshot();
                scene.selected = scene.AddEmptyEntity("Empty " + std::to_string(scene.entities.size()));
                pushSnapshot(std::move(before), "Create Entity");
            }
            if (ImGui::MenuItem("Add Sphere")) {
                std::string before = snapshot();
                scene.selected = scene.AddMeshEntity("Sphere " + std::to_string(scene.entities.size()), MeshType::Sphere, glm::vec3(0));
                pushSnapshot(std::move(before), "Create Entity");
            }
            if (ImGui::MenuItem("Add Cube")) {
                std::string before = snapshot();
                scene.selected = scene.AddMeshEntity("Cube " + std::to_string(scene.entities.size()), MeshType::Cube, glm::vec3(0));
                pushSnapshot(std::move(before), "Create Entity");
            }
            if (ImGui::MenuItem("Add Point Light")) {
                std::string before = snapshot();
                scene.selected = scene.AddLightEntity("Point Light " + std::to_string(scene.entities.size()), LightType::Point, glm::vec3(0, 5, 0));
                pushSnapshot(std::move(before), "Create Entity");
            }
            if (ImGui::MenuItem("Add Spot Light")) {
                std::string before = snapshot();
                scene.selected = scene.AddLightEntity("Spot Light " + std::to_string(scene.entities.size()), LightType::Spot, glm::vec3(0, 5, 0));
                pushSnapshot(std::move(before), "Create Entity");
            }
            if (ImGui::MenuItem("Add Directional Light")) {
                std::string before = snapshot();
                scene.selected = scene.AddLightEntity("Dir Light " + std::to_string(scene.entities.size()), LightType::Directional, glm::vec3(0));
                pushSnapshot(std::move(before), "Create Entity");
            }
            ImGui::EndPopup();
        }

        ImGui::Separator();
        ImGui::Spacing();
        ImGui::Text("Global Settings");
        ImGui::Separator();
        if (ImGui::CollapsingHeader("Post-Processing", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SliderFloat("Exposure", &scene.globals.exposure, 0.1f, 10.0f);
            ImGui::SliderFloat("Gamma", &scene.globals.gamma, 0.1f, 4.0f);
            ImGui::Checkbox("ACES Tonemap", &scene.globals.useACES);
            ImGui::Checkbox("Bloom", &scene.globals.bloom);
            ImGui::Checkbox("TAA", &scene.globals.taa);
            ImGui::Checkbox("SSAO", &scene.globals.ssao);
            ImGui::Checkbox("SSR", &scene.globals.ssr);
            ImGui::SliderFloat("Render Scale", &scene.globals.renderScale, 0.5f, 1.0f, "%.2f");
            if (scene.globals.taa)
                ImGui::SliderFloat("TAA Feedback", &scene.globals.taaFeedback, 0.5f, 0.99f);
            ImGui::BeginDisabled(scene.globals.taa);
            ImGui::Checkbox("Anti-Aliasing (FXAA)", &scene.globals.fxaa);
            ImGui::EndDisabled();
            if (scene.globals.taa)
                ImGui::TextDisabled("FXAA skipped while TAA is on");
            if (scene.globals.bloom) {
                ImGui::Text("Bloom Settings");
                ImGui::DragFloat("Threshold", &scene.globals.bloomThreshold, 0.1f, 0.0f, 10.0f);
                ImGui::DragFloat("Intensity", &scene.globals.bloomIntensity, 0.1f, 0.0f, 10.0f);
                ImGui::SliderInt("Blur Iterations", &scene.globals.bloomBlurIterations, 2, 50);
            }
            ImGui::Separator();
            ImGui::Checkbox("SSAO", &scene.globals.ssao);
            if (scene.globals.ssao) {
                ImGui::SliderFloat("SSAO Radius", &scene.globals.ssaoRadius, 0.05f, 2.0f);
                ImGui::SliderFloat("SSAO Bias", &scene.globals.ssaoBias, 0.001f, 0.1f);
                ImGui::SliderFloat("SSAO Strength", &scene.globals.ssaoStrength, 0.0f, 2.0f);
                ImGui::SliderInt("SSAO Samples", &scene.globals.ssaoKernelSize, 8, 64);
            }
            ImGui::Separator();
            ImGui::Checkbox("SSR", &scene.globals.ssr);
            if (scene.globals.ssr) {
                ImGui::SliderFloat("SSR Intensity", &scene.globals.ssrIntensity, 0.0f, 2.0f);
                ImGui::SliderFloat("SSR Max Distance", &scene.globals.ssrMaxDistance, 5.0f, 100.0f);
                ImGui::SliderFloat("SSR Thickness", &scene.globals.ssrThickness, 0.05f, 1.5f);
                ImGui::SliderInt("SSR Steps", &scene.globals.ssrMaxSteps, 8, 64);
            }
            ImGui::Separator();
            if (ImGui::CollapsingHeader("Cascaded Shadows", ImGuiTreeNodeFlags_DefaultOpen)) {
                ImGui::SliderInt("Cascades", &scene.globals.csmCascades, 2, 4);
                ImGui::SliderFloat("Split Lambda", &scene.globals.csmLambda, 0.0f, 1.0f);
                ImGui::SliderFloat("Max Distance", &scene.globals.csmMaxDistance, 10.0f, 200.0f);
                ImGui::SliderFloat("Shadow Bias", &scene.globals.csmBias, 0.0001f, 0.02f, "%.4f");
                ImGui::Checkbox("Show Cascades", &scene.globals.csmShowCascades);
            }
        }
        if (ImGui::CollapsingHeader("Environment", ImGuiTreeNodeFlags_DefaultOpen)) {
            ImGui::SliderFloat("Ambient Intensity", &scene.globals.ambientIntensity, 0.0f, 2.0f);
        }
    }
    ImGui::End();

    // --- Project ---
    if (ImGui::Begin("Project")) {
        static std::string currentDir = "Resource";
        static bool dirInit = false;
        if (!dirInit) {
            auto root = PathUtil::ProjectRoot();
            if (fs::exists(root / "Resource"))
                currentDir = (root / "Resource").string();
            else if (fs::exists("../Resource"))
                currentDir = "../Resource";
            else if (fs::exists("Resource"))
                currentDir = "Resource";
            dirInit = true;
        }

        if (fs::exists(currentDir)) {
            if (ImGui::Button("Refresh")) {}
            ImGui::SameLine();
            std::string resourceRoot = (PathUtil::ProjectRoot() / "Resource").string();
            if (PathUtil::NormalizeSlashes(currentDir) != PathUtil::NormalizeSlashes(resourceRoot) &&
                currentDir != "Resource" && currentDir != "../Resource") {
                if (ImGui::Button(".."))
                    currentDir = fs::path(currentDir).parent_path().string();
                ImGui::SameLine();
                ImGui::Text("%s", currentDir.c_str());
            } else {
                ImGui::Text("Resource/");
            }
            ImGui::Separator();

            float padding = 10.0f;
            float thumbnailSize = 80.0f;
            float cellSize = thumbnailSize + padding;
            float panelWidth = ImGui::GetContentRegionAvail().x;
            int columnCount = (int)(panelWidth / cellSize);
            if (columnCount < 1) columnCount = 1;

            const double nowSeconds = ImGui::GetTime();
            if (currentDir != projectCacheDir || nowSeconds - projectCacheTime > 1.0) {
                projectCacheEntries.clear();
                std::error_code ec;
                for (const auto& entry : fs::directory_iterator(currentDir, ec)) {
                    ProjectEntry pe;
                    pe.name = entry.path().filename().string();
                    pe.fullPath = entry.path().string();
                    pe.isDirectory = entry.is_directory(ec);
                    projectCacheEntries.push_back(std::move(pe));
                }
                std::stable_sort(projectCacheEntries.begin(), projectCacheEntries.end(),
                                 [](const ProjectEntry& a, const ProjectEntry& b) {
                                     if (a.isDirectory != b.isDirectory) return a.isDirectory;
                                     return a.name < b.name;
                                 });
                projectCacheDir = currentDir;
                projectCacheTime = nowSeconds;
            }

            if (ImGui::BeginTable("AssetTable", columnCount)) {
                for (const auto& entry : projectCacheEntries) {
                    ImGui::TableNextColumn();
                    const std::string& filename = entry.name;
                    const std::string& fullPath = entry.fullPath;

                    if (entry.isDirectory) {
                        ImGui::PushStyleColor(ImGuiCol_Button, (ImVec4)ImColor::HSV(0.1f, 0.6f, 0.6f));
                        if (ImGui::Button((filename + "/").c_str(), ImVec2(thumbnailSize, thumbnailSize)))
                            currentDir = fullPath;
                        ImGui::PopStyleColor();
                    } else {
                        std::string ext = fs::path(fullPath).extension().string();
                        std::transform(ext.begin(), ext.end(), ext.begin(),
                                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                        bool isImage = (ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".tga" ||
                                        ext == ".bmp" || ext == ".hdr" || ext == ".psd" || ext == ".gif");
                        unsigned int thumbID = 0;
                        if (isImage) {
                            auto cached = thumbnailIds.find(fullPath);
                            if (cached != thumbnailIds.end()) {
                                thumbID = cached->second;
                            } else {
                                auto attempt = thumbnailAttempts.find(fullPath);
                                if (attempt == thumbnailAttempts.end() ||
                                    nowSeconds - attempt->second > 2.0) {
                                    thumbnailAttempts[fullPath] = nowSeconds;
                                    thumbID = ResourceManager::LoadTexture(fullPath, true).gl();
                                    if (thumbID != 0) thumbnailIds[fullPath] = thumbID;
                                }
                            }
                        }

                        if (thumbID != 0) {
                            ImGui::ImageButton(filename.c_str(), (ImTextureID)(intptr_t)thumbID,
                                               ImVec2(thumbnailSize, thumbnailSize));
                        } else {
                            ImVec4 color(0.5f, 0.5f, 0.5f, 1.0f);
                            if (ext == ".obj" || ext == ".fbx" || ext == ".gltf" || ext == ".glb")
                                color = ImVec4(0.8f, 0.6f, 0.2f, 1.0f);
                            else if (ext == ".glsl" || ext == ".vert" || ext == ".frag")
                                color = ImVec4(0.2f, 0.7f, 0.2f, 1.0f);
                            else if (ext == ".scene")
                                color = ImVec4(0.2f, 0.4f, 0.8f, 1.0f);
                            else if (ext == ".cpp" || ext == ".h")
                                color = ImVec4(0.2f, 0.2f, 0.6f, 1.0f);
                            ImGui::PushStyleColor(ImGuiCol_Button, color);
                            std::string label = ext.empty() ? "FILE" : ext.substr(1);
                            std::transform(label.begin(), label.end(), label.begin(),
                                           [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
                            ImGui::Button(label.c_str(), ImVec2(thumbnailSize, thumbnailSize));
                            ImGui::PopStyleColor();
                        }

                        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
                            // Drag relative path for portability
                            std::string rel = PathUtil::MakeRelative(fullPath);
                            ImGui::SetDragDropPayload("FILE_PATH", rel.c_str(), rel.size() + 1);
                            if (thumbID != 0)
                                ImGui::Image((ImTextureID)(intptr_t)thumbID, ImVec2(64, 64));
                            ImGui::Text("%s", filename.c_str());
                            ImGui::EndDragDropSource();
                        }
                    }
                    ImGui::TextWrapped("%s", filename.c_str());
                }
                ImGui::EndTable();
            }
        } else {
            ImGui::Text("Resource directory not found!");
        }
    }
    ImGui::End();

    // --- Inspector ---
    if (ImGui::Begin("Inspector")) {
        auto DrawTextureSlot = [](const char* label, TextureHandle& handle, std::string& pathRef, float* param, bool isColor, bool srgb) {
            ImGui::PushID(label);
            ImGui::Text("%s", label);
            ImGui::Dummy(ImVec2(0.0f, 2.0f));

            bool clicked = false;
            bool dropped = false;
            const ImVec2 thumb(64, 64);

            if (handle.valid()) {
                if (ImGui::ImageButton("##img", (ImTextureID)(intptr_t)handle.gl(), thumb, ImVec2(0, 1), ImVec2(1, 0)))
                    clicked = true;
            } else {
                if (ImGui::Button("Load Map", thumb))
                    clicked = true;
            }

            if (ImGui::BeginDragDropTarget()) {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("FILE_PATH")) {
                    std::string path = PathUtil::MakeRelative((const char*)payload->Data);
                    TextureHandle newTex = ResourceManager::LoadTexture(path, srgb);
                    if (newTex) { handle = newTex; pathRef = path; }
                    dropped = true;
                }
                ImGui::EndDragDropTarget();
            }

            if (clicked && !dropped) {
                std::string path = OpenFileDialog();
                if (!path.empty()) {
                    path = PathUtil::MakeRelative(path);
                    TextureHandle newTex = ResourceManager::LoadTexture(path, srgb);
                    if (newTex) { handle = newTex; pathRef = path; }
                }
            }

            ImGui::SameLine();
            ImGui::BeginGroup();
            if (handle.valid()) {
                if (ImGui::Button("Clear")) { handle = {}; pathRef.clear(); }
            }
            if (param) {
                ImGui::Dummy(ImVec2(0.0f, 2.0f));
                ImGui::PushItemWidth(180);
                if (isColor) ImGui::ColorEdit3("##param", param);
                else ImGui::SliderFloat("##param", param, 0.0f, 1.0f);
                ImGui::PopItemWidth();
            }
            ImGui::EndGroup();
            ImGui::PopID();
            ImGui::Dummy(ImVec2(0.0f, 8.0f));
            ImGui::Separator();
            ImGui::Dummy(ImVec2(0.0f, 8.0f));
        };

        if (scene.Valid(scene.selected)) {
            Entity e = scene.selected;
            Transform& xf = scene.Xform(e);
            ImGui::Text("Selected: %s  (Entity %u)", scene.names[e].value.c_str(), e);
            ImGui::Separator();
            ImGui::Text("Transform (Local)");
            {
                int mode = (int)gizmo.mode;
                if (ImGui::RadioButton("Move", mode == 0)) gizmo.mode = GizmoMode::Translate;
                ImGui::SameLine();
                if (ImGui::RadioButton("Rotate", mode == 1)) gizmo.mode = GizmoMode::Rotate;
                ImGui::SameLine();
                if (ImGui::RadioButton("Scale", mode == 2)) gizmo.mode = GizmoMode::Scale;
            }
            Entity parent = scene.Parent(e);
            if (parent != NullEntity)
                ImGui::Text("Parent: %s", scene.names[parent].value.c_str());
            else
                ImGui::TextDisabled("Parent: (root)");
            auto transformField = [&](const char* label, glm::vec3& value, float speed) {
                if (ImGui::DragFloat3(label, (float*)&value, speed)) xf.MarkDirty();
                if (ImGui::IsItemActivated()) {
                    dragStartTransform = xf;
                    dragTransformValid = true;
                }
                if (ImGui::IsItemDeactivatedAfterEdit() && dragTransformValid) {
                    auto cmd = std::make_unique<TransformCommand>(scene, e, dragStartTransform, xf);
                    if (!cmd->NoOp()) history.Push(std::move(cmd));
                    dragTransformValid = false;
                }
            };
            transformField("Local Position", xf.position, 0.1f);
            transformField("Local Rotation", xf.rotation, 0.5f);
            transformField("Local Scale", xf.scale, 0.1f);
            glm::vec3 wp = scene.WorldPosition(e);
            ImGui::Text("World Pos: %.2f, %.2f, %.2f", wp.x, wp.y, wp.z);
            if (parent != NullEntity && ImGui::Button("Unparent"))
                scene.SetParent(e, NullEntity, true);
            ImGui::Separator();

            if (scene.HasLight(e)) {
                auto& L = scene.lights[e];
                ImGui::Text("Light Component");
                ImGui::ColorEdit3("Light Color", (float*)&L.color);
                ImGui::DragFloat("Intensity", &L.intensity, 0.5f, 0.0f, 500.0f);
                if (L.type == LightType::Point || L.type == LightType::Spot)
                    ImGui::DragFloat("Range", &L.range, 0.5f, 0.5f, 200.0f);
                if (L.type == LightType::Directional || L.type == LightType::Spot)
                    ImGui::DragFloat3("Direction", (float*)&L.direction, 0.05f, -1.0f, 1.0f);
                if (L.type == LightType::Spot) {
                    ImGui::DragFloat("Inner Cone (deg)", &L.spotInnerDeg, 0.5f, 1.0f, 80.0f);
                    ImGui::DragFloat("Outer Cone (deg)", &L.spotOuterDeg, 0.5f, 1.0f, 89.0f);
                    if (L.spotOuterDeg < L.spotInnerDeg)
                        L.spotOuterDeg = L.spotInnerDeg;
                }
            }

            if (scene.HasMesh(e)) {
                auto& mesh = scene.meshes[e];
                const char* meshNames[] = { "Sphere", "Cube", "External Model" };
                ImGui::Text("Mesh Component: %s", meshNames[(int)mesh.type]);
                if (mesh.type == MeshType::Model) {
                    if (!mesh.modelPath.empty()) ImGui::TextWrapped("File: %s", mesh.modelPath.c_str());
                    else ImGui::Text("No model loaded.");
                }

                auto requestModelOnto = [&](const std::string& rawPath) {
                    std::string path = PathUtil::MakeRelative(rawPath);
                    AssetManager::RequestModel(path);
                    pendingModelEntity = e;
                    pendingModelPath = path;
                };

                if (ImGui::Button("Load External Model...")) {
                    std::string path = OpenFileDialog("Model Files\0*.obj;*.fbx;*.gltf;*.glb;*.dae;*.3ds\0All Files\0*.*\0");
                    if (!path.empty()) requestModelOnto(path);
                }
                if (pendingModelEntity == e && !pendingModelPath.empty())
                    ImGui::TextDisabled("Loading %s ...", pendingModelPath.c_str());
                if (ImGui::BeginDragDropTarget()) {
                    if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("FILE_PATH"))
                        requestModelOnto((const char*)payload->Data);
                    ImGui::EndDragDropTarget();
                }
                if (mesh.type != MeshType::Sphere && ImGui::Button("Revert to Sphere")) {
                    mesh.type = MeshType::Sphere;
                    mesh.model = nullptr;
                    mesh.modelPath.clear();
                }
                ImGui::Separator();

                if (!scene.HasMaterial(e))
                    scene.materials[e] = MaterialComponent{};
                auto& mat = scene.materials[e];

                ImGui::Text("Material Component");
                const char* matTypeNames[] = { "PBR", "Blinn-Phong", "Toon" };
                int currentMatType = (int)mat.type;
                if (ImGui::Combo("Shader Type", &currentMatType, matTypeNames, IM_ARRAYSIZE(matTypeNames)))
                    mat.type = (MaterialType)currentMatType;
                ImGui::Checkbox("Transparent", &mat.transparent);
                if (mat.transparent)
                    ImGui::SliderFloat("Opacity", &mat.opacity, 0.0f, 1.0f);
                ImGui::Separator();

                if (mat.type == PBR) {
                    ImGui::Text("PBR Parameters");
                    ImGui::Dummy(ImVec2(0.0f, 5.0f));
                    DrawTextureSlot("Albedo", mat.albedoMap, mat.albedoPath, (float*)&mat.albedo, true, true);
                    DrawTextureSlot("Normal", mat.normalMap, mat.normalPath, nullptr, false, false);
                    if (mat.normalMap.valid()) {
                        ImGui::DragFloat("Normal Strength", &mat.normalStrength, 0.05f, 0.0f, 5.0f);
                        ImGui::Dummy(ImVec2(0.0f, 5.0f));
                    }
                    DrawTextureSlot("Metallic", mat.metallicMap, mat.metallicPath, &mat.metallic, false, false);
                    DrawTextureSlot("Roughness", mat.roughnessMap, mat.roughnessPath, &mat.roughness, false, false);
                    DrawTextureSlot("AO", mat.aoMap, mat.aoPath, &mat.ao, false, false);
                    DrawTextureSlot("Height", mat.heightMap, mat.heightPath, nullptr, false, false);
                    if (mat.heightMap.valid()) {
                        ImGui::Checkbox("Use Height Map", &mat.useHeightMap);
                        if (mat.useHeightMap)
                            ImGui::DragFloat("Height Scale", &mat.heightScale, 0.005f, 0.0f, 0.2f);
                        ImGui::Dummy(ImVec2(0.0f, 5.0f));
                    }
                } else if (mat.type == TOON) {
                    ImGui::Text("Toon Parameters");
                    ImGui::Dummy(ImVec2(0.0f, 5.0f));
                    DrawTextureSlot("Base Color", mat.diffuseMap, mat.diffusePath, (float*)&mat.diffuseColor, true, true);
                    ImGui::ColorEdit3("Shadow Tint", (float*)&mat.toonShadowTint);
                    ImGui::SliderFloat("Shade Threshold", &mat.toonShadeThreshold, -0.2f, 0.8f);
                    ImGui::ColorEdit3("Specular Color", (float*)&mat.toonSpecularColor);
                    ImGui::DragFloat("Specular Power", &mat.shininess, 1.0f, 8.0f, 256.0f);
                    ImGui::SliderFloat("Specular Threshold", &mat.toonSpecularThreshold, 0.05f, 0.95f);
                    ImGui::Separator();
                    ImGui::Text("Outline");
                    ImGui::ColorEdit3("Outline Color", (float*)&mat.toonOutlineColor);
                    ImGui::SliderFloat("Outline Width", &mat.toonOutlineWidth, 0.0f, 0.06f);
                    ImGui::Dummy(ImVec2(0.0f, 8.0f));
                } else {
                    ImGui::Text("Blinn-Phong Parameters");
                    ImGui::Dummy(ImVec2(0.0f, 5.0f));
                    DrawTextureSlot("Diffuse Map", mat.diffuseMap, mat.diffusePath, (float*)&mat.diffuseColor, true, true);
                    DrawTextureSlot("Normal Map", mat.bpNormalMap, mat.normalPath, nullptr, false, false);
                    ImGui::Text("Shininess");
                    ImGui::DragFloat("##Shininess", &mat.shininess, 1.0f, 2.0f, 256.0f);
                    ImGui::Dummy(ImVec2(0.0f, 8.0f));
                }
            }
        }
    }
    ImGui::End();

    // --- Stats overlay ---
    if (showStats) {
        if (ImGui::Begin("Stats", &showStats, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::Text("FPS: %.1f  (%.2f ms)", io.Framerate,
                        io.Framerate > 0.0f ? 1000.0f / io.Framerate : 0.0f);
            ImGui::Text("Draw calls: %d", RenderStats::drawCalls);
            ImGui::Text("Triangles: %d", RenderStats::triangles);
            ImGui::Separator();
            ImGui::Text("Entities: %d", (int)scene.entities.size());
            ImGui::Text("Texture cache: %d", (int)TextureCache::Count());
            ImGui::Text("Render scale: %.2f", scene.globals.renderScale);

            if (!RenderStats::passTimings.empty()) {
                ImGui::Separator();
                ImGui::Text("GPU passes (ms)");
                float total = 0.0f;
                for (const auto& t : RenderStats::passTimings) {
                    ImGui::Text("%-14s %.2f", t.name.c_str(), t.ms);
                    total += t.ms;
                }
                ImGui::Separator();
                ImGui::Text("GPU total      %.2f", total);
            }
        }
        ImGui::End();
    }

    // --- Log overlay ---
    if (showLog) {
        if (ImGui::Begin("Log", &showLog)) {
            if (ImGui::Button("Clear")) Log::Clear();
            ImGui::Separator();
            ImGui::BeginChild("LogScroll");
            const auto entries = Log::Snapshot();
            for (const Log::Entry& e : entries) {
                ImVec4 color = (e.level == Log::Level::Error) ? ImVec4(1.0f, 0.45f, 0.45f, 1.0f)
                             : (e.level == Log::Level::Warn)  ? ImVec4(1.0f, 0.85f, 0.4f, 1.0f)
                                                              : ImVec4(0.8f, 0.8f, 0.8f, 1.0f);
                ImGui::TextColored(color, "%s", e.text.c_str());
            }
            ImGui::EndChild();
        }
        ImGui::End();
    }
}

void EditorUI::DrawViewport(Scene& scene, Renderer& renderer, Camera& camera, EditorLayout& layout) {
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoCollapse |
        ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;

    layout.gizmoBusy = false;

    if (ImGui::Begin("Viewport", nullptr, flags)) {
        layout.viewportFocused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);

        ImVec2 avail = ImGui::GetContentRegionAvail();
        const float scale = std::clamp(scene.globals.renderScale, 0.5f, 1.0f);
        int rw = std::max(1, static_cast<int>(avail.x * scale));
        int rh = std::max(1, static_cast<int>(avail.y * scale));

        if ((unsigned)rw != renderer.Width() || (unsigned)rh != renderer.Height())
            renderer.Resize(rw, rh);

        renderer.RenderFrame(scene, camera);

        unsigned int tex = renderer.ViewportTexture();
        ImGui::Image((ImTextureID)(intptr_t)tex, avail, ImVec2(0, 1), ImVec2(1, 0));

        ImVec2 rmin = ImGui::GetItemRectMin();
        ImVec2 rmax = ImGui::GetItemRectMax();
        layout.imageMinX = rmin.x;
        layout.imageMinY = rmin.y;
        layout.imageMaxX = rmax.x;
        layout.imageMaxY = rmax.y;
        layout.viewportHovered = ImGui::IsItemHovered();

        float aspect = (float)renderer.Width() / (float)std::max(1u, renderer.Height());

        // Toolbar (Move / Rotate / Scale) — top-left of viewport
        bool toolbarUsed = gizmo.DrawToolbar(rmin, layout.viewportFocused || layout.viewportHovered);
        if (toolbarUsed) layout.gizmoBusy = true;

        if (scene.Valid(scene.selected)) {
            bool skipGizmo = scene.HasLight(scene.selected) &&
                scene.lights[scene.selected].type == LightType::Directional;
            if (!skipGizmo) {
                // Capture TRS on drag start so the whole gesture is one undo step.
                if (!prevGizmoActive && gizmo.active)
                    gizmoStartTransform = scene.Xform(scene.selected);
                bool wasActive = prevGizmoActive;

                gizmo.Manipulate(scene, scene.selected, camera, aspect, rmin, rmax);

                if (wasActive && !gizmo.active) {
                    auto cmd = std::make_unique<TransformCommand>(
                        scene, scene.selected, gizmoStartTransform,
                        scene.Xform(scene.selected));
                    if (!cmd->NoOp()) history.Push(std::move(cmd));
                }
                if (gizmo.hovered || gizmo.active)
                    layout.gizmoBusy = true;
                prevGizmoActive = gizmo.active;
            }
        }

        if (layout.viewportHovered && !layout.gizmoBusy && ImGui::IsMouseClicked(0) && !toolbarUsed) {
            ImVec2 mouse = ImGui::GetMousePos();
            Picking::Ray ray = Picking::ScreenToRay(
                mouse.x, mouse.y, rmin.x, rmin.y, rmax.x, rmax.y, camera, aspect);
            scene.selected = Picking::PickEntity(scene, ray);
        }

        float imgW = rmax.x - rmin.x;
        float imgH = rmax.y - rmin.y;
        if (imgW > 1.0f && imgH > 1.0f) {
            glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), aspect, 0.1f, 100.0f);
            glm::mat4 view = camera.GetViewMatrix();
            ImDrawList* drawList = ImGui::GetWindowDrawList();

            for (Entity e : scene.entities) {
                if (!scene.HasLight(e)) continue;
                const auto& L = scene.lights.at(e);
                if (L.type == LightType::Directional) continue;

                glm::vec4 clip = projection * view * glm::vec4(scene.WorldPosition(e), 1.0f);
                if (clip.w <= 0.0f) continue;
                glm::vec3 ndc = glm::vec3(clip) / clip.w;
                if (ndc.x < -1.0f || ndc.x > 1.0f || ndc.y < -1.0f || ndc.y > 1.0f) continue;

                float sx = rmin.x + (ndc.x + 1.0f) * 0.5f * imgW;
                float sy = rmin.y + (1.0f - ndc.y) * 0.5f * imgH;

                ImU32 fill = (L.type == LightType::Spot)
                    ? IM_COL32(255, 160, 40, 220)
                    : IM_COL32(255, 255, 0, 200);
                if (e == scene.selected)
                    drawList->AddCircle(ImVec2(sx, sy), 14.0f, IM_COL32(255, 120, 40, 255), 0, 2.5f);
                drawList->AddCircleFilled(ImVec2(sx, sy), 10.0f, fill);
                drawList->AddCircle(ImVec2(sx, sy), 10.0f, IM_COL32(255, 255, 255, 255));
            }
        }
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

