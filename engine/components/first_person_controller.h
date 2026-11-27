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

#include "components/transform.h"
#include "core/input_manager.h"
#include "core/window.h"
#include "scene/scene_manager.h"

namespace dt {
class transform_component;
class camera_component;

class first_person_controller_component {
  public:
    float speed = 5.0f;
    float sensitivity = 0.1f;
    bool can_fly = false;
    // Null means the camera on this entity. A separate camera follows the body.
    entt::entity camera_entity = entt::null;
    entt::entity head_entity = entt::null;
    entt::entity body_entity = entt::null;

    static void move(const glm::vec3 input, const float speed, transform_component &body_transform);
    static void look(const glm::vec2 input, const float sensitivity, transform_component &head_transform, transform_component &body_transform);

    friend class first_person_controller_system_t;
};

class first_person_controller_system_t {
  public:
    void init(context_t *ctx);
    void tick(context_t *ctx, float dt);
    void inspector(context_t *ctx, float dt, entt::entity selected_entity);
  private:
    bool mouse_was_captured = false;
};
} // namespace dt
