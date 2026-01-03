cmake_minimum_required(VERSION 3.20)
project(renderer)

set(CMAKE_CXX_STANDARD 17)

# 1. 头文件搜索路径
include_directories(include)
include_directories(${CMAKE_CURRENT_SOURCE_DIR})

# ImGui Setup sss
set(LOCAL_IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/lib/imgui")
if(EXISTS "${LOCAL_IMGUI_DIR}/imgui.cpp")
    set(imgui_SOURCE_DIR "${LOCAL_IMGUI_DIR}")
    message(STATUS "Found local ImGui at ${imgui_SOURCE_DIR}")
else()
    set(imgui_SOURCE_DIR "${CMAKE_BINARY_DIR}/_deps/imgui-src")
    if(NOT EXISTS "${imgui_SOURCE_DIR}")
        include(FetchContent)
        FetchContent_Declare(
                imgui
                GIT_REPOSITORY https://github.com/ocornut/imgui.git
                GIT_TAG        docking
        )
        FetchContent_MakeAvailable(imgui)
    endif()
endif()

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

# Check for local Assimp in lib/assimp
set(LOCAL_ASSIMP_DIR "${CMAKE_CURRENT_SOURCE_DIR}/lib/assimp")
if(EXISTS "${LOCAL_ASSIMP_DIR}/CMakeLists.txt")
    message(STATUS "Found local Assimp at ${LOCAL_ASSIMP_DIR}")
    # Put build artifacts in a hidden folder to avoid clutter
    add_subdirectory("${LOCAL_ASSIMP_DIR}" "${CMAKE_BINARY_DIR}/_internal/assimp")
    set(ASSIMP_DLL_PATH "${CMAKE_BINARY_DIR}/_internal/assimp/bin/libassimp-5.dll")
else()
    set(assimp_SOURCE_DIR "${CMAKE_BINARY_DIR}/_deps/assimp-src")
    if(EXISTS "${assimp_SOURCE_DIR}")
        add_subdirectory("${assimp_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/_internal/assimp")
        set(ASSIMP_DLL_PATH "${CMAKE_BINARY_DIR}/_internal/assimp/bin/libassimp-5.dll")
    else()
        include(FetchContent)
        FetchContent_Declare(
                assimp
                GIT_REPOSITORY https://github.com/assimp/assimp.git
                GIT_TAG        v5.2.5
        )
        FetchContent_MakeAvailable(assimp)
        set(ASSIMP_DLL_PATH "${CMAKE_BINARY_DIR}/_internal/assimp/bin/libassimp-5.dll")
    endif()
endif()

# 2. 库文件搜索路径
link_directories(lib/lib-mingw-w64)

# 3. 生成可执行文件
file(GLOB_RECURSE SOURCES "src/*.cpp")
# Trigger CMake re-glob for new GlobalController.cpp
add_executable(renderer main.cpp glad.c ${SOURCES})


set(GLFW_DIR "include/glfw3.h")


# 4. 链接库文件
target_link_libraries(renderer glfw3 gdi32 opengl32 imgui assimp)

# 5. Resources and Shaders
# Note: We no longer copy these to the build folder to save time and space.
# Please set your Working Directory to the project root when running the executable.
#
# file(COPY
#         ${CMAKE_CURRENT_SOURCE_DIR}/shaders
#         DESTINATION ${CMAKE_CURRENT_BINARY_DIR}
# )
#
# file(COPY
#         ${CMAKE_CURRENT_SOURCE_DIR}/Resource
#         DESTINATION ${CMAKE_CURRENT_BINARY_DIR}
# )

# 7. Copy DLLs
# Refreshed for Light.cpp
add_custom_command(TARGET renderer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE:assimp>
        $<TARGET_FILE_DIR:renderer>
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/lib/lib-mingw-w64/glfw3.dll"
        $<TARGET_FILE_DIR:renderer>
    COMMENT "Copying DLLs to executable directory"
)