#ifndef TEXTUREUTILS_H
#define TEXTUREUTILS_H

#include <string>
#include <vector>

unsigned int loadTexture(char const * path);
unsigned int loadTexture(char const * path, bool sRGB);
unsigned int loadCubemap(std::vector<std::string> faces);

#endif
