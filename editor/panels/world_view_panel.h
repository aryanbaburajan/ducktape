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

#include <imguizmo/ImGuizmo.h>
#include <utils/imgui.h>

#include "components/camera.h"
#include "components/model_renderer.h"
#include "components/sprite_renderer.h"
#include "editor.h"
#include "panels/hierarchy_panel.h"
#include "panels/orbit_camera_math.h"
#include "panels/panel_base.h"

namespace dt {
class world_view_panel : public panel_base {
  public:
    const char *name() const override { return "World View"; }
    bool show_in_window_menu() const override { return false; }
    void start(context_t *ctx) override {
        hierarchy = ctx->editor->get_panel<hierarchy_panel>();
        input = ctx->input_manager;
        scene_manager = ctx->scene_manager;
        update_orbit_camera(ctx);
        editor_camera.shared_transform = &editor_transform;
        editor_camera.render_target_window = ctx->window->handle;
        update_orbit_camera(ctx);
        ctx->editor_camera = &editor_camera;
    }

    void draw(context_t *ctx, float dt) override {
        if (!ctx->editor->editor_view_open) { orbit_dragging = false; pan_dragging = false; return; }

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        const bool visible = ImGui::Begin("Editor View", &ctx->editor->editor_view_open);
        ImGui::PopStyleVar();
        const ImVec2 view_size = ImGui::GetContentRegionAvail();
        if (!visible || view_size.x < 1.f || view_size.y < 1.f) {
            orbit_dragging = false;
            pan_dragging = false;
            ImGui::End();
            return;
        }
        const ImVec2 view_pos = ImGui::GetCursorScreenPos();
        const ImVec2 scale = ImGui::GetIO().DisplayFramebufferScale;
        ctx->renderer->resize_editor_view({std::max(1, (int)(view_size.x * scale.x)), std::max(1, (int)(view_size.y * scale.y))});
        ctx->editor->editor_view_visible = true;
        ImGui::Image((ImTextureID)(intptr_t)ctx->renderer->editor_view_texture(), view_size, ImVec2(0, 1), ImVec2(1, 0));
        const bool game_captured = glfwGetInputMode(ctx->window->handle, GLFW_CURSOR) == GLFW_CURSOR_DISABLED;
        const bool hovered = !game_captured && ImGui::IsItemHovered();
        ImGui::BeginDisabled(game_captured);
        const bool toolbar_hovered = render_toolbar(view_pos, view_size);
        ImGui::EndDisabled();
        viewport_size = {std::max(1, (int)view_size.x), std::max(1, (int)view_size.y)};
        auto &camera = editor_camera;
        update_selected_pivot(dt);
        if (game_captured) { orbit_dragging = false; pan_dragging = false; }
        else handle_orbit_controls(ctx, hovered && !toolbar_hovered);
        update_orbit_camera(ctx);

        ImGuizmo::BeginFrame();
        ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
        ImGuizmo::SetRect(view_pos.x, view_pos.y, view_size.x, view_size.y);
        ImGuizmo::SetOrthographic(camera.is_orthographic);

        // todo: custom grid renderer implementation

        ImGui::PushClipRect(view_pos, ImVec2(view_pos.x + view_size.x, view_pos.y + view_size.y), true);
        ImGuizmo::Enable(!toolbar_hovered && !game_captured);
        draw_transform_gizmo(camera);
        if (hovered && !toolbar_hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
            !ImGuizmo::IsOver() && !ImGuizmo::IsUsing())
            select_mesh_at(ImGui::GetIO().MousePos, view_pos, view_size);
        ImGuizmo::Enable(true);
        ImGui::PopClipRect();
        ImGui::End();
    }

    void handle_orbit_controls(context_t *ctx, bool hovered) {
        const auto &io = ImGui::GetIO();
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Right) && hovered && !ImGuizmo::IsOver() && !ImGuizmo::IsUsing()) {
            finish_pivot_transition();
            orbit_dragging = true;
        }
        if (!input->is_mouse_down(MOUSE_BUTTON_RIGHT)) orbit_dragging = false;
        if (orbit_dragging) {
            auto delta = input->get_mouse_delta();
            orbit_yaw -= delta.x * 0.005f;
            orbit_pitch = glm::clamp(orbit_pitch - delta.y * 0.005f, -1.5533f, 1.5533f);
        }
        if (ImGui::IsMouseClicked(ImGuiMouseButton_Middle) && hovered && !ImGuizmo::IsOver() && !ImGuizmo::IsUsing()) {
            finish_pivot_transition();
            pan_dragging = true;
        }
        if (!input->is_mouse_down(MOUSE_BUTTON_MIDDLE)) pan_dragging = false;
        if (pan_dragging && viewport_size.y > 0) {
            const auto delta = input->get_mouse_delta();
            const float view_height = editor_camera.is_orthographic ? 2.f : 2.f * orbit_distance * std::tan(glm::radians(editor_camera.field_of_view) * 0.5f);
            const float units_per_pixel = view_height / viewport_size.y;
            const glm::vec3 pan = (-delta.x * editor_transform.right() - delta.y * editor_transform.up()) * units_per_pixel;
            orbit_target += pan;
            if (pivot_entity != entt::null) pivot_pan_offset += pan;
        }
        if (hovered && !ImGuizmo::IsOver() && io.MouseWheel != 0.f)
            orbit_distance = glm::clamp(orbit_distance * std::exp(-io.MouseWheel * 0.15f), 0.1f, 1000.f);
    }

    void update_selected_pivot(float dt) {
        const auto selected = hierarchy->selected_entity;
        const bool valid = scene_manager->scene.valid(selected) && scene_manager->scene.all_of<transform_component>(selected);
        const auto next = valid ? selected : entt::null;
        if (next != pivot_entity) {
            pivot_entity = next;
            pivot_pan_offset = glm::vec3(0.f);
            pivot_transition = valid;
        }
        if (!valid) return;
        const glm::vec3 target = scene_manager->scene.get<transform_component>(selected).position + pivot_pan_offset;
        if (pivot_transition) {
            const float alpha = 1.f - std::exp(-8.f * std::max(0.f, dt));
            orbit_target = glm::mix(orbit_target, target, alpha);
            if (glm::length(orbit_target - target) < 0.001f) {
                orbit_target = target;
                pivot_transition = false;
            }
            retarget_orbit(editor_transform.position, orbit_target, orbit_yaw, orbit_pitch, orbit_distance);
        } else {
            orbit_target = target;
        }
    }

    void finish_pivot_transition() {
        if (!pivot_transition || !scene_manager->scene.valid(pivot_entity) || !scene_manager->scene.all_of<transform_component>(pivot_entity)) return;
        orbit_target = scene_manager->scene.get<transform_component>(pivot_entity).position + pivot_pan_offset;
        retarget_orbit(editor_transform.position, orbit_target, orbit_yaw, orbit_pitch, orbit_distance);
        pivot_transition = false;
    }

    void update_orbit_camera(context_t *ctx) {
        float horizontal = std::cos(orbit_pitch);
        const glm::vec3 offset = orbit_distance * glm::vec3(std::sin(orbit_yaw) * horizontal, std::sin(orbit_pitch), -std::cos(orbit_yaw) * horizontal);
        editor_transform.position = orbit_target + offset;
        editor_transform.rotation = glm::quatLookAtLH(glm::normalize(-offset), glm::vec3(0.f, 1.f, 0.f));
        if (editor_camera.shared_transform) editor_camera.update_projection_view_matrix(viewport_size);
    }

    void draw_transform_gizmo(camera_component &camera) {
        if (scene_manager->scene.valid(hierarchy->selected_entity) && scene_manager->scene.any_of<transform_component>(hierarchy->selected_entity)) {
            transform_component &transform = scene_manager->scene.get<transform_component>(hierarchy->selected_entity);

            float snap = 1.f;
            if (gizmo_operation == ImGuizmo::OPERATION::ROTATE)
                snap = 45.f;

            glm::mat4 model = transform.get_model_matrix();
            ImGuizmo::Manipulate(glm::value_ptr(camera.view), glm::value_ptr(camera.projection), gizmo_operation, gizmo_mode, glm::value_ptr(model), NULL, input->is_key_down(KEY_LEFT_ALT) ? &snap : NULL);
            if (ImGuizmo::IsUsing())
                transform.set_model_matrix(model);
        }
    }

    void select_mesh_at(ImVec2 mouse, ImVec2 view_pos, ImVec2 view_size) {
        const float x = 2.f * (mouse.x - view_pos.x) / view_size.x - 1.f;
        const float y = 1.f - 2.f * (mouse.y - view_pos.y) / view_size.y;
        const glm::mat4 inverse_view_projection = glm::inverse(editor_camera.projection * editor_camera.view);
        glm::vec4 near_point = inverse_view_projection * glm::vec4(x, y, -1.f, 1.f);
        glm::vec4 far_point = inverse_view_projection * glm::vec4(x, y, 1.f, 1.f);
        if (std::abs(near_point.w) < 1e-8f || std::abs(far_point.w) < 1e-8f) return;
        const glm::vec3 origin = glm::vec3(near_point) / near_point.w;
        const glm::vec3 ray = glm::vec3(far_point) / far_point.w - origin;
        float nearest = 1.f;
        entt::entity selected = entt::null;
        auto test_mesh = [&](entt::entity entity, const mesh_t &mesh, const glm::mat4 &model) {
            for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
                const auto ia = mesh.indices[i], ib = mesh.indices[i + 1], ic = mesh.indices[i + 2];
                if (ia >= mesh.vertices.size() || ib >= mesh.vertices.size() || ic >= mesh.vertices.size()) continue;
                const glm::vec3 a = glm::vec3(model * glm::vec4(mesh.vertices[ia].position, 1.f));
                const glm::vec3 b = glm::vec3(model * glm::vec4(mesh.vertices[ib].position, 1.f));
                const glm::vec3 c = glm::vec3(model * glm::vec4(mesh.vertices[ic].position, 1.f));
                const glm::vec3 edge1 = b - a, edge2 = c - a;
                const glm::vec3 p = glm::cross(ray, edge2);
                const float determinant = glm::dot(edge1, p);
                if (std::abs(determinant) < 1e-8f) continue;
                const float inv_det = 1.f / determinant;
                const glm::vec3 offset = origin - a;
                const float u = glm::dot(offset, p) * inv_det;
                if (u < 0.f || u > 1.f) continue;
                const glm::vec3 q = glm::cross(offset, edge1);
                const float v = glm::dot(ray, q) * inv_det;
                if (v < 0.f || u + v > 1.f) continue;
                const float distance = glm::dot(edge2, q) * inv_det;
                if (distance >= 0.f && distance < nearest) { nearest = distance; selected = entity; }
            }
        };
        for (auto [entity, transform, renderer] : scene_manager->scene.view<transform_component, model_renderer_component>().each()) {
            if (const auto *model = renderer.get_model())
                for (const auto &part : model->parts)
                    if (part.mesh && part.material && part.material->shader_asset.has())
                        test_mesh(entity, *part.mesh, transform.get_model_matrix() * part.transform);
        }
        for (auto [entity, transform, renderer] : scene_manager->scene.view<transform_component, sprite_renderer_component>().each()) {
            if (const auto *mesh = renderer.rendered_mesh())
                test_mesh(entity, *mesh, transform.get_model_matrix());
        }
        hierarchy->selected_entity = selected;
    }

    bool render_toolbar(ImVec2 view_pos, ImVec2 view_size) {
        const float size = ImGui::GetFrameHeight();
        const float gap = 3.f, margin = 6.f, divider_space = 7.f;
        int columns = std::max(1, std::min(6, (int)((view_size.x - margin * 2.f + gap) / (size + gap))));
        if (columns > 3 && columns * (size + gap) - gap + divider_space > view_size.x - margin * 2.f)
            --columns;
        const bool show_divider = 2 / columns == 3 / columns;
        const int rows = (6 + columns - 1) / columns;
        const ImVec2 origin(view_pos.x + margin, view_pos.y + margin);
        const ImVec2 end(std::min(view_pos.x + view_size.x, origin.x + columns * (size + gap) + (show_divider ? divider_space : 0.f)),
                         std::min(view_pos.y + view_size.y, origin.y + rows * (size + gap)));
        const bool toolbar_hovered = ImGui::IsMouseHoveringRect(origin, end);
        ImGui::PushClipRect(view_pos, ImVec2(view_pos.x + view_size.x, view_pos.y + view_size.y), true);
        const char *labels[] = {"Translate", "Rotate", "Scale", "World", "Local", "Camera controls"};
        for (int i = 0; i < 6; ++i) {
            const float offset = show_divider && i >= 3 && i / columns == 3 / columns ? divider_space : 0.f;
            ImGui::SetCursorScreenPos(ImVec2(origin.x + (i % columns) * (size + gap) + offset, origin.y + (i / columns) * (size + gap)));
            if (i == 3 && show_divider) {
                const ImVec2 pos = ImGui::GetCursorScreenPos();
                const float x = pos.x - (gap + divider_space) * .5f;
                ImGui::GetWindowDrawList()->AddLine(ImVec2(x, pos.y + size * .25f), ImVec2(x, pos.y + size * .75f), ImGui::GetColorU32(ImGuiCol_Separator));
            }
            ImGui::PushID(i);
            const bool pressed = ImGui::InvisibleButton(labels[i], ImVec2(size, size));
            const bool active = (i == 0 && gizmo_operation == ImGuizmo::TRANSLATE) ||
                                (i == 1 && gizmo_operation == ImGuizmo::ROTATE) ||
                                (i == 2 && gizmo_operation == ImGuizmo::SCALE) ||
                                (i == 3 && gizmo_mode == ImGuizmo::WORLD) ||
                                (i == 4 && gizmo_mode == ImGuizmo::LOCAL);
            if (pressed) {
                if (i == 0) gizmo_operation = ImGuizmo::TRANSLATE;
                if (i == 1) gizmo_operation = ImGuizmo::ROTATE;
                if (i == 2) gizmo_operation = ImGuizmo::SCALE;
                if (i == 3) gizmo_mode = ImGuizmo::WORLD;
                if (i == 4) gizmo_mode = ImGuizmo::LOCAL;
            }
            ImDrawList *draw = ImGui::GetWindowDrawList();
            const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
            const ImVec2 c((a.x + b.x) * .5f, (a.y + b.y) * .5f);
            const ImU32 bg = ImGui::GetColorU32(active ? ImGuiCol_ButtonActive : ImGui::IsItemHovered() ? ImGuiCol_ButtonHovered : ImGuiCol_Button);
            const ImU32 fg = ImGui::GetColorU32(ImGuiCol_Text);
            draw->AddRectFilled(a, b, bg, ImGui::GetStyle().FrameRounding);
            const float r = size * .24f;
            if (i == 0) {
                draw->AddLine(ImVec2(c.x-r,c.y), ImVec2(c.x+r,c.y), fg, 1.5f);
                draw->AddLine(ImVec2(c.x,c.y-r), ImVec2(c.x,c.y+r), fg, 1.5f);
                draw->AddTriangleFilled(ImVec2(c.x+r+2,c.y), ImVec2(c.x+r-2,c.y-3), ImVec2(c.x+r-2,c.y+3), fg);
                draw->AddTriangleFilled(ImVec2(c.x,c.y-r-2), ImVec2(c.x-3,c.y-r+2), ImVec2(c.x+3,c.y-r+2), fg);
            } else if (i == 1) {
                draw->AddCircle(c, r, fg, 20, 1.5f);
                draw->AddTriangleFilled(ImVec2(c.x+r+2,c.y-1), ImVec2(c.x+r-3,c.y-4), ImVec2(c.x+r-3,c.y+2), fg);
            } else if (i == 2) {
                draw->AddLine(ImVec2(c.x-r,c.y+r), ImVec2(c.x+r,c.y-r), fg, 1.5f);
                draw->AddRect(ImVec2(c.x+r-3,c.y-r-3), ImVec2(c.x+r+2,c.y-r+2), fg, 0.f, 0, 1.5f);
                draw->AddRect(ImVec2(c.x-r-2,c.y+r-2), ImVec2(c.x-r+2,c.y+r+2), fg, 0.f, 0, 1.5f);
            } else if (i == 3) {
                draw->AddCircle(c, r, fg, 20, 1.3f);
                draw->AddEllipse(c, ImVec2(r*.45f,r), fg, 0.f, 20, 1.1f);
                draw->AddLine(ImVec2(c.x-r,c.y), ImVec2(c.x+r,c.y), fg, 1.1f);
            } else if (i == 4) {
                draw->AddRect(ImVec2(c.x-r,c.y-r), ImVec2(c.x+r,c.y+r), fg, 0.f, 0, 1.3f);
                draw->AddLine(ImVec2(c.x,c.y-r), ImVec2(c.x,c.y+r), fg, 1.1f);
                draw->AddLine(ImVec2(c.x-r,c.y), ImVec2(c.x+r,c.y), fg, 1.1f);
            } else {
                const char *text = "?";
                const ImVec2 text_size = ImGui::CalcTextSize(text);
                draw->AddText(ImVec2(c.x-text_size.x*.5f,c.y-text_size.y*.5f), fg, text);
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", i == 5 ? "Right-drag: orbit\nMiddle-drag: pan\nMouse wheel: zoom" : labels[i]);
            ImGui::PopID();
        }
        ImGui::PopClipRect();
        return toolbar_hovered;
    }

  private:
    hierarchy_panel *hierarchy;
    input_manager_t *input;
    scene_manager_t *scene_manager;
    transform_component editor_transform;
    camera_component editor_camera;
    float orbit_yaw = 0.f, orbit_pitch = 0.f, orbit_distance = 3.f;
    glm::vec3 orbit_target = glm::vec3(0.f);
    entt::entity pivot_entity = entt::null;
    glm::vec3 pivot_pan_offset = glm::vec3(0.f);
    bool pivot_transition = false;
    bool orbit_dragging = false, pan_dragging = false;
    glm::ivec2 viewport_size = {1280, 720};

    ImGuizmo::OPERATION gizmo_operation = ImGuizmo::TRANSLATE;
    ImGuizmo::MODE gizmo_mode = ImGuizmo::WORLD;
};
} // namespace dt
