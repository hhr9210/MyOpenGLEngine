#ifndef RESOURCE_MANAGER_H
#define RESOURCE_MANAGER_H

#include "ResourceHandle.h"
#include <string>
#include <vector>

// Central resource entry point. Scene / Editor talk handles; GL ids stay behind this API.
class ResourceManager {
public:
    // `srgb` should be true for colour (albedo/diffuse) maps, false for data maps.
    static TextureHandle LoadTexture(const std::string& path, bool srgb = false);
    static CubemapHandle LoadCubemap(const std::vector<std::string>& faces);
};

#endif
