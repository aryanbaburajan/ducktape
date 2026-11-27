/*
MIT License

Copyright (c) 2021 - 2026 Aryan Baburajan

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#include "scene/scene_manager.h"
#include "components/camera.h"
#include "components/first_person_controller.h"
#include "components/joint.h"
#include "components/model_renderer.h"
#include "components/sprite_renderer.h"
#include "components/tag.h"
#include "components/transform.h"
#include <nlohmann/json.hpp>
#include <fstream>
#ifdef _WIN32
#include <windows.h>
#endif

namespace dt {
namespace {
template <typename T>
void copy_component(const entt::registry &source, entt::registry &destination) {
    for (const auto entity : source.view<T>())
        destination.emplace<T>(entity, source.get<T>(entity));
}
}

bool scene_manager_t::begin_play(std::string &error) {
    const std::array<entt::id_type, 7> builtins = {entt::type_hash<tag_component>::value(), entt::type_hash<transform_component>::value(),
        entt::type_hash<camera_component>::value(), entt::type_hash<first_person_controller_component>::value(), entt::type_hash<joint_component>::value(),
        entt::type_hash<model_renderer_component>::value(), entt::type_hash<sprite_renderer_component>::value()};
    for (auto &&[id, storage] : scene.storage()) {
        if (!storage.empty() && std::find(builtins.begin(), builtins.end(), id) == builtins.end() && !play_component_types.count(id)) {
            error = "Cannot enter Play: an application component has not been registered for copying.";
            return false;
        }
    }
    auto snapshot = std::make_unique<entt::registry>();
    const auto &entities = scene.storage<entt::entity>();
    std::vector<entt::entity> inactive;
    for (std::size_t i = 0; i < entities.size(); ++i) {
        const auto entity = entities.data()[i];
        const auto copy = snapshot->create(entity);
        if (copy != entity) throw std::runtime_error("Could not preserve entity ID for Play mode");
        if (!scene.valid(entity)) inactive.push_back(entity);
    }
    for (auto entity : inactive) snapshot->destroy(entity);
    copy_component<tag_component>(scene, *snapshot);
    copy_component<transform_component>(scene, *snapshot);
    copy_component<camera_component>(scene, *snapshot);
    copy_component<first_person_controller_component>(scene, *snapshot);
    copy_component<joint_component>(scene, *snapshot);
    copy_component<model_renderer_component>(scene, *snapshot);
    copy_component<sprite_renderer_component>(scene, *snapshot);
    for (const auto &copy : play_component_copies) copy(scene, *snapshot);
    editor_scene = std::move(snapshot);
    error.clear(); return true;
}

void scene_manager_t::duplicate_registered_components(entt::entity source, entt::entity destination) {
    for (const auto &entry : component_codecs) entry.second.duplicate(scene, source, destination);
}

bool scene_manager_t::registered_component_requires_transform(entt::entity entity) const {
    for (const auto &entry : component_codecs)
        if (entry.second.requires_transform(scene, entity)) return true;
    return false;
}

void scene_manager_t::destroy_entity(entt::entity entity) {
    if (!scene.valid(entity)) return;
    for (auto [owner, joint] : scene.view<joint_component>().each())
        if (joint.target == entity) joint.target = entt::null;
    for (auto [owner, controller] : scene.view<first_person_controller_component>().each()) {
        if (controller.camera_entity == entity) controller.camera_entity = entt::null;
        if (controller.head_entity == entity) controller.head_entity = entt::null;
        if (controller.body_entity == entity) controller.body_entity = entt::null;
    }
    scene.destroy(entity);
}

void scene_manager_t::end_play() {
    if (editor_scene) {
        scene = std::move(*editor_scene);
        editor_scene.reset();
    }
}

namespace {
using json = nlohmann::json;
json vec3(const glm::vec3 &v) { return json::array({v.x, v.y, v.z}); }
json quat(const glm::quat &q) { return json::array({q.w, q.x, q.y, q.z}); }
glm::vec3 read_vec3(const json &v) { auto a = v.get<std::array<float, 3>>(); return {a[0], a[1], a[2]}; }
glm::quat read_quat(const json &v) { auto a = v.get<std::array<float, 4>>(); return {a[0], a[1], a[2], a[3]}; }
}

bool scene_manager_t::save_project_scene(const std::filesystem::path &path, std::string &error) const {
    try {
        const std::array<entt::id_type, 7> supported = {entt::type_hash<tag_component>::value(), entt::type_hash<transform_component>::value(),
            entt::type_hash<camera_component>::value(), entt::type_hash<first_person_controller_component>::value(), entt::type_hash<joint_component>::value(),
            entt::type_hash<model_renderer_component>::value(), entt::type_hash<sprite_renderer_component>::value()};
        for (auto &&[id, storage] : scene.storage())
            if (!storage.empty() && std::find(supported.begin(), supported.end(), id) == supported.end() && !serialized_types.count(id))
                throw std::runtime_error("Scene contains a component type that cannot yet be serialized");
        json document = {{"version", 1}, {"custom_components_version", 1}, {"entities", json::array()}};
        std::unordered_map<entt::entity, unsigned> ids;
        for (auto entity : scene.view<entt::entity>()) ids.emplace(entity, static_cast<unsigned>(ids.size()));
        auto reference = [&](entt::entity entity) -> json {
            if (entity == entt::null) return nullptr;
            auto it = ids.find(entity);
            if (it == ids.end()) return nullptr;
            return it->second;
        };
        for (auto entity : scene.view<entt::entity>()) {
            json item = {{"id", ids.at(entity)}};
            if (auto *tag = scene.try_get<tag_component>(entity)) item["name"] = tag->name;
            if (auto *t = scene.try_get<transform_component>(entity)) {
                item["transform"] = {{"position", vec3(t->position)}, {"rotation", quat(t->rotation)}, {"scale", vec3(t->scale)}};
            }
            if (auto *m = scene.try_get<model_renderer_component>(entity)) item["model"] = m->model_path();
            if (auto *sprite = scene.try_get<sprite_renderer_component>(entity)) item["sprite"] = sprite->sprite_path();
            if (auto *c = scene.try_get<camera_component>(entity)) {
                item["camera"] = {{"field_of_view", c->field_of_view}, {"near_plane", c->near_plane}, {"far_plane", c->far_plane},
                    {"orthographic", c->is_orthographic}, {"background", {c->background_color.r, c->background_color.g, c->background_color.b, c->background_color.a}},
                    {"skybox_enabled", c->skybox_enabled}, {"skybox_faces", c->skybox_faces}};
            }
            if (auto *c = scene.try_get<first_person_controller_component>(entity)) {
                item["controller"] = {{"speed", c->speed}, {"sensitivity", c->sensitivity}, {"can_fly", c->can_fly},
                    {"camera", reference(c->camera_entity)}, {"head", reference(c->head_entity)}, {"body", reference(c->body_entity)}};
            }
            if (auto *j = scene.try_get<joint_component>(entity)) {
                item["joint"] = {{"target", reference(j->target)}, {"position", vec3(j->offset.position)}, {"rotation", quat(j->offset.rotation)}, {"scale", vec3(j->offset.scale)}};
            }
            for (const auto &entry : component_codecs) {
                json value;
                entry.second.save(scene, entity, value);
                if (!value.is_null()) item["custom_components"][entry.first] = std::move(value);
            }
            document["entities"].push_back(std::move(item));
        }
        const auto temp = path.string() + ".tmp";
        { std::ofstream output(temp, std::ios::trunc); if (!output || !(output << document.dump(2) << '\n') || !output.flush()) throw std::runtime_error("Cannot write temporary scene file"); }
#ifdef _WIN32
        if (!MoveFileExW(std::filesystem::path(temp).c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
            throw std::runtime_error("Cannot replace scene file: " + std::to_string(GetLastError()));
#else
        std::filesystem::rename(temp, path);
#endif
        error.clear(); return true;
    } catch (const std::exception &e) { error = "Cannot save scene: " + std::string(e.what()); return false; }
}

bool scene_manager_t::load_project_scene(const std::filesystem::path &path, std::string &error) {
    try {
        std::ifstream input(path);
        if (!input) { error = "Cannot open scene: " + path.string(); return false; }
        json document; input >> document;
        if (document.value("version", 1) != 1) throw std::runtime_error("Unsupported scene version");
        const auto &items = document.at("entities");
        if (!items.is_array()) throw std::runtime_error("entities must be an array");
        entt::registry loaded;
        std::unordered_map<unsigned, entt::entity> ids;
        auto versions = entity_versions;
        using traits = entt::entt_traits<entt::entity>;
        const auto tombstone = traits::to_version(entt::tombstone);
        const auto &entities = scene.storage<entt::entity>();
        for (std::size_t i = 0; i < entities.size(); ++i) {
            const auto entity = entities.data()[i];
            const auto key = static_cast<unsigned>(traits::to_entity(entity));
            const auto version = static_cast<unsigned>(traits::to_version(entity));
            auto [it, inserted] = versions.emplace(key, version);
            if (!inserted) it->second = std::max(it->second, version);
        }
        if (items.size() >= traits::entity_mask) throw std::runtime_error("Too many scene entities");
        unsigned index = 0;
        for (const auto &item : items) {
            const auto id = item.value("id", index);
            const auto probe = traits::construct(index, 0);
            const auto old_version = scene.current(probe);
            if (old_version != tombstone) {
                auto [it, inserted] = versions.emplace(index, old_version);
                if (!inserted) it->second = std::max(it->second, static_cast<unsigned>(old_version));
            }
            const auto previous = versions.find(index);
            const unsigned version = previous == versions.end() ? 0 : previous->second + 1;
            if (version >= tombstone) throw std::runtime_error("Entity generation exhausted; restart the application");
            const auto hint = traits::construct(index, version);
            const auto entity = loaded.create(hint);
            if (entity != hint) throw std::runtime_error("Cannot allocate scene entity");
            versions[index++] = version;
            if (!ids.emplace(id, entity).second) throw std::runtime_error("Duplicate entity ID");
        }
        auto reference = [&](const json &value) -> entt::entity {
            if (value.is_null()) return entt::null;
            auto it = ids.find(value.get<unsigned>());
            if (it == ids.end()) throw std::runtime_error("Unknown entity reference");
            return it->second;
        };
        index = 0;
        for (const auto &item : items) {
            auto entity = ids.at(item.value("id", index++));
            if (item.contains("name")) loaded.emplace<tag_component>(entity).name = item.at("name").get<std::string>();
            if (item.contains("transform") || item.contains("position") || item.contains("rotation") || item.contains("scale")) {
                auto &t = loaded.emplace<transform_component>(entity);
                if (item.contains("transform")) {
                    const auto &v = item.at("transform");
                    t.position = read_vec3(v.at("position")); t.rotation = read_quat(v.at("rotation")); t.scale = read_vec3(v.at("scale"));
                } else {
                    if (item.contains("position")) t.position = read_vec3(item.at("position"));
                    if (item.contains("rotation")) t.set_euler_rotation(read_vec3(item.at("rotation")));
                    if (item.contains("scale")) t.scale = read_vec3(item.at("scale"));
                }
            }
            if (item.contains("model")) {
                std::ignore = loaded.get_or_emplace<transform_component>(entity);
                auto &m = loaded.emplace<model_renderer_component>(entity); auto model_path = item.at("model").get<std::string>();
                if (!m.set_model(model_path)) throw std::runtime_error("Cannot load model: " + model_path);
            }
            if (item.contains("sprite")) {
                std::ignore = loaded.get_or_emplace<transform_component>(entity);
                auto &sprite = loaded.emplace<sprite_renderer_component>(entity);
                const auto name = item.at("sprite").get<std::string>(); if (!name.empty()) sprite.set_sprite(name);
            }
            if (item.contains("camera")) {
                const auto &v = item.at("camera"); auto &c = loaded.emplace<camera_component>(entity);
                c.field_of_view = v.value("field_of_view", c.field_of_view); c.near_plane = v.value("near_plane", c.near_plane); c.far_plane = v.value("far_plane", c.far_plane);
                if (!c.valid_projection()) throw std::runtime_error("Invalid camera projection parameters");
                c.is_orthographic = v.value("orthographic", false);
                if (v.contains("background")) { auto a = v.at("background").get<std::array<float, 4>>(); c.background_color = {a[0],a[1],a[2],a[3]}; }
                if (v.contains("skybox_faces")) c.skybox_faces = v.at("skybox_faces").get<std::array<std::string, 6>>();
                c.skybox_enabled = v.value("skybox_enabled", v.contains("skybox_faces"));
                if (v.value("controller", false)) { auto &f = loaded.emplace<first_person_controller_component>(entity); f.can_fly = v.value("can_fly", false); }
            }
            if (item.contains("controller")) {
                const auto &v = item.at("controller"); auto &c = loaded.get_or_emplace<first_person_controller_component>(entity);
                c.speed = v.value("speed", c.speed); c.sensitivity = v.value("sensitivity", c.sensitivity); c.can_fly = v.value("can_fly", c.can_fly);
                c.camera_entity = reference(v.value("camera", json(nullptr))); c.head_entity = reference(v.value("head", json(nullptr))); c.body_entity = reference(v.value("body", json(nullptr)));
            }
            if (item.contains("joint")) {
                const auto &v = item.at("joint"); auto &j = loaded.emplace<joint_component>(entity);
                j.target = reference(v.at("target")); j.offset.position = read_vec3(v.at("position")); j.offset.rotation = read_quat(v.at("rotation")); j.offset.scale = read_vec3(v.at("scale"));
            }
            if (item.contains("custom_components")) {
                const auto &custom = item.at("custom_components");
                if (!custom.is_object()) throw std::runtime_error("custom_components must be an object");
                for (auto it = custom.begin(); it != custom.end(); ++it) {
                    auto codec = component_codecs.find(it.key());
                    if (codec == component_codecs.end()) throw std::runtime_error("Unknown custom component: " + it.key());
                    codec->second.load(loaded, entity, it.value());
                    if (codec->second.requires_transform(loaded, entity))
                        std::ignore = loaded.get_or_emplace<transform_component>(entity);
                }
            }
        }
        if (!document.contains("custom_components_version")) {
            for (const auto &entry : component_codecs)
                if (entry.second.migrate_legacy) entry.second.migrate_legacy(loaded);
        } else if (document.at("custom_components_version") != 1) {
            throw std::runtime_error("Unsupported custom components version");
        }
        scene = std::move(loaded); entity_versions = std::move(versions); error.clear(); return true;
    } catch (const std::exception &e) { error = "Invalid scene " + path.string() + ": " + e.what(); return false; }
}

void scene_manager_t::load_demo_scene() {
}

void scene_manager_t::load_scene() {
}

// void scene_manager_t::init(context_t *ctx) {
//     for (auto &system : systems.init)
//         system(ctx);
// }

// void scene_manager_t::tick(context_t *ctx, float delta_time) {
//     for (auto &system : systems.tick)
//         system(ctx, delta_time);
// }

// void scene_manager_t::render(context_t *ctx, float delta_time, const camera_component *camera_component) {
//     for (auto &system : systems.render)
//         system(ctx, delta_time, camera_component);
// }

// void scene_manager_t::inspector(context_t *ctx, float delta_time, entt::entity selected_entity) {
//     for (auto &system : systems.inspector)
//         system(ctx, delta_time, selected_entity);
// }
} // namespace dt