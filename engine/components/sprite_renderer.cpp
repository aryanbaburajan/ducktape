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

#include <utils/imgui.h>

#include "components/sprite_renderer.h"
#include "components/transform.h"
#include "core/context.h"
#include "core/log.h"
#include "renderer/renderer.h"
#include "scene/scene_manager.h"

namespace dt {
sprite_renderer_component::sprite_renderer_component() : mesh(mesh_t::quad()), material_asset("") {
    material_asset.make_local_copy();
}

sprite_renderer_component::sprite_renderer_component(const sprite_renderer_component &other) : sprite_renderer_component() {
    if (material_asset.has() && other.material_asset.has())
        *material_asset.get() = *other.material_asset.get();
}

std::string sprite_renderer_component::sprite_path() const {
    auto it = material_asset->texture_assets.find("diffuse");
    return it == material_asset->texture_assets.end() ? std::string{} : it->second.path;
}

void sprite_renderer_component::set_sprite(const std::string &path) {
    asset<texture_t>::invalidate(path);
    material_asset->texture_assets.insert_or_assign("diffuse", asset<texture_t>(path));
}

void sprite_renderer_system_t::render(context_t *ctx, float dt, const camera_component *active_camera) {
    auto view = ctx->scene_manager->scene.view<transform_component, sprite_renderer_component>();

    for (auto [entity, transform, sprite_renderer] : view.each()) {
        if (sprite_renderer.material_asset.has() && sprite_renderer.material_asset->shader_asset.has()) {
            ctx->renderer->update_shader_uniforms(*sprite_renderer.material_asset->shader_asset.get(), active_camera);
            ctx->renderer->draw(transform.get_model_matrix(), sprite_renderer.mesh, *sprite_renderer.material_asset.get());
        }
    }
}

void sprite_renderer_system_t::inspector(context_t *ctx, float dt, entt::entity selected_entity) {
    auto view = ctx->scene_manager->scene.view<sprite_renderer_component>();

    for (auto [entity, sprite_renderer] : view.each()) {
        if (entity != selected_entity)
            continue;

        const bool header_open = ImGui::CollapsingHeader("Sprite Renderer", ImGuiTreeNodeFlags_CompactArrow);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        bool remove_component = false;
        if (ImGui::BeginPopupContextItem()) {
            remove_component = ImGui::MenuItem("Remove Component");
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar();
        if (remove_component) { ctx->scene_manager->scene.remove<sprite_renderer_component>(entity); return; }
        if (header_open) {
            auto &textures = sprite_renderer.material_asset->texture_assets;
            auto it = textures.find("diffuse");
            std::string path = it == textures.end() ? "" : it->second.path;
            ImGui::PropertyLabel("Texture path");
            if (ImGui::InputText("##Texture path", &path, ImGuiInputTextFlags_EnterReturnsTrue) && !path.empty())
                sprite_renderer.set_sprite(path);
        }
    }
}
} // namespace dt
