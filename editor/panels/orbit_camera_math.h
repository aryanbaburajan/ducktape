#pragma once

#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>

namespace dt {
// Reorient the orbit around a new pivot while retaining the camera's world position.
inline void retarget_orbit(const glm::vec3 &camera_position, const glm::vec3 &target,
                           float &yaw, float &pitch, float &distance) {
    const glm::vec3 offset = camera_position - target;
    const float length = glm::length(offset);
    if (!std::isfinite(length) || length < 0.0001f) {
        distance = 0.1f;
        return;
    }
    distance = std::max(0.1f, length);
    if (std::abs(offset.x) + std::abs(offset.z) > 0.0001f)
        yaw = std::atan2(offset.x, -offset.z);
    pitch = glm::clamp(std::asin(glm::clamp(offset.y / length, -1.f, 1.f)), -1.5533f, 1.5533f);
}
}
