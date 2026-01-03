# Install script for directory: E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code

# Set the install prefix
if(NOT DEFINED CMAKE_INSTALL_PREFIX)
  set(CMAKE_INSTALL_PREFIX "C:/Program Files (x86)/renderer")
endif()
string(REGEX REPLACE "/$" "" CMAKE_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")

# Set the install configuration name.
if(NOT DEFINED CMAKE_INSTALL_CONFIG_NAME)
  if(BUILD_TYPE)
    string(REGEX REPLACE "^[^A-Za-z0-9_]+" ""
           CMAKE_INSTALL_CONFIG_NAME "${BUILD_TYPE}")
  else()
    set(CMAKE_INSTALL_CONFIG_NAME "")
  endif()
  message(STATUS "Install configuration: \"${CMAKE_INSTALL_CONFIG_NAME}\"")
endif()

# Set the component getting installed.
if(NOT CMAKE_INSTALL_COMPONENT)
  if(COMPONENT)
    message(STATUS "Install component: \"${COMPONENT}\"")
    set(CMAKE_INSTALL_COMPONENT "${COMPONENT}")
  else()
    set(CMAKE_INSTALL_COMPONENT)
  endif()
endif()

# Is this installation the result of a crosscompile?
if(NOT DEFINED CMAKE_CROSSCOMPILING)
  set(CMAKE_CROSSCOMPILING "FALSE")
endif()

# Set path to fallback-tool for dependency-resolution.
if(NOT DEFINED CMAKE_OBJDUMP)
  set(CMAKE_OBJDUMP "D:/Apps/qt/Tools/mingw1310_64/bin/objdump.exe")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "libassimp5.2.4-dev" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib" TYPE STATIC_LIBRARY OPTIONAL FILES "E:/AllMyProgram/cpp/OpenGLRenderer/build/_deps/assimp-build/lib/libassimp.dll.a")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "libassimp5.2.4" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/bin" TYPE SHARED_LIBRARY FILES "E:/AllMyProgram/cpp/OpenGLRenderer/build/_deps/assimp-build/bin/libassimp-5.dll")
  if(EXISTS "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/libassimp-5.dll" AND
     NOT IS_SYMLINK "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/libassimp-5.dll")
    if(CMAKE_INSTALL_DO_STRIP)
      execute_process(COMMAND "D:/Apps/qt/Tools/mingw1310_64/bin/strip.exe" "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/libassimp-5.dll")
    endif()
  endif()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "assimp-dev" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/include/assimp" TYPE FILE FILES
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/anim.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/aabb.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/ai_assert.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/camera.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/color4.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/color4.inl"
    "E:/AllMyProgram/cpp/OpenGLRenderer/build/assimp-build/code/../include/assimp/config.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/ColladaMetaData.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/commonMetaData.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/defs.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/cfileio.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/light.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/material.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/material.inl"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/matrix3x3.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/matrix3x3.inl"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/matrix4x4.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/matrix4x4.inl"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/mesh.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/ObjMaterial.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/pbrmaterial.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/GltfMaterial.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/postprocess.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/quaternion.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/quaternion.inl"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/scene.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/metadata.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/texture.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/types.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/vector2.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/vector2.inl"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/vector3.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/vector3.inl"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/version.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/cimport.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/importerdesc.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/Importer.hpp"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/DefaultLogger.hpp"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/ProgressHandler.hpp"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/IOStream.hpp"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/IOSystem.hpp"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/Logger.hpp"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/LogStream.hpp"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/NullLogger.hpp"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/cexport.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/Exporter.hpp"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/DefaultIOStream.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/DefaultIOSystem.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/ZipArchiveIOSystem.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/SceneCombiner.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/fast_atof.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/qnan.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/BaseImporter.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/Hash.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/MemoryIOWrapper.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/ParsingUtils.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/StreamReader.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/StreamWriter.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/StringComparison.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/StringUtils.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/SGSpatialSort.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/GenericProperty.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/SpatialSort.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/SkeletonMeshBuilder.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/SmallVector.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/SmoothingGroups.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/SmoothingGroups.inl"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/StandardShapes.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/RemoveComments.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/Subdivision.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/Vertex.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/LineSplitter.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/TinyFormatter.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/Profiler.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/LogAux.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/Bitmap.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/XMLTools.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/IOStreamBuffer.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/CreateAnimMesh.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/XmlParser.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/BlobIOSystem.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/MathFunctions.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/Exceptional.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/ByteSwapper.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/Base64.hpp"
    )
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "assimp-dev" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/include/assimp/Compiler" TYPE FILE FILES
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/Compiler/pushpack1.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/Compiler/poppack1.h"
    "E:/AllMyProgram/cpp/OpenGLRenderer/lib/assimp/code/../include/assimp/Compiler/pstdint.h"
    )
endif()

