#include "vehicle_demo.h"

#include <algorithm>
#include <limits>
#include <glm/gtx/quaternion.hpp>
#include "components/camera.h"
#include "components/model_renderer.h"
#include "components/tag.h"
#include "components/transform.h"
#include "core/context.h"
#include "core/input_manager.h"
#include "core/window.h"
#include "scene/scene_manager.h"
#ifdef DT_EDITOR
#include "editor.h"
#endif

void vehicle_demo::setup(dt::context_t *ctx) {
    auto &scene = ctx->scene_manager->scene;
    const char *names[] = {"Toy Jeep", "Jeep", "Rubicon"};
    const char *paths[] = {"models/demo_vehicles/toy/scene.glb", "models/demo_vehicles/jeep/jeep.glb", "models/demo_vehicles/rubicon/model.fbx"};
    for (unsigned i = 0; i < vehicles.size(); ++i) {
        auto &car = vehicles[i];
        car.entity = scene.create();
        scene.emplace<dt::tag_component>(car.entity).name = names[i];
        scene.emplace<dt::transform_component>(car.entity);
        auto &renderer = scene.emplace<dt::model_renderer_component>(car.entity);
        car.origin = glm::vec3((static_cast<float>(i) - 1.f) * 6.f, 0.f, 0.f);
        car.model_yaw = i == 1 ? glm::half_pi<float>() : 0.f;
        if (renderer.set_model(paths[i])) {
            // Center and normalize imported geometry after applying its node transforms.
            glm::vec3 minimum(std::numeric_limits<float>::max()), maximum(-std::numeric_limits<float>::max());
            const glm::mat4 orient = glm::rotate(glm::mat4(1.f), car.model_yaw, glm::vec3(0, 1, 0));
            for (const auto &part : renderer.get_model()->parts) {
                const glm::mat4 model = orient * part.transform;
                for (const auto &vertex : part.mesh->vertices) {
                    const glm::vec3 p = glm::vec3(model * glm::vec4(vertex.position, 1.f));
                    minimum = glm::min(minimum, p); maximum = glm::max(maximum, p);
                }
            }
            const auto extents = maximum - minimum;
            const float longest = std::max(extents.x, std::max(extents.y, extents.z));
            if (longest > 0.0001f && std::isfinite(longest)) {
                car.scale = glm::vec3(4.f / longest);
                const glm::vec3 oriented_center((minimum.x + maximum.x) * .5f, minimum.y, (minimum.z + maximum.z) * .5f);
                car.model_center = glm::vec3(glm::inverse(orient) * glm::vec4(oriented_center, 0.f));
            }
        }
        update_vehicle(ctx, car);
    }
    camera = scene.create();
    scene.emplace<dt::tag_component>(camera).name = "Vehicle Camera";
    scene.emplace<dt::transform_component>(camera);
    auto &camera_component = scene.emplace<dt::camera_component>(camera);
    camera_component.background_color = {0.4f, 0.56f, 0.7f, 1.f};
    camera_component.skybox_enabled = true;
    camera_component.skybox_faces = {"skyboxes/sky_34/px.png", "skyboxes/sky_34/nx.png", "skyboxes/sky_34/py.png", "skyboxes/sky_34/ny.png", "skyboxes/sky_34/pz.png", "skyboxes/sky_34/nz.png"};
    update_camera(ctx);
}

void vehicle_demo::init(dt::context_t *ctx) {
    active = 0;
    auto &scene = ctx->scene_manager->scene;
    for (auto &car : vehicles) {
        car.velocity = glm::vec3(0.f);
        car.steering_position = 0.f;
        if (!scene.valid(car.entity) || !scene.all_of<dt::transform_component>(car.entity)) continue;
        const auto &transform = scene.get<dt::transform_component>(car.entity);
        const glm::quat heading = glm::normalize(transform.rotation * glm::angleAxis(-car.model_yaw, glm::vec3(0, 1, 0)));
        const glm::vec3 forward = heading * glm::vec3(0, 0, 1);
        car.yaw = std::atan2(forward.x, forward.z);
        car.scale = transform.scale;
        car.origin = transform.position + transform.rotation * (car.model_center * car.scale);
    }
    orbit_yaw = vehicles[active].yaw;
    orbit_pitch = 0.463648f;
    mouse_was_captured = false;
    update_camera(ctx);
}

void vehicle_demo::tick(dt::context_t *ctx, float dt) {
    bool input_enabled = glfwGetWindowAttrib(ctx->window->handle, GLFW_FOCUSED);
#ifdef DT_EDITOR
    if (ctx->editor && (!ctx->editor->game_view_focused || !ctx->editor->game_mouse_captured())) input_enabled = false;
#endif
    auto *input = ctx->input_manager;
    const bool captured = input_enabled && glfwGetInputMode(ctx->window->handle, GLFW_CURSOR) == GLFW_CURSOR_DISABLED;
    if (captured && mouse_was_captured) {
        const auto delta = input->get_mouse_delta();
        orbit_yaw += delta.x * .004f;
        orbit_pitch = glm::clamp(orbit_pitch - delta.y * .004f, -1.35f, 1.35f);
    }
    mouse_was_captured = captured;
    if (input_enabled)
        active = select_vehicle(active, input->was_key_pressed(KEY_1), input->was_key_pressed(KEY_2), input->was_key_pressed(KEY_3));
    for (unsigned i = 0; i < vehicles.size(); ++i) {
        auto &car = vehicles[i];
        if (!ctx->scene_manager->scene.valid(car.entity) || !ctx->scene_manager->scene.all_of<dt::transform_component>(car.entity)) continue;
        const bool controlled = input_enabled && i == active;
        const float throttle = controlled ? static_cast<float>(input->is_key_down(KEY_W)) - static_cast<float>(input->is_key_down(KEY_S)) : 0.f;
        const float steering = controlled ? static_cast<float>(input->is_key_down(KEY_D)) - static_cast<float>(input->is_key_down(KEY_A)) : 0.f;
        const bool braking = controlled && input->is_key_down(KEY_SPACE);
        drive_vehicle(car.origin, car.velocity, car.yaw, car.steering_position, throttle, steering, braking, dt);
        update_vehicle(ctx, car);
    }
    update_camera(ctx);
}

void vehicle_demo::update_vehicle(dt::context_t *ctx, vehicle &car) {
    auto &scene = ctx->scene_manager->scene;
    if (!scene.valid(car.entity) || !scene.all_of<dt::transform_component>(car.entity)) return;
    auto &transform = scene.get<dt::transform_component>(car.entity);
    const glm::quat heading = glm::angleAxis(car.yaw, glm::vec3(0, 1, 0));
    transform.rotation = heading * glm::angleAxis(car.model_yaw, glm::vec3(0, 1, 0));
    transform.scale = car.scale;
    transform.position = car.origin - transform.rotation * (car.model_center * car.scale);
}

void vehicle_demo::update_camera(dt::context_t *ctx) {
    auto &scene = ctx->scene_manager->scene;
    if (!scene.valid(camera) || !scene.all_of<dt::camera_component, dt::transform_component>(camera)) return;
    const auto &car = vehicles[active];
    auto &transform = scene.get<dt::transform_component>(camera);
    const glm::vec3 forward(std::sin(orbit_yaw) * std::cos(orbit_pitch), -std::sin(orbit_pitch), std::cos(orbit_yaw) * std::cos(orbit_pitch));
    const glm::vec3 target = car.origin + glm::vec3(0, 1.1f, 0);
    transform.position = target - forward * 8.944272f;
    transform.rotation = glm::quatLookAtLH(glm::normalize(target - transform.position), glm::vec3(0, 1, 0));
    auto &component = scene.get<dt::camera_component>(camera);
    component.shared_transform = &transform;
    component.render_target_window = ctx->window->handle;
    component.update_projection_view_matrix(ctx->window->size);
}
