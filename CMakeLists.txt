cmake_minimum_required(VERSION 3.20)
project(renderer)

set(CMAKE_CXX_STANDARD 17)

# 1. 头文件搜索路径
include_directories(include)

# ImGui FetchContent
include(FetchContent)
FetchContent_Declare(
        imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG        docking
)
FetchContent_MakeAvailable(imgui)

# Create ImGui library
add_library(imgui STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/imgui_demo.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends include)
target_compile_definitions(imgui PUBLIC IMGUI_IMPL_OPENGL_LOADER_GLAD)

# Assimp FetchContent
set(ASSIMP_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(ASSIMP_BUILD_ASSIMP_TOOLS OFF CACHE BOOL "" FORCE)
set(ASSIMP_INSTALL_PDB OFF CACHE BOOL "" FORCE)
set(ASSIMP_WARNINGS_AS_ERRORS OFF CACHE BOOL "" FORCE)

FetchContent_Declare(
        assimp
        GIT_REPOSITORY https://github.com/assimp/assimp.git
        GIT_TAG        v5.2.5
)
FetchContent_MakeAvailable(assimp)

# 2. 库文件搜索路径
link_directories(lib/lib-mingw-w64)

# 3. 生成可执行文件
add_executable(renderer main.cpp glad.c)


set(GLFW_DIR "include/glfw3.h")


# 4. 链接库文件
target_link_libraries(renderer glfw3 gdi32 opengl32 imgui assimp)

# 5. 【关键】自动将 shaders 文件夹内容拷贝到编译运行目录
# 这样你在代码里直接用 "shaders/blinn_phong_vs.glsl" 就能找到了
file(COPY
        ${CMAKE_CURRENT_SOURCE_DIR}/shaders
        DESTINATION ${CMAKE_CURRENT_BINARY_DIR}
)

# 6. Copy Resource folder
file(COPY
        ${CMAKE_CURRENT_SOURCE_DIR}/Resource
        DESTINATION ${CMAKE_CURRENT_BINARY_DIR}
)