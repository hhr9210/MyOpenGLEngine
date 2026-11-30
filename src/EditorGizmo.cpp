#include "EditorGizmo.h"
#include "Picking.h"

#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <algorithm>

namespace {
ImU32 AxisColor(int axis, bool hot) {
    if (axis == 0) return hot ? IM_COL32(255, 90, 90, 255) : IM_COL32(220, 50, 50, 230);
    if (axis == 1) return hot ? IM_COL32(90, 255, 90, 255) : IM_COL32(50, 200, 50, 230);
    return hot ? IM_COL32(100, 140, 255, 255) : IM_COL32(50, 90, 230, 230);
}
glm::vec3 AxisVec(int axis) {
    if (axis == 0) return {1, 0, 0};
    if (axis == 1) return {0, 1, 0};
    return {0, 0, 1};
}
float DistPointSeg(ImVec2 p, ImVec2 a, ImVec2 b) {
    ImVec2 ab(b.x - a.x, b.y - a.y);
    float len2 = ab.x * ab.x + ab.y * ab.y;
    if (len2 < 1e-6f) return std::hypot(p.x - a.x, p.y - a.y);
    float t = ((p.x - a.x) * ab.x + (p.y - a.y) * ab.y) / len2;
    t = std::clamp(t, 0.0f, 1.0f);
    ImVec2 c(a.x + ab.x * t, a.y + ab.y * t);
    return std::hypot(p.x - c.x, p.y - c.y);
}
float WrapDeltaAngle(float a) {
    while (a > 3.14159265f) a -= 6.2831853f;
    while (a < -3.14159265f) a += 6.2831853f;
    return a;
}
bool RayPlaneIntersect(const Picking::Ray& ray, const glm::vec3& planePoint,
                       const glm::vec3& planeNormal, glm::vec3& outHit) {
    float denom = glm::dot(ray.dir, planeNormal);
    if (std::abs(denom) < 1e-6f) return false;
    float t = glm::dot(planePoint - ray.origin, planeNormal) / denom;
    if (t < 0.0f) return false;
    outHit = ray.origin + ray.dir * t;
    return true;
}
float AngleOnPlane(const glm::vec3& center, const glm::vec3& hit,
                   const glm::vec3& u, const glm::vec3& v) {
    glm::vec3 d = hit - center;
    return std::atan2(glm::dot(d, v), glm::dot(d, u));
}
}

bool EditorGizmo::WorldToScreen(const glm::vec3& world, const glm::mat4& vp,
                               ImVec2 imageMin, ImVec2 imageMax, ImVec2& out) const {
    glm::vec4 clip = vp * glm::vec4(world, 1.0f);
    if (clip.w <= 0.0001f) return false;
    glm::vec3 ndc = glm::vec3(clip) / clip.w;
    float w = imageMax.x - imageMin.x;
    float h = imageMax.y - imageMin.y;
    out.x = imageMin.x + (ndc.x + 1.0f) * 0.5f * w;
    out.y = imageMin.y + (1.0f - ndc.y) * 0.5f * h;
    return ndc.x >= -1.2f && ndc.x <= 1.2f && ndc.y >= -1.2f && ndc.y <= 1.2f;
}

float EditorGizmo::AxisLength(const Camera& camera, const glm::vec3& origin) const {
    float dist = glm::length(camera.Position - origin);
    return std::clamp(dist * 0.18f, 0.6f, 4.0f);
}

bool EditorGizmo::DrawToolbar(ImVec2 viewportMin, bool allowHotkeys) {
    // Separate overlay window so Viewport Image cannot steal button clicks.
    ImGui::SetNextWindowPos(ImVec2(viewportMin.x + 8.0f, viewportMin.y + 8.0f), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.72f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6, 6));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4, 4));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f);

    ImGuiWindowFlags flags =
        ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;

    bool used = false;
    bool hovered = false;
    if (ImGui::Begin("##GizmoToolbarOverlay", nullptr, flags)) {
        auto ModeButton = [&](const char* label, GizmoMode m) {
            bool selected = (mode == m);
            if (selected) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.25f, 0.45f, 0.85f, 1.0f));
            bool clicked = ImGui::Button(label, ImVec2(56, 26));
            if (selected) ImGui::PopStyleColor();
            if (clicked) mode = m;
            return clicked;
        };

        used |= ModeButton("Move", GizmoMode::Translate);
        ImGui::SameLine();
        used |= ModeButton("Rotate", GizmoMode::Rotate);
        ImGui::SameLine();
        used |= ModeButton("Scale", GizmoMode::Scale);
        hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows);
    }
    ImGui::End();
    ImGui::PopStyleVar(4);

    if (allowHotkeys) {
        if (ImGui::IsKeyPressed(ImGuiKey_W)) { mode = GizmoMode::Translate; used = true; }
        if (ImGui::IsKeyPressed(ImGuiKey_E)) { mode = GizmoMode::Rotate; used = true; }
        if (ImGui::IsKeyPressed(ImGuiKey_R)) { mode = GizmoMode::Scale; used = true; }
    }

    return used || hovered;
}

bool EditorGizmo::Manipulate(Scene& scene, Entity e, const Camera& camera, float aspect,
                             ImVec2 imageMin, ImVec2 imageMax) {
    hovered = false;
    bool changed = false;
    if (!scene.Valid(e)) return false;

    Transform& obj = scene.Xform(e);
    glm::vec3 worldPos = scene.WorldPosition(e);

    glm::mat4 projection = glm::perspective(glm::radians(camera.Zoom), aspect, 0.1f, 100.0f);
    glm::mat4 view = camera.GetViewMatrix();
    glm::mat4 vp = projection * view;

    ImVec2 origin2d;
    if (!WorldToScreen(worldPos, vp, imageMin, imageMax, origin2d)) {
        active = false;
        activeAxis = -1;
        return false;
    }

    float len = AxisLength(camera, worldPos);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 mouse = ImGui::GetMousePos();
    const float hitPx = 12.0f;

    ImVec2 axisEnd2d[3];
    bool axisVis[3] = {false, false, false};
    for (int a = 0; a < 3; ++a)
        axisVis[a] = WorldToScreen(worldPos + AxisVec(a) * len, vp, imageMin, imageMax, axisEnd2d[a]);

    auto ringBasis = [](int a, glm::vec3& u, glm::vec3& v) {
        glm::vec3 ax = AxisVec(a);
        u = glm::normalize(glm::abs(ax.y) < 0.9f
            ? glm::cross(ax, glm::vec3(0, 1, 0))
            : glm::cross(ax, glm::vec3(1, 0, 0)));
        v = glm::cross(ax, u);
    };

    auto ringHoverDist = [&](int a) -> float {
        glm::vec3 u, v;
        ringBasis(a, u, v);
        float minD = 1e9f;
        for (int i = 0; i < 48; ++i) {
            float ang = (float)i / 48.0f * 6.2831853f;
            glm::vec3 p = worldPos + (u * std::cos(ang) + v * std::sin(ang)) * len;
            ImVec2 s;
            if (!WorldToScreen(p, vp, imageMin, imageMax, s)) continue;
            minD = std::min(minD, (float)std::hypot(mouse.x - s.x, mouse.y - s.y));
        }
        return minD;
    };

    // --- Hit test / start drag ---
    if (!active && ImGui::IsMouseClicked(0)) {
        int best = -1;
        float bestDist = hitPx;
        if (mode == GizmoMode::Translate || mode == GizmoMode::Scale) {
            for (int a = 0; a < 3; ++a) {
                if (!axisVis[a]) continue;
                float d = DistPointSeg(mouse, origin2d, axisEnd2d[a]);
                if (d < bestDist) { bestDist = d; best = a; }
            }
            if (mode == GizmoMode::Scale) {
                float d = std::hypot(mouse.x - origin2d.x, mouse.y - origin2d.y);
                if (d < hitPx && d < bestDist) { best = 3; bestDist = d; }
            }
        } else {
            for (int a = 0; a < 3; ++a) {
                float d = ringHoverDist(a);
                if (d < bestDist) { bestDist = d; best = a; }
            }
        }

        if (best >= 0) {
            active = true;
            activeAxis = best;
            dragStartPos = worldPos;
            dragStartScale = obj.scale;
            dragStartRot = obj.rotation;
            dragStartMouse = mouse;
            dragStartAxisT = 0.0f;

            Picking::Ray clickRay = Picking::ScreenToRay(mouse.x, mouse.y, imageMin.x, imageMin.y,
                                                         imageMax.x, imageMax.y, camera, aspect);

            if (mode == GizmoMode::Translate && best < 3) {
                // Record where on the axis the click landed so we don't jump on press.
                glm::vec3 axis = AxisVec(best);
                glm::vec3 n = glm::cross(axis, glm::cross(camera.Front, axis));
                if (glm::length(n) < 1e-4f) n = glm::cross(axis, camera.Up);
                n = glm::normalize(n);
                glm::vec3 hit;
                if (RayPlaneIntersect(clickRay, dragStartPos, n, hit))
                    dragStartAxisT = glm::dot(hit - dragStartPos, axis);
            }
            if (mode == GizmoMode::Rotate && best < 3) {
                glm::vec3 u, v, hit;
                ringBasis(best, u, v);
                if (RayPlaneIntersect(clickRay, worldPos, AxisVec(best), hit))
                    dragStartAngle = AngleOnPlane(worldPos, hit, u, v);
                else
                    dragStartAngle = std::atan2(mouse.y - origin2d.y, mouse.x - origin2d.x);
            }
            if (mode == GizmoMode::Scale) {
                // store initial projected mouse offset along screen axis
                if (best < 3 && axisVis[best]) {
                    ImVec2 ad(axisEnd2d[best].x - origin2d.x, axisEnd2d[best].y - origin2d.y);
                    float al = std::hypot(ad.x, ad.y);
                    if (al > 1.0f) {
                        ad.x /= al; ad.y /= al;
                        dragStartAngle = (mouse.x - origin2d.x) * ad.x + (mouse.y - origin2d.y) * ad.y;
                    } else {
                        dragStartAngle = 0.0f;
                    }
                } else {
                    dragStartAngle = mouse.x; // uniform: use raw x as baseline
                }
            }
        }
    }

    if (active && !ImGui::IsMouseDown(0)) {
        active = false;
        activeAxis = -1;
    }

    // Hover
    if (!active) {
        if (mode == GizmoMode::Rotate) {
            for (int a = 0; a < 3; ++a)
                if (ringHoverDist(a) < hitPx) hovered = true;
        } else {
            for (int a = 0; a < 3; ++a) {
                if (axisVis[a] && DistPointSeg(mouse, origin2d, axisEnd2d[a]) < hitPx)
                    hovered = true;
            }
            if (mode == GizmoMode::Scale &&
                std::hypot(mouse.x - origin2d.x, mouse.y - origin2d.y) < hitPx)
                hovered = true;
        }
    } else {
        hovered = true;
    }

    // --- Apply drag ---
    if (active && activeAxis >= 0) {
        Picking::Ray ray = Picking::ScreenToRay(mouse.x, mouse.y, imageMin.x, imageMin.y,
                                                imageMax.x, imageMax.y, camera, aspect);

        if (mode == GizmoMode::Translate && activeAxis < 3) {
            glm::vec3 axis = AxisVec(activeAxis);
            glm::vec3 n = glm::cross(axis, glm::cross(camera.Front, axis));
            if (glm::length(n) < 1e-4f) n = glm::cross(axis, camera.Up);
            n = glm::normalize(n);
            glm::vec3 hit;
            if (RayPlaneIntersect(ray, dragStartPos, n, hit)) {
                float t = glm::dot(hit - dragStartPos, axis) - dragStartAxisT;
                scene.SetWorldPosition(e, dragStartPos + axis * t);
                worldPos = scene.WorldPosition(e);
                changed = true;
            }
        } else if (mode == GizmoMode::Scale) {
            float deltaPx = 0.0f;
            if (activeAxis == 3) {
                deltaPx = mouse.x - dragStartAngle; // dragStartAngle stored mouse.x at start
            } else if (activeAxis < 3 && axisVis[activeAxis]) {
                ImVec2 ad(axisEnd2d[activeAxis].x - origin2d.x, axisEnd2d[activeAxis].y - origin2d.y);
                float al = std::hypot(ad.x, ad.y);
                if (al > 1.0f) {
                    ad.x /= al; ad.y /= al;
                    float cur = (mouse.x - origin2d.x) * ad.x + (mouse.y - origin2d.y) * ad.y;
                    deltaPx = cur - dragStartAngle;
                }
            }
            float factor = std::max(0.05f, 1.0f + deltaPx * 0.01f);
            if (activeAxis == 3) {
                obj.scale = dragStartScale * factor;
            } else {
                obj.scale = dragStartScale;
                obj.scale[activeAxis] = std::max(0.05f, dragStartScale[activeAxis] * factor);
            }
            obj.MarkDirty();
            changed = true;
        } else if (mode == GizmoMode::Rotate && activeAxis < 3) {
            glm::vec3 u, v, hit;
            ringBasis(activeAxis, u, v);
            if (RayPlaneIntersect(ray, worldPos, AxisVec(activeAxis), hit)) {
                float ang = AngleOnPlane(worldPos, hit, u, v);
                float delta = WrapDeltaAngle(ang - dragStartAngle);
                obj.rotation = dragStartRot;
                obj.rotation[activeAxis] += glm::degrees(delta);
                obj.MarkDirty();
                changed = true;
            }
        }
    }

    // --- Draw ---
    if (mode == GizmoMode::Translate || mode == GizmoMode::Scale) {
        for (int a = 0; a < 3; ++a) {
            if (!axisVis[a]) continue;
            bool hot = (active && activeAxis == a) ||
                       (!active && DistPointSeg(mouse, origin2d, axisEnd2d[a]) < hitPx);
            dl->AddLine(origin2d, axisEnd2d[a], AxisColor(a, hot), hot ? 4.0f : 2.5f);
            if (mode == GizmoMode::Translate) {
                ImVec2 dir(axisEnd2d[a].x - origin2d.x, axisEnd2d[a].y - origin2d.y);
                float dlen = std::hypot(dir.x, dir.y);
                if (dlen > 1.0f) {
                    dir.x /= dlen; dir.y /= dlen;
                    ImVec2 perp(-dir.y, dir.x);
                    ImVec2 tip = axisEnd2d[a];
                    ImVec2 p1(tip.x - dir.x * 12 + perp.x * 5, tip.y - dir.y * 12 + perp.y * 5);
                    ImVec2 p2(tip.x - dir.x * 12 - perp.x * 5, tip.y - dir.y * 12 - perp.y * 5);
                    dl->AddTriangleFilled(tip, p1, p2, AxisColor(a, hot));
                }
            } else {
                dl->AddCircleFilled(axisEnd2d[a], hot ? 7.0f : 5.5f, AxisColor(a, hot));
            }
        }
        if (mode == GizmoMode::Scale) {
            bool hot = (active && activeAxis == 3) ||
                       (!active && std::hypot(mouse.x - origin2d.x, mouse.y - origin2d.y) < hitPx);
            dl->AddCircleFilled(origin2d, hot ? 8.0f : 6.0f,
                                hot ? IM_COL32(255, 255, 255, 255) : IM_COL32(220, 220, 220, 230));
        } else {
            dl->AddCircleFilled(origin2d, 5.0f, IM_COL32(255, 255, 255, 220));
        }
    } else {
        for (int a = 0; a < 3; ++a) {
            glm::vec3 u, v;
            ringBasis(a, u, v);
            bool hot = (active && activeAxis == a) || (!active && ringHoverDist(a) < hitPx);
            ImVec2 prev{};
            bool hasPrev = false;
            for (int i = 0; i <= 64; ++i) {
                float ang = (float)i / 64.0f * 6.2831853f;
                glm::vec3 p = worldPos + (u * std::cos(ang) + v * std::sin(ang)) * len;
                ImVec2 s;
                if (!WorldToScreen(p, vp, imageMin, imageMax, s)) { hasPrev = false; continue; }
                if (hasPrev) dl->AddLine(prev, s, AxisColor(a, hot), hot ? 3.5f : 2.2f);
                prev = s;
                hasPrev = true;
            }
        }
        dl->AddCircleFilled(origin2d, 4.0f, IM_COL32(255, 255, 255, 220));
    }

    if (active) hovered = true;
    return changed;
}
