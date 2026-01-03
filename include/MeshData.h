#ifndef MESHDATA_H
#define MESHDATA_H

#include <glad/glad.h>
#include <vector>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

class MeshData {
public:
    // 渲染球体
    static void renderSphere();

    // 渲染立方体
    static void renderCube();

    // 渲染 Skybox 立方体 (仅位置数据)
    static void renderSkyboxCube();

    // 渲染屏幕四边形 (NDC坐标: -1 到 1)
    static void renderQuad();
};
#endif
