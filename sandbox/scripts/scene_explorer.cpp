#include "scene_explorer.h"
#include "components/camera.h"
#include "components/first_person_controller.h"
#include "components/model_renderer.h"
#include "components/tag.h"
#include "components/transform.h"
#include "core/context.h"
#include "scene/scene_manager.h"
#include <glm/gtc/quaternion.hpp>
#include <cmath>
#include <stdexcept>
#ifdef DT_EDITOR
#include "utils/imgui.h"
#endif

void scene_explorer::register_components(dt::context_t *ctx) {
    auto &manager = *ctx->scene_manager;
    manager.register_serializable_component<spin_component>("sandbox.spin",
        [](const spin_component &spin) {
            return nlohmann::json{{"degrees_per_second", spin.degrees_per_second}};
        },
        [](const nlohmann::json &data) {
            spin_component spin;
            spin.degrees_per_second = data.value("degrees_per_second", spin.degrees_per_second);
            if (!std::isfinite(spin.degrees_per_second)) throw std::runtime_error("Invalid spin speed");
            return spin;
        },
        [](entt::registry &scene) {
            // Older sandbox scenes encoded this behavior only in the coin's name.
            for (auto [entity, tag, model] : scene.view<dt::tag_component, dt::model_renderer_component>().each())
                if (tag.name == "Spinning coin" && model.model_path() == "models/explorer/coin-gold.glb" && !scene.all_of<spin_component>(entity))
                    scene.emplace<spin_component>(entity);
        }, true);
    manager.bind<&scene_explorer::inspector>(*this, manager.systems.inspector, dt::stage_t::both);
    manager.bind<&scene_explorer::component_menu>(*this, manager.systems.component_menu, dt::stage_t::both);
}

void scene_explorer::setup(dt::context_t *ctx) {
    auto &scene = ctx->scene_manager->scene;
    auto model = [&](const char *name, const char *path, glm::vec3 position, glm::vec3 scale) {
        auto entity = scene.create();
        scene.emplace<dt::tag_component>(entity).name = name;
        auto &transform = scene.emplace<dt::transform_component>(entity);
        transform.position = position;
        transform.scale = scale;
        scene.emplace<dt::model_renderer_component>(entity).set_model(path);
        return entity;
    };
    model("Ground", "models/explorer/ground.obj", {0, 0, 0}, {1, 1, 1});
    model("Pine tree", "models/explorer/tree-pine.glb", {-3, 0, 3}, {2, 2, 2});
    model("Rocks", "models/explorer/rocks.glb", {3, 0, 4}, {2, 2, 2});
    model("Crate", "models/explorer/crate.glb", {1, 0, 2}, {1, 1, 1});
    // Clusters frame the clearing while leaving the approach to the coin open.
    model("Broadleaf tree", "models/explorer/tree.glb", {5, 0, 6}, {2.2f, 2.2f, 2.2f});
    model("Pine tree", "models/explorer/tree-pine.glb", {-6, 0, 7}, {2.5f, 2.5f, 2.5f});
    model("Young pine", "models/explorer/tree-pine-small.glb", {6, 0, 1}, {1.7f, 1.7f, 1.7f});
    model("Young pine", "models/explorer/tree-pine-small.glb", {-7, 0, -1}, {1.5f, 1.5f, 1.5f});
    struct decoration { const char *name; const char *path; glm::vec3 position; float scale; float yaw; };
    const decoration plants[] = {
        {"Grass", "grass.glb", {-2, 0, 0}, 1.5f, 0.2f},
        {"Grass", "grass.glb", {-4, 0, 2}, 1.2f, 1.1f},
        {"Grass", "grass.glb", {3, 0, 1}, 1.4f, 2.3f},
        {"Grass", "grass.glb", {4, 0, 5}, 1.5f, 0.5f},
        {"Grass", "grass.glb", {-5, 0, 5}, 1.3f, 2.0f},
        {"Grass", "grass.glb", {6, 0, -1}, 1.4f, 0.9f},
        {"Flowers", "flowers.glb", {-2.5f, 0, 1}, 1.3f, 0.f},
        {"Flowers", "flowers.glb", {2.5f, 0, 5}, 1.1f, 1.4f},
        {"Tall flowers", "flowers-tall.glb", {4, 0, 2}, 1.3f, 0.4f},
        {"Tall flowers", "flowers-tall.glb", {-4, 0, 6}, 1.1f, 2.1f},
        {"Mushrooms", "mushrooms.glb", {-3.5f, 0, 3.5f}, 1.3f, 0.8f},
        {"Mushrooms", "mushrooms.glb", {5, 0, 5}, 1.1f, 1.5f},
        {"Plant", "plant.glb", {-5, 0, 0}, 1.4f, 0.5f},
        {"Plant", "plant.glb", {5, 0, 3}, 1.2f, 2.2f},
    };
    for (const auto &plant : plants) {
        const std::string path = std::string("models/explorer/") + plant.path;
        const auto entity = model(plant.name, path.c_str(), plant.position, glm::vec3(plant.scale));
        scene.get<dt::transform_component>(entity).rotation = glm::angleAxis(plant.yaw, glm::vec3(0, 1, 0));
    }
    const auto coin = model("Spinning coin", "models/explorer/coin-gold.glb", {0, 1.5f, 4}, {1.5f, 1.5f, 1.5f});
    scene.emplace<spin_component>(coin);

    auto camera = scene.create();
    scene.emplace<dt::tag_component>(camera).name = "Explorer camera";
    scene.emplace<dt::transform_component>(camera).position = {0, 2, -5};
    auto &view = scene.emplace<dt::camera_component>(camera);
    view.background_color = {0.4f, 0.56f, 0.7f, 1.f};
    view.skybox_enabled = true;
    view.skybox_faces = {"skyboxes/sky_34/px.png", "skyboxes/sky_34/nx.png",
                         "skyboxes/sky_34/py.png", "skyboxes/sky_34/ny.png",
                         "skyboxes/sky_34/pz.png", "skyboxes/sky_34/nz.png"};
    auto &controller = scene.emplace<dt::first_person_controller_component>(camera);
    controller.can_fly = true;
}

void scene_explorer::tick(dt::context_t *ctx, float dt) {
    auto &scene = ctx->scene_manager->scene;
    for (auto [entity, spin, transform] : scene.view<spin_component, dt::transform_component>().each()) {
        const float angle = glm::radians(spin.degrees_per_second) * dt;
        transform.rotation = glm::normalize(glm::angleAxis(angle, glm::vec3(0, 1, 0)) * transform.rotation);
    }
}

void scene_explorer::inspector(dt::context_t *ctx, float, entt::entity entity) {
#ifdef DT_EDITOR
    auto &scene = ctx->scene_manager->scene;
    if (!scene.valid(entity)) return;
    auto *spin = scene.try_get<spin_component>(entity);
    if (!spin) return;
    const bool open = ImGui::CollapsingHeader("Spin", ImGuiTreeNodeFlags_CompactArrow);
    bool remove = false;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    if (ImGui::BeginPopupContextItem()) {
        remove = ImGui::MenuItem("Remove Component");
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
    if (remove) { scene.remove<spin_component>(entity); return; }
    if (open) {
        ImGui::PropertyLabel("degrees per second");
        ImGui::DragFloat("##spin speed", &spin->degrees_per_second, 1.f, -1000.f, 1000.f);
    }
#else
    (void)ctx; (void)entity;
#endif
}

void scene_explorer::component_menu(dt::context_t *ctx, float, entt::entity entity) {
#ifdef DT_EDITOR
    auto &scene = ctx->scene_manager->scene;
    if (ImGui::MenuItem("Spin", nullptr, false, !scene.all_of<spin_component>(entity))) {
        std::ignore = scene.get_or_emplace<dt::transform_component>(entity);
        scene.emplace<spin_component>(entity);
    }
#else
    (void)ctx; (void)entity;
#endif
}
