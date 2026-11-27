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

#pragma once

#include <vector>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <unordered_set>
#include <unordered_map>

#include <entt/entt.hpp>
#include <nlohmann/json.hpp>
#include <stdexcept>

#include "core/log.h"
#include "core/stage.h"
#include "utils/sfinae.h"

namespace dt {
class context_t;
class camera_component;

template <typename T>
struct staged_delegate {
    stage_t stage;
    T delegate;
};

class system_group {
  public:
    std::vector<staged_delegate<entt::delegate<void(context_t *)>>> init;
    std::vector<staged_delegate<entt::delegate<void(context_t *)>>> shutdown;
    std::vector<staged_delegate<entt::delegate<void(context_t *)>>> scene_loaded;
    std::vector<staged_delegate<entt::delegate<void(context_t *, float)>>> tick;
    std::vector<staged_delegate<entt::delegate<void(context_t *, float)>>> post_tick;
    std::vector<staged_delegate<entt::delegate<void(context_t *, float, const camera_component *)>>> render;
    std::vector<staged_delegate<entt::delegate<void(context_t *, float, entt::entity)>>> inspector;
    std::vector<staged_delegate<entt::delegate<void(context_t *, float, entt::entity)>>> component_menu;
};

class scene_manager_t {
  public:
    entt::registry scene;
    system_group systems;

    void load_demo_scene();
    void load_scene();
    bool save_project_scene(const std::filesystem::path &path, std::string &error) const;
    bool load_project_scene(const std::filesystem::path &path, std::string &error);
    bool begin_play(std::string &error);
    void end_play();
    void destroy_entity(entt::entity entity);
    // Register codecs before scene loading. Component values must be copyable for Play and duplication.
    template <typename T, typename Save, typename Load>
    void register_serializable_component(const std::string &name, Save save, Load load,
                                         std::function<void(entt::registry &)> migrate_legacy = {},
                                         bool requires_transform = false) {
        if (name.empty() || component_codecs.count(name) || serialized_types.count(entt::type_hash<T>::value()))
            throw std::invalid_argument("Duplicate or empty custom component registration: " + name);
        register_play_component<T>();
        serialized_types.insert(entt::type_hash<T>::value());
        component_codec codec;
        codec.save = [save](const entt::registry &registry, entt::entity entity, nlohmann::json &output) {
            if (const auto *value = registry.try_get<T>(entity)) {
                output = save(*value);
                if (output.is_null()) throw std::runtime_error("Custom component serializer returned null");
            }
        };
        codec.load = [load](entt::registry &registry, entt::entity entity, const nlohmann::json &input) {
            registry.emplace<T>(entity, load(input));
        };
        codec.duplicate = [](entt::registry &registry, entt::entity source, entt::entity destination) {
            if (const auto *value = registry.try_get<T>(source)) registry.emplace<T>(destination, *value);
        };
        codec.requires_transform = [requires_transform](const entt::registry &registry, entt::entity entity) {
            return requires_transform && registry.all_of<T>(entity);
        };
        codec.migrate_legacy = std::move(migrate_legacy);
        component_codecs.emplace(name, std::move(codec));
    }
    void duplicate_registered_components(entt::entity source, entt::entity destination);
    bool registered_component_requires_transform(entt::entity entity) const;

    // Register application-defined, copyable components before entering Play.
    template <typename T>
    void register_play_component() {
        if (!play_component_types.insert(entt::type_hash<T>::value()).second) return;
        play_component_copies.emplace_back([](const entt::registry &source, entt::registry &destination) {
            for (auto entity : source.view<T>()) destination.emplace<T>(entity, source.get<T>(entity));
        });
    }

  private:
    struct component_codec {
        std::function<void(const entt::registry &, entt::entity, nlohmann::json &)> save;
        std::function<void(entt::registry &, entt::entity, const nlohmann::json &)> load;
        std::function<void(entt::registry &, entt::entity, entt::entity)> duplicate;
        std::function<void(entt::registry &)> migrate_legacy;
        std::function<bool(const entt::registry &, entt::entity)> requires_transform;
    };
    std::unordered_map<std::string, component_codec> component_codecs;
    std::unordered_set<entt::id_type> serialized_types;
    std::unique_ptr<entt::registry> editor_scene;
    std::unordered_map<unsigned, unsigned> entity_versions;
    std::unordered_set<entt::id_type> play_component_types;
    std::vector<std::function<void(const entt::registry &, entt::registry &)>> play_component_copies;
  public:
    template <auto FnPtr, typename System, typename Delegate>
    void bind(System &sys, std::vector<staged_delegate<Delegate>> &list, stage_t stage) {
        Delegate delegate{};
        delegate.template connect<FnPtr>(sys);
        list.push_back({stage, delegate});
    }

    template <typename... Args, typename Delegate>
    void invoke_all(std::vector<staged_delegate<Delegate>> &list, stage_t active_stage, Args &&...args) {
        for (auto &entry : list) {
            if (entry.stage == stage_t::both || entry.stage == active_stage)
                entry.delegate(std::forward<Args>(args)...);
        }
    }
};
} // namespace dt