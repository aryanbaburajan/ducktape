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

#include "components/model_renderer.h"
#include "panels/hierarchy_panel.h"
#include "panels/panel_base.h"
#include "renderer/texture.h"
#include "utils/stb_image.h"
#include <chrono>
#include <unordered_map>

namespace dt {
class resource_browser_panel : public panel_base {
  public:
    const char *name() const override { return "Assets"; }
    void start(context_t *ctx) override {
        root = (std::filesystem::current_path() / "assets").lexically_normal();
        current = root;
        history.push_back(root);
        hierarchy = ctx->editor->get_panel<hierarchy_panel>();
    }

    void draw(context_t *ctx, float) override {
        auto open_error = ctx->editor->poll_asset_open_errors();
        if (!open_error.empty()) error = open_error;
        if (!is_open) return;
        ImGui::Begin("Assets###Resource Browser", &is_open);
        const float button_size = ImGui::GetFrameHeight();
        if (ImGui::Button("<", ImVec2(button_size, button_size)) && history_index > 0) navigate_history(history_index - 1);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Back");
        ImGui::SameLine();
        if (ImGui::Button(">", ImVec2(button_size, button_size)) && history_index + 1 < history.size()) navigate_history(history_index + 1);
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Forward");
        ImGui::SameLine();
        if (ImGui::Button("Up", ImVec2(button_size, button_size)) && current != root) navigate(current.parent_path());
        ImGui::SameLine();
        if (ImGui::Button(grid_view ? "List" : "Grid")) grid_view = !grid_view;
        ImGui::SetNextItemWidth(-1);
        if (ImGui::InputTextWithHint("##AssetSearch", "Search assets", filter.InputBuf, IM_ARRAYSIZE(filter.InputBuf))) {
            filter.Build(); dirty = true;
        }
        const float path_width = ImMax(1.f, ImGui::GetContentRegionAvail().x - button_size - ImGui::GetStyle().ItemSpacing.x);
        ImGui::BeginChild("asset_path", ImVec2(path_width, button_size), false, ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoScrollbar);
        if (ImGui::Button("Assets##root")) navigate(root);
        auto breadcrumb = root;
        auto relative = current.lexically_relative(root);
        if (relative != ".") for (const auto &part : relative) {
            breadcrumb /= part;
            ImGui::SameLine(); ImGui::TextUnformatted("/"); ImGui::SameLine();
            ImGui::PushID(breadcrumb.string().c_str());
            if (ImGui::Button(part.string().c_str())) navigate(breadcrumb);
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::SameLine();
        if (ImGui::Button("+", ImVec2(button_size, button_size))) ImGui::OpenPopup("Create asset");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Create asset");
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        if (ImGui::BeginPopup("Create asset")) {
            if (ImGui::MenuItem("New folder")) begin_edit(action::create_folder, {});
            if (ImGui::MenuItem("New file")) begin_edit(action::create_file, {});
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar();
        if (!error.empty()) ImGui::TextWrapped("%s", error.c_str());
        ImGui::Separator();
        refresh_if_needed();
        ImGui::BeginChild("resources", ImVec2(0, 0), true);
        if (entries.empty()) ImGui::TextDisabled(filter.IsActive() ? "No matching assets." : "This folder is empty.");
        const float cell_width = 86.f;
        int columns = grid_view ? ImMax(1, (int)(ImGui::GetContentRegionAvail().x / cell_width)) : 1;
        if (grid_view) ImGui::Columns(columns, "asset_grid", false);
        for (const auto &entry : entries) {
            draw_entry(ctx, entry);
            if (grid_view) ImGui::NextColumn();
        }
        if (grid_view) ImGui::Columns(1);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        if (ImGui::BeginPopupContextWindow("Assets background", ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems)) {
            if (ImGui::MenuItem("New folder")) begin_edit(action::create_folder, {});
            if (ImGui::MenuItem("New file")) begin_edit(action::create_file, {});
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar();
        const bool focused = ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
        if (focused && !ImGui::GetIO().WantTextInput && !selected.empty()) {
            if (ImGui::IsKeyPressed(ImGuiKey_F2)) begin_edit(action::rename, selected);
            if (ImGui::IsKeyPressed(ImGuiKey_Delete)) { delete_target = selected; open_delete = true; }
        }
        ImGui::EndChild();
        draw_dialogs();
        ImGui::End();
    }

  private:
    enum class action { none, create_folder, create_file, rename };
    struct thumbnail { std::filesystem::file_time_type modified; std::shared_ptr<texture_t> texture; };
    std::filesystem::path root, current, selected, edit_target, delete_target;
    std::vector<std::filesystem::path> history;
    size_t history_index = 0;
    std::vector<std::filesystem::directory_entry> entries;
    std::unordered_map<std::string, thumbnail> thumbnails;
    std::chrono::steady_clock::time_point next_refresh{};
    hierarchy_panel *hierarchy = nullptr;
    ImGuiTextFilter filter;
    action editing = action::none;
    std::string edit_name, error;
    bool open_edit = false, open_delete = false, grid_view = true, dirty = true;

    static std::string extension(const std::filesystem::path &path) {
        auto ext = path.extension().string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return ext;
    }
    static bool is_model(const std::filesystem::path &path) {
        auto ext = extension(path);
        return ext == ".obj" || ext == ".fbx" || ext == ".gltf" || ext == ".glb" || ext == ".dae" || ext == ".3ds" || ext == ".blend" || ext == ".stl";
    }
    static bool is_image(const std::filesystem::path &path) {
        auto ext = extension(path);
        return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".tga" || ext == ".gif" || ext == ".psd" || ext == ".hdr";
    }
    void navigate_history(size_t index) {
        history_index = index; current = history[index]; selected.clear(); filter.Clear(); dirty = true;
    }
    void navigate(const std::filesystem::path &path) {
        if (path == current) return;
        history.resize(history_index + 1); history.push_back(path); navigate_history(history.size() - 1);
    }
    void refresh_if_needed() {
        auto now = std::chrono::steady_clock::now();
        if (!dirty && now < next_refresh) return;
        next_refresh = now + std::chrono::seconds(1); dirty = false;
        std::vector<std::filesystem::directory_entry> found;
        std::error_code ec;
        if (filter.IsActive()) {
            for (std::filesystem::recursive_directory_iterator it(root, std::filesystem::directory_options::skip_permission_denied, ec), end; it != end && !ec; it.increment(ec)) {
                if (it->is_symlink(ec)) { it.disable_recursion_pending(); continue; }
                if (filter.PassFilter(it->path().filename().string().c_str())) found.push_back(*it);
            }
        } else {
            for (std::filesystem::directory_iterator it(current, std::filesystem::directory_options::skip_permission_denied, ec), end; it != end && !ec; it.increment(ec))
                if (!it->is_symlink(ec)) found.push_back(*it);
        }
        if (ec) error = "Cannot read assets: " + ec.message();
        else if (error.rfind("Cannot read assets:", 0) == 0) error.clear();
        std::sort(found.begin(), found.end(), [](const auto &a, const auto &b) {
            std::error_code e1, e2; bool ad = a.is_directory(e1), bd = b.is_directory(e2);
            return ad != bd ? ad : a.path().filename().string() < b.path().filename().string();
        });
        entries.swap(found);
        for (auto it = thumbnails.begin(); it != thumbnails.end();) {
            std::error_code file_ec;
            if (!std::filesystem::exists(it->first, file_ec)) it = thumbnails.erase(it);
            else ++it;
        }
        if (!selected.empty() && !std::filesystem::exists(selected, ec)) selected.clear();
    }
    std::shared_ptr<texture_t> get_thumbnail(const std::filesystem::path &path) {
        std::error_code ec;
        auto modified = std::filesystem::last_write_time(path, ec);
        if (ec) return {};
        auto key = path.string();
        auto it = thumbnails.find(key);
        if (it != thumbnails.end() && it->second.modified == modified) return it->second.texture;
        int w, h, channels;
        stbi_set_flip_vertically_on_load(false);
        auto *data = stbi_load(key.c_str(), &w, &h, &channels, 0);
        stbi_set_flip_vertically_on_load(true);
        std::shared_ptr<texture_t> texture;
        if (data) { texture = std::make_shared<texture_t>(data, w, h, channels); stbi_image_free(data); }
        thumbnails[key] = {modified, texture};
        return texture;
    }
    void begin_edit(action value, const std::filesystem::path &target) {
        editing = value; edit_target = target;
        edit_name = value == action::rename ? target.filename().string() : "";
        error.clear(); open_edit = true;
    }
    void activate_entry(context_t *ctx, const std::filesystem::path &path, bool directory) {
        if (!ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) || ImGui::IsDragDropActive()) return;
        if (directory) navigate(path);
        else ctx->editor->open_asset(path, error);
    }
    void draw_entry(context_t *ctx, const std::filesystem::directory_entry &entry) {
        auto path = entry.path();
        std::error_code ec;
        bool directory = entry.is_directory(ec);
        auto title = filter.IsActive() ? path.lexically_relative(root).generic_string() : path.filename().string();
        ImGui::PushID(path.string().c_str());
        if (grid_view) {
            ImGui::BeginGroup();
            ImVec2 pos = ImGui::GetCursorScreenPos();
            float width = ImMax(1.f, ImMin(80.f, ImGui::GetColumnWidth() - ImGui::GetStyle().ItemSpacing.x));
            if (ImGui::Selectable("##asset", selected == path, ImGuiSelectableFlags_AllowDoubleClick, ImVec2(width, width))) {
                selected = path;
                activate_entry(ctx, path, directory);
            }
            auto *draw = ImGui::GetWindowDrawList();
            auto texture = !directory && is_image(path) ? get_thumbnail(path) : nullptr;
            if (texture) {
                float preview_size = ImMax(1.f, ImMin(48.f, width - ImGui::GetFontSize() - 10.f));
                float scale = ImMin(preview_size / texture->width, preview_size / texture->height);
                ImVec2 size(texture->width * scale, texture->height * scale);
                ImVec2 a(pos.x + (width - size.x) * .5f, pos.y + 4.f + (preview_size - size.y) * .5f);
                draw->AddImage((ImTextureID)(intptr_t)texture->id, a, ImVec2(a.x + size.x, a.y + size.y));
            } else {
                const ImU32 color = ImGui::GetColorU32(ImGuiCol_TextDisabled);
                const float x = pos.x + (width - 38.f) * .5f, y = pos.y + 9.f;
                if (directory) {
                    draw->AddRectFilled(ImVec2(x, y + 7.f), ImVec2(x + 38.f, y + 31.f), color, 3.f);
                    draw->AddRectFilled(ImVec2(x + 2.f, y + 3.f), ImVec2(x + 17.f, y + 12.f), color, 3.f);
                } else {
                    draw->AddRect(ImVec2(x + 5.f, y), ImVec2(x + 33.f, y + 37.f), color, 3.f, 0, 2.f);
                    const char *kind = is_model(path) ? "3D" : is_image(path) ? "IMG" : "FILE";
                    ImVec2 size = ImGui::CalcTextSize(kind);
                    draw->AddText(ImVec2(x + (38.f - size.x) * .5f, y + 12.f), color, kind);
                }
            }
            const float label_y = pos.y + ImMax(0.f, width - ImGui::GetFontSize() - 4.f);
            draw->PushClipRect(ImVec2(pos.x, label_y), ImVec2(pos.x + width, pos.y + width), true);
            draw->AddText(ImVec2(pos.x + 4.f, label_y), ImGui::GetColorU32(ImGuiCol_Text), title.c_str());
            draw->PopClipRect();
        } else {
            if (ImGui::Selectable("##asset", selected == path, ImGuiSelectableFlags_AllowDoubleClick, ImVec2(0, ImGui::GetTextLineHeight()))) {
                selected = path;
                activate_entry(ctx, path, directory);
            }
            const ImVec2 pos = ImGui::GetItemRectMin();
            const float icon_size = ImGui::GetTextLineHeight();
            const ImU32 color = ImGui::GetColorU32(ImGuiCol_TextDisabled);
            auto *draw = ImGui::GetWindowDrawList();
            const float x = pos.x + 2.f, y = pos.y + 1.f;
            if (directory) {
                draw->AddRectFilled(ImVec2(x, y + icon_size * .3f), ImVec2(x + icon_size, y + icon_size * .85f), color, 2.f);
                draw->AddRectFilled(ImVec2(x + 1.f, y + icon_size * .15f), ImVec2(x + icon_size * .48f, y + icon_size * .4f), color, 2.f);
            } else {
                draw->AddRect(ImVec2(x + 2.f, y), ImVec2(x + icon_size - 2.f, y + icon_size - 2.f), color, 2.f);
                if (is_model(path)) {
                    draw->AddLine(ImVec2(x + 4.f, y + icon_size * .5f), ImVec2(x + icon_size * .5f, y + 3.f), color);
                    draw->AddLine(ImVec2(x + icon_size * .5f, y + 3.f), ImVec2(x + icon_size - 4.f, y + icon_size * .5f), color);
                    draw->AddLine(ImVec2(x + 4.f, y + icon_size * .5f), ImVec2(x + icon_size - 4.f, y + icon_size * .5f), color);
                } else if (is_image(path)) {
                    draw->AddCircleFilled(ImVec2(x + icon_size * .4f, y + icon_size * .35f), 1.5f, color);
                    draw->AddLine(ImVec2(x + 4.f, y + icon_size - 5.f), ImVec2(x + icon_size * .6f, y + icon_size * .5f), color);
                    draw->AddLine(ImVec2(x + icon_size * .6f, y + icon_size * .5f), ImVec2(x + icon_size - 4.f, y + icon_size - 5.f), color);
                } else {
                    draw->AddLine(ImVec2(x + 4.f, y + icon_size * .4f), ImVec2(x + icon_size - 4.f, y + icon_size * .4f), color);
                    draw->AddLine(ImVec2(x + 4.f, y + icon_size * .65f), ImVec2(x + icon_size - 4.f, y + icon_size * .65f), color);
                }
            }
            draw->AddText(ImVec2(x + icon_size + ImGui::GetStyle().ItemInnerSpacing.x, pos.y), ImGui::GetColorU32(ImGuiCol_Text), title.c_str());
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", title.c_str());
        if (!directory && is_model(path) && ImGui::BeginDragDropSource()) {
            auto relative = path.lexically_relative(root).generic_string();
            ImGui::SetDragDropPayload("DT_MODEL_PATH", relative.c_str(), relative.size() + 1);
            ImGui::TextUnformatted(relative.c_str()); ImGui::EndDragDropSource();
        }
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        if (ImGui::BeginPopupContextItem()) {
            selected = path;
            if (!directory && is_model(path)) {
                auto entity = hierarchy->selected_entity;
                auto &scene = ctx->scene_manager->scene;
                bool can_assign = scene.valid(entity) && scene.all_of<model_renderer_component>(entity);
                if (ImGui::MenuItem("Assign to selected Model Renderer", nullptr, false, can_assign))
                    scene.get<model_renderer_component>(entity).set_model(path.lexically_relative(root).generic_string());
            }
            if (ImGui::MenuItem("Rename", "F2")) begin_edit(action::rename, path);
            if (ImGui::MenuItem("Delete...", "Del")) { delete_target = path; open_delete = true; }
            ImGui::EndPopup();
        }
        ImGui::PopStyleVar();
        if (grid_view) ImGui::EndGroup();
        ImGui::PopID();
    }
    void draw_dialogs() {
        if (open_edit) { ImGui::OpenPopup("Edit asset"); open_edit = false; }
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, ImVec4(0.f, 0.f, 0.f, 0.f));
        if (ImGui::BeginPopupModal("Edit asset", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted(editing == action::rename ? "Rename asset" : editing == action::create_folder ? "Create folder" : "Create file");
            if (editing == action::rename) ImGui::TextWrapped("Renaming can break scene references to this asset.");
            ImGui::InputText("Name", &edit_name);
            if (!error.empty()) ImGui::TextWrapped("%s", error.c_str());
            if (ImGui::Button("Save")) {
                error.clear(); std::filesystem::path name(edit_name);
                if (edit_name.empty() || name.has_parent_path() || name == "." || name == "..") error = "Enter a single file or folder name.";
                else {
                    auto destination = (editing == action::rename ? edit_target.parent_path() : current) / name;
                    std::error_code ec;
                    if (std::filesystem::exists(destination, ec)) error = "An asset with that name already exists.";
                    else if (ec) error = ec.message();
                    else {
                        if (editing == action::rename) std::filesystem::rename(edit_target, destination, ec);
                        else if (editing == action::create_folder) std::filesystem::create_directory(destination, ec);
                        else { std::ofstream file(destination, std::ios::out); if (!file) error = "Could not create file."; }
                        if (ec) error = ec.message();
                        if (error.empty()) { thumbnails.clear(); selected = destination; dirty = true; editing = action::none; ImGui::CloseCurrentPopup(); }
                    }
                }
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) { editing = action::none; error.clear(); ImGui::CloseCurrentPopup(); }
            ImGui::EndPopup();
        }
        ImGui::PopStyleColor();
        if (open_delete) { error.clear(); ImGui::OpenPopup("Delete asset"); open_delete = false; }
        if (ImGui::BeginPopupModal("Delete asset", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextWrapped("Delete %s and any contents? This can break scene references.", delete_target.filename().string().c_str());
            if (!error.empty()) ImGui::TextWrapped("%s", error.c_str());
            if (ImGui::Button("Delete")) {
                std::error_code ec; std::filesystem::remove_all(delete_target, ec);
                if (ec) error = "Could not delete asset: " + ec.message();
                else { thumbnails.clear(); selected.clear(); error.clear(); dirty = true; ImGui::CloseCurrentPopup(); }
            }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) { error.clear(); ImGui::CloseCurrentPopup(); }
            ImGui::EndPopup();
        }
    }
};
} // namespace dt
