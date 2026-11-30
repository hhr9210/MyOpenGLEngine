#ifndef RESOURCE_HANDLE_H
#define RESOURCE_HANDLE_H

#include <cstdint>

// Lightweight GPU resource handles. id == 0 means "none / invalid".
struct TextureHandle {
    unsigned int id = 0;

    bool valid() const { return id != 0; }
    explicit operator bool() const { return valid(); }
    unsigned int gl() const { return id; }

    bool operator==(TextureHandle o) const { return id == o.id; }
    bool operator!=(TextureHandle o) const { return id != o.id; }
};

struct CubemapHandle {
    unsigned int id = 0;

    bool valid() const { return id != 0; }
    explicit operator bool() const { return valid(); }
    unsigned int gl() const { return id; }
};

#endif
