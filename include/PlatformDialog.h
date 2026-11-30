#ifndef PLATFORM_DIALOG_H
#define PLATFORM_DIALOG_H

#include <string>

std::string OpenFileDialog(const char* filter = "Image Files\0*.png;*.jpg;*.jpeg;*.bmp;*.tga\0All Files\0*.*\0");
std::string SaveFileDialog(const char* filter = "Scene Files\0*.scene\0All Files\0*.*\0");

#endif
