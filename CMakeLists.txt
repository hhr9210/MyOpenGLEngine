cmake_minimum_required(VERSION 3.20)
project(renderer)

set(CMAKE_CXX_STANDARD 17)

include_directories(include)

# ---- Local third-party paths ----
set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui)
set(ASSIMP_DIR ${CMAKE_CURRENT_SOURCE_DIR}/third_party/assimp)

if(NOT EXISTS "${IMGUI_DIR}/imgui.cpp")
    message(FATAL_ERROR
        "ImGui not found at ${IMGUI_DIR}\n"
        "Put imgui source (docking branch) into third_party/imgui")
endif()

if(NOT EXISTS "${ASSIMP_DIR}/CMakeLists.txt")
    message(FATAL_ERROR
        "Assimp not found at ${ASSIMP_DIR}\n"
        "Put assimp source (e.g. v5.2.5) into third_party/assimp")
endif()

add_library(imgui STATIC
        ${IMGUI_DIR}/imgui.cpp
        ${IMGUI_DIR}/imgui_draw.cpp
        ${IMGUI_DIR}/imgui_tables.cpp
        ${IMGUI_DIR}/imgui_widgets.cpp
        ${IMGUI_DIR}/imgui_demo.cpp
        ${IMGUI_DIR}/backends/imgui_impl_glfw.cpp
        ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(imgui PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends include)
target_compile_definitions(imgui PUBLIC IMGUI_IMPL_OPENGL_LOADER_GLAD)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INSTALL_PDB OFF CACHE BOOL "" FORCE)
set(ASSIMP_WARNINGS_AS_ERRORS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INJECT_DEBUG_POSTFIX OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_MMD_IMPORTER OFF CACHE BOOL "" FORCE)
add_subdirectory(${ASSIMP_DIR} ${CMAKE_BINARY_DIR}/assimp EXCLUDE_FROM_ALL)

link_directories(lib/lib-mingw-w64)

# ---- Engine library (no ImGui / platform dialogs) ----
set(ENGINE_LIB_SOURCES
        glad.c
        src/Log.cpp
        src/Command.cpp
        src/SceneCommands.cpp
        src/AssetManager.cpp
        src/Model.cpp
        src/TextureCache.cpp
        src/ResourceManager.cpp
        src/Scene.cpp
        src/MaterialBinder.cpp
        src/IBLBaker.cpp
        src/HotReload.cpp
        src/UniformBuffers.cpp
        src/Renderer.cpp
        src/passes/ShadowPass.cpp
        src/passes/ForwardPass.cpp
        src/passes/SkyboxPass.cpp
        src/passes/GridPass.cpp
        src/passes/OutlinePass.cpp
        src/passes/SSAOPass.cpp
        src/passes/SSRPass.cpp
        src/passes/TransparentPass.cpp
        src/passes/BloomPass.cpp
        src/passes/TonemapPass.cpp
        src/passes/FXAAPass.cpp
        src/passes/TAAPass.cpp
        src/passes/DebugViewPass.cpp
)

add_library(engine STATIC ${ENGINE_LIB_SOURCES})
target_include_directories(engine PUBLIC include)
target_link_libraries(engine PUBLIC glfw3 gdi32 opengl32 assimp)

# ---- Application (editor shell) ----
add_executable(renderer
        main.cpp
        src/EditorUI.cpp
        src/EditorGizmo.cpp
        src/PlatformDialog.cpp
)
target_link_libraries(renderer PRIVATE engine imgui comdlg32)

file(COPY
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders
        DESTINATION ${CMAKE_BINARY_DIR}
)

file(COPY
        ${CMAKE_CURRENT_SOURCE_DIR}/Resource
        DESTINATION ${CMAKE_BINARY_DIR}
)

