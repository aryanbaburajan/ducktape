#pragma once

#include <array>
#include <algorithm>
#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <cmath>

namespace dt { class context_t; }

inline glm::vec3 vehicle_forward(float yaw) { return {std::sin(yaw), 0.f, std::cos(yaw)}; }
inline unsigned select_vehicle(unsigned current, bool one, bool two, bool three) {
    if (three) return 2;
    if (two) return 1;
    if (one) return 0;
    return current;
}
// Planar arcade dynamics: acceleration, counter-throttle/hand braking, drag and tire grip.
// Substeps bound numerical error across frame rates; no collision or suspension simulation.
inline void drive_vehicle(glm::vec3 &origin, glm::vec3 &velocity, float &yaw, float &steering_position,
                          float throttle, float steering, bool braking, float dt) {
    const float elapsed = glm::clamp(dt, 0.f, .25f);
    const int steps = std::max(1, static_cast<int>(std::ceil(elapsed * 120.f)));
    const float step = elapsed / steps;
    for (int i = 0; i < steps; ++i) {
        // Returning to center is slower than turning in, avoiding an abrupt snap.
        const float target_steering = glm::clamp(steering, -1.f, 1.f);
        const float rate = target_steering == 0.f ? 1.5f : 3.f;
        steering_position += glm::clamp(target_steering - steering_position, -rate * step, rate * step);
        const glm::vec3 forward = vehicle_forward(yaw);
        float longitudinal = glm::dot(velocity, forward);
        const bool counter_throttle = throttle * longitudinal < -.05f;
        if (braking || counter_throttle) {
            const float deceleration = (braking ? 20.f : 15.f) * step;
            if (std::abs(longitudinal) <= deceleration) longitudinal = 0.f;
            else longitudinal -= std::copysign(deceleration, longitudinal);
        } else {
            longitudinal += throttle * 9.f * step;
        }
        longitudinal *= std::exp(-.5f * step);
        if (throttle == 0.f && std::abs(longitudinal) < .05f) longitudinal = 0.f;
        longitudinal = glm::clamp(longitudinal, -7.f, 22.f);
        const float turn_response = glm::clamp(std::abs(longitudinal) / 5.f, 0.f, 1.f);
        if (std::abs(longitudinal) > .05f)
            yaw += steering_position * std::copysign(turn_response, longitudinal) * 1.3f * step;
        const glm::vec3 new_forward = vehicle_forward(yaw);
        const glm::vec3 right(new_forward.z, 0.f, -new_forward.x);
        const float lateral = glm::dot(velocity, right) * std::exp(-7.f * step);
        velocity = new_forward * longitudinal + right * lateral;
        origin += velocity * step;
    }
}

// A small sandbox-only driving demo; the engine itself does not depend on it.
class vehicle_demo {
  public:
    void setup(dt::context_t *ctx);
    void init(dt::context_t *ctx);
    void tick(dt::context_t *ctx, float dt);

  private:
    struct vehicle {
        entt::entity entity = entt::null;
        glm::vec3 origin{0.f};
        glm::vec3 velocity{0.f};
        glm::vec3 model_center{0.f};
        glm::vec3 scale{1.f};
        float yaw = 0.f;
        float steering_position = 0.f;
        float model_yaw = 0.f;
    };
    std::array<vehicle, 3> vehicles;
    entt::entity camera = entt::null;
    unsigned active = 0;
    float orbit_yaw = 0.f;
    float orbit_pitch = 0.463648f;
    bool mouse_was_captured = false;
    void update_vehicle(dt::context_t *ctx, vehicle &car);
    void update_camera(dt::context_t *ctx);
};
