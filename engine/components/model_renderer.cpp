#include <utils/imgui.h>
#include "components/model_renderer.h"
#include "components/transform.h"
#include "core/context.h"
#include "renderer/renderer.h"
#include "scene/scene_manager.h"

namespace dt {
bool model_renderer_component::set_model(const std::string &new_path) {
    if (new_path.empty()) { model.reset(); path.clear(); return true; }
    std::filesystem::path relative(new_path);
    if (relative.is_absolute() || relative.lexically_normal().string().compare(0, 2, "..") == 0) {
        ERROR("model path must be relative to assets: {}", new_path);
        return false;
    }
    const auto normalized = relative.lexically_normal().generic_string();
    if (model && path == normalized) asset<model_t>::invalidate(normalized);
    asset<model_t> loaded(normalized);
    if (!loaded.has()) return false;
    model = loaded.get();
    path = loaded.path;
    if (model->has_missing_textures) asset<model_t>::invalidate(path);
    return true;
}
void model_renderer_system_t::render(context_t *ctx, float, const camera_component *camera) {
    for (auto [entity, transform, renderer] : ctx->scene_manager->scene.view<transform_component, model_renderer_component>().each()) {
        if (!renderer.model) continue;
        for (auto &part : renderer.model->parts) {
            if (!part.material->shader_asset.has()) continue;
            ctx->renderer->update_shader_uniforms(*part.material->shader_asset.get(), camera);
            ctx->renderer->draw(transform.get_model_matrix() * part.transform, *part.mesh, *part.material);
        }
    }
}
void model_renderer_system_t::inspector(context_t *ctx, float, entt::entity entity) {
    if (!ctx->scene_manager->scene.valid(entity)) return;
    auto *renderer = ctx->scene_manager->scene.try_get<model_renderer_component>(entity);
    if (!renderer) return;
    const bool header_open = ImGui::CollapsingHeader("Model Renderer", ImGuiTreeNodeFlags_CompactArrow);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    bool remove_component = false;
    if (ImGui::BeginPopupContextItem()) {
        remove_component = ImGui::MenuItem("Remove Component");
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
    if (remove_component) { ctx->scene_manager->scene.remove<model_renderer_component>(entity); return; }
    if (header_open) {
        std::string path = renderer->model_path();
        ImGui::PropertyLabel("Model path");
        if (ImGui::InputText("##Model path", &path, ImGuiInputTextFlags_EnterReturnsTrue)) renderer->set_model(path);
        if (ImGui::BeginDragDropTarget()) {
            if (const auto *payload = ImGui::AcceptDragDropPayload("DT_MODEL_PATH"))
                renderer->set_model(static_cast<const char *>(payload->Data));
            ImGui::EndDragDropTarget();
        }
    }
}
}
