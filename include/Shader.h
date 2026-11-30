#ifndef SHADER_H
#define SHADER_H

#include <glad/glad.h>
#include <glm/glm.hpp>

#include "Log.h"

#include <string>
#include <fstream>
#include <sstream>
#include <unordered_map>

class Shader {
public:
    unsigned int ID = 0;
    std::string vertexPath;
    std::string fragmentPath;

    Shader(const char* vs, const char* fs)
        : vertexPath(vs), fragmentPath(fs) {
        if (!buildFromFiles(vertexPath, fragmentPath, ID))
            Log::Error(std::string("Shader compile failed: ") + vs + " + " + fs);
    }

    // Recompile from disk into a new program; swaps ID only on success (keeps old program if fail).
    bool Reload() {
        unsigned int newId = 0;
        if (!buildFromFiles(vertexPath, fragmentPath, newId))
            return false;
        if (ID)
            glDeleteProgram(ID);
        ID = newId;
        uniformCache.clear();
        return true;
    }

    void use() const { glUseProgram(ID); }

    void setBool(const std::string& name, bool value) const {
        glUniform1i(location(name), (int)value);
    }
    void setInt(const std::string& name, int value) const {
        glUniform1i(location(name), value);
    }
    void setFloat(const std::string& name, float value) const {
        glUniform1f(location(name), value);
    }
    void setMat4(const std::string& name, const glm::mat4& mat) const {
        glUniformMatrix4fv(location(name), 1, GL_FALSE, &mat[0][0]);
    }
    void setMat3(const std::string& name, const glm::mat3& mat) const {
        glUniformMatrix3fv(location(name), 1, GL_FALSE, &mat[0][0]);
    }
    void setVec2(const std::string& name, const glm::vec2& value) const {
        glUniform2fv(location(name), 1, &value[0]);
    }
    void setVec3(const std::string& name, const glm::vec3& value) const {
        glUniform3fv(location(name), 1, &value[0]);
    }

private:
    mutable std::unordered_map<std::string, GLint> uniformCache;

    GLint location(const std::string& name) const {
        auto it = uniformCache.find(name);
        if (it != uniformCache.end())
            return it->second;
        GLint loc = glGetUniformLocation(ID, name.c_str());
        uniformCache[name] = loc;
        return loc;
    }

    static void checkCompileErrors(unsigned int shader, const std::string& type, bool& ok) {
        int success = 0;
        char infoLog[1024];
        if (type != "PROGRAM") {
            glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
            if (!success) {
                glGetShaderInfoLog(shader, 1024, NULL, infoLog);
                Log::Error("Shader compile error (" + type + "): " + std::string(infoLog));
                ok = false;
            }
        } else {
            glGetProgramiv(shader, GL_LINK_STATUS, &success);
            if (!success) {
                glGetProgramInfoLog(shader, 1024, NULL, infoLog);
                Log::Error("Program link error (" + type + "): " + std::string(infoLog));
                ok = false;
            }
        }
    }

    static bool readFile(const std::string& path, std::string& out) {
        std::ifstream file;
        file.exceptions(std::ifstream::failbit | std::ifstream::badbit);
        try {
            file.open(path);
            std::stringstream ss;
            ss << file.rdbuf();
            file.close();
            out = ss.str();
            return true;
        } catch (std::ifstream::failure& e) {
            Log::Error("Shader file read failed: " + path + " " + e.what());
            return false;
        }
    }

    // Resolve `#include "file.glsl"` relative to the shaders/ folder.
    // Re-scan from the insertion point so nested includes (e.g. shadow_common → ubo_blocks) expand.
    static bool resolveIncludes(std::string& code, const std::string& fromPath) {
        const std::string dir = fromPath.substr(0, fromPath.find_last_of("/\\") + 1);
        const std::string marker = "#include \"";
        size_t pos = 0;
        int guard = 0;
        while ((pos = code.find(marker, pos)) != std::string::npos) {
            if (++guard > 64) {
                Log::Error("Shader include recursion in " + fromPath);
                return false;
            }
            size_t start = pos + marker.size();
            size_t end = code.find('"', start);
            if (end == std::string::npos) return false;
            std::string inc = code.substr(start, end - start);
            std::string incPath = dir + inc;
            std::string incCode;
            if (!readFile(incPath, incCode)) {
                // also try bare shaders/
                if (!readFile(std::string("shaders/") + inc, incCode))
                    return false;
            }
            size_t lineEnd = code.find('\n', end);
            if (lineEnd == std::string::npos) lineEnd = code.size();
            code.replace(pos, lineEnd - pos, incCode);
            // Keep pos at the start of inserted text so nested #includes are found next.
        }
        return true;
    }

    static bool buildFromFiles(const std::string& vsPath, const std::string& fsPath, unsigned int& outId) {
        std::string vertexCode, fragmentCode;
        if (!readFile(vsPath, vertexCode) || !readFile(fsPath, fragmentCode))
            return false;
        if (!resolveIncludes(vertexCode, vsPath) || !resolveIncludes(fragmentCode, fsPath)) {
            Log::Error("Shader include failed for " + vsPath + " / " + fsPath);
            return false;
        }

        const char* vShaderCode = vertexCode.c_str();
        const char* fShaderCode = fragmentCode.c_str();
        bool ok = true;

        unsigned int vertex = glCreateShader(GL_VERTEX_SHADER);
        glShaderSource(vertex, 1, &vShaderCode, NULL);
        glCompileShader(vertex);
        checkCompileErrors(vertex, "VERTEX", ok);

        unsigned int fragment = glCreateShader(GL_FRAGMENT_SHADER);
        glShaderSource(fragment, 1, &fShaderCode, NULL);
        glCompileShader(fragment);
        checkCompileErrors(fragment, "FRAGMENT", ok);

        unsigned int program = glCreateProgram();
        glAttachShader(program, vertex);
        glAttachShader(program, fragment);
        glLinkProgram(program);
        checkCompileErrors(program, "PROGRAM", ok);

        glDeleteShader(vertex);
        glDeleteShader(fragment);

        if (!ok) {
            glDeleteProgram(program);
            return false;
        }
        outId = program;
        return true;
    }
};
#endif
