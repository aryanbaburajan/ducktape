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

#include "core/asset.h"
#include "renderer/material.h"
#include "renderer/mesh.h"

namespace dt {
class camera_component;

class sprite_renderer_component {
  public:
    sprite_renderer_component();
    sprite_renderer_component(const sprite_renderer_component &other);

    void set_sprite(const std::string &path);
    std::string sprite_path() const;
    const mesh_t *rendered_mesh() const { return material_asset.has() && material_asset->shader_asset.has() ? &mesh : nullptr; }

  protected:
    asset<material_t> material_asset;
    mesh_t &mesh;

    friend class sprite_renderer_system_t;
};

class sprite_renderer_system_t {
  public:
    void render(context_t *ctx, float dt, const camera_component *active_camera);
    void inspector(context_t *ctx, float dt, entt::entity selected_entity);
};
} // namespace dt
