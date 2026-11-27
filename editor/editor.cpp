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

#include <imgui/backends/imgui_impl_glfw.h>
#include <imgui/backends/imgui_impl_opengl3.h>
#include <filesystem>
#include <algorithm>
#include <cctype>
#include <system_error>
#if defined(__linux__) || defined(__APPLE__)
#include <spawn.h>
#include <sys/wait.h>
#include <cerrno>
extern char **environ;
#elif defined(_WIN32)
#include <windows.h>
#include <shellapi.h>
#endif

#include "core/log.h"
#include "core/window.h"
#include "editor.h"
#include "renderer/renderer.h"
#include "scene/scene_manager.h"
#include "panels/hierarchy_panel.h"
#include "panels/inspector_panel.h"
#include "panels/resource_browser_panel.h"

namespace dt {
static std::string normalize_asset_extension(std::string extension) {
    if (!extension.empty() && extension.front() != '.') extension.insert(extension.begin(), '.');
    std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return extension;
}

void editor_t::register_asset_open_handler(std::string extension, asset_open_handler handler) {
    extension = normalize_asset_extension(std::move(extension));
    if (handler) asset_open_handlers[extension] = std::move(handler);
    else asset_open_handlers.erase(extension);
}

bool editor_t::open_asset(const std::filesystem::path &path, std::string &error) {
    error.clear();
    std::error_code ec;
    const auto absolute_path = std::filesystem::absolute(path, ec);
    if (ec || !std::filesystem::is_regular_file(absolute_path, ec)) {
        error = "Cannot open asset: " + (ec ? ec.message() : std::string("file no longer exists."));
        return false;
    }
    auto handler = asset_open_handlers.find(normalize_asset_extension(absolute_path.extension().string()));
    if (handler != asset_open_handlers.end()) {
        if (handler->second(absolute_path, error)) return true;
        if (error.empty()) error = "The editor could not open this asset.";
        return false;
    }
#if defined(__linux__) || defined(__APPLE__)
#ifdef __APPLE__
    const char *opener = "open";
#else
    const char *opener = "xdg-open";
#endif
    std::string filename = absolute_path.string();
    char *args[] = {const_cast<char *>(opener), filename.data(), nullptr};
    pid_t pid;
    const int result = posix_spawnp(&pid, opener, nullptr, nullptr, args, environ);
    if (result != 0) {
        error = "Cannot launch the system file opener: " + std::error_code(result, std::generic_category()).message();
        return false;
    }
    pending_asset_opens.push_back({static_cast<int>(pid), absolute_path});
    return true;
#elif defined(_WIN32)
    auto result = reinterpret_cast<intptr_t>(ShellExecuteW(nullptr, L"open", absolute_path.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
    if (result <= 32) {
        error = "Cannot open asset with the system default application (error " + std::to_string(result) + ").";
        return false;
    }
    return true;
#else
    error = "Opening assets with a system application is not supported on this platform.";
    return false;
#endif
}

std::string editor_t::poll_asset_open_errors() {
    std::string errors;
#if defined(__linux__) || defined(__APPLE__)
    for (auto it = pending_asset_opens.begin(); it != pending_asset_opens.end();) {
        int status = 0;
        pid_t result = waitpid(static_cast<pid_t>(it->process_id), &status, WNOHANG);
        if (result == 0 || (result < 0 && errno == EINTR)) { ++it; continue; }
        if (result < 0 || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            if (!errors.empty()) errors += "\n";
            errors += "Could not open " + it->path.filename().string() + " with the system default application.";
        }
        it = pending_asset_opens.erase(it);
    }
#endif
    return errors;
}
// todo: use references over pointers
// todo: use const appropriately
editor_t::editor_t(const window_t &window) : window_handle(window.handle) {
    ImGui::CreateContext();
    // Apply the editor palette after the fork's default style has been initialized.
    ImGuiStyle &style = ImGui::GetStyle();
    auto rgb = [](float r, float g, float b) { return ImVec4(r / 255.f, g / 255.f, b / 255.f, 1.f); };
    const ImVec4 bg = rgb(37, 37, 38), light = rgb(82, 82, 85), very_light = rgb(90, 90, 95);
    const ImVec4 panel = rgb(51, 51, 55), hover = rgb(29, 151, 236), active = rgb(0, 119, 200);
    const ImVec4 text = rgb(255, 255, 255), disabled = rgb(151, 151, 151), border = rgb(78, 78, 78);
    auto *colors = style.Colors;
    colors[ImGuiCol_Text] = text; colors[ImGuiCol_TextDisabled] = disabled; colors[ImGuiCol_TextSelectedBg] = active;
    colors[ImGuiCol_WindowBg] = colors[ImGuiCol_ChildBg] = colors[ImGuiCol_PopupBg] = bg;
    colors[ImGuiCol_Border] = colors[ImGuiCol_BorderShadow] = border;
    colors[ImGuiCol_FrameBg] = panel; colors[ImGuiCol_FrameBgHovered] = hover; colors[ImGuiCol_FrameBgActive] = active;
    colors[ImGuiCol_TitleBg] = colors[ImGuiCol_TitleBgActive] = colors[ImGuiCol_TitleBgCollapsed] = bg;
    colors[ImGuiCol_MenuBarBg] = colors[ImGuiCol_ScrollbarBg] = panel;
    colors[ImGuiCol_ScrollbarGrab] = light; colors[ImGuiCol_ScrollbarGrabHovered] = colors[ImGuiCol_ScrollbarGrabActive] = very_light;
    colors[ImGuiCol_CheckMark] = active; colors[ImGuiCol_SliderGrab] = hover; colors[ImGuiCol_SliderGrabActive] = active;
    colors[ImGuiCol_Button] = panel; colors[ImGuiCol_ButtonHovered] = colors[ImGuiCol_ButtonActive] = hover;
    colors[ImGuiCol_Header] = panel; colors[ImGuiCol_HeaderHovered] = hover; colors[ImGuiCol_HeaderActive] = active;
    colors[ImGuiCol_Separator] = colors[ImGuiCol_SeparatorHovered] = colors[ImGuiCol_SeparatorActive] = border;
    colors[ImGuiCol_ResizeGrip] = bg; colors[ImGuiCol_ResizeGripHovered] = panel; colors[ImGuiCol_ResizeGripActive] = light;
    colors[ImGuiCol_PlotLines] = colors[ImGuiCol_PlotHistogram] = active;
    colors[ImGuiCol_PlotLinesHovered] = colors[ImGuiCol_PlotHistogramHovered] = hover;
    colors[ImGuiCol_ModalWindowDimBg] = bg;
    colors[ImGuiCol_DragDropTarget] = colors[ImGuiCol_NavCursor] = bg;
    colors[ImGuiCol_DockingPreview] = active;
    colors[ImGuiCol_Tab] = colors[ImGuiCol_TabDimmed] = bg;
    colors[ImGuiCol_TabSelected] = colors[ImGuiCol_TabDimmedSelected] = active;
    colors[ImGuiCol_TabHovered] = hover;
    style.WindowRounding = style.ChildRounding = style.FrameRounding = style.GrabRounding = 0.f;
    style.PopupRounding = style.ScrollbarRounding = style.TabRounding = 0.f;
    ImGuiIO &io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigDragClickToInputText = true;
    std::error_code settings_error;
    if (io.IniFilename && !std::filesystem::exists(io.IniFilename, settings_error) && !settings_error)
        apply_default_layout = true;

    ImGui_ImplGlfw_InitForOpenGL(window.handle, true);
    ImGui_ImplOpenGL3_Init("#version 440");

    const auto font_file = asset<texture_t>::get_absolute_path("engine/fonts/Geist/Geist-Regular.ttf").string();
    const char *font_path = font_file.c_str();
    if (std::filesystem::is_regular_file(font_path)) {
        io.FontDefault = io.Fonts->AddFontFromFileTTF(font_path, 15.f);
        if (io.FontDefault)
            LOG("editor font: Geist ({}; 15px)", font_path);
    } else {
        ERROR("editor font not found: {}; using ImGui default", font_path);
    }

    glfwMaximizeWindow(window.handle);

    LOG("editor constructed");
}

editor_t::~editor_t() {
    set_game_mouse_capture(false);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

void editor_t::set_game_mouse_capture(bool capture) {
    if (capture && (current_state != runtime || !game_view_open || !game_view_visible || !glfwGetWindowAttrib(window_handle, GLFW_FOCUSED))) return;
    if (capture == owns_game_mouse_capture) return;
    auto &io = ImGui::GetIO();
    if (capture) {
        previous_accepting_events = io.AppAcceptingEvents;
        previous_no_mouse = (io.ConfigFlags & ImGuiConfigFlags_NoMouse) != 0;
        previous_cursor_mode = glfwGetInputMode(window_handle, GLFW_CURSOR);
        ImGui::ClearActiveID();
        io.ClearEventsQueue();
        io.ClearInputKeys();
        io.ClearInputMouse();
        io.SetAppAcceptingEvents(false);
        io.ConfigFlags |= ImGuiConfigFlags_NoMouse;
        glfwSetInputMode(window_handle, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
        owns_game_mouse_capture = true;
    } else {
        glfwSetInputMode(window_handle, GLFW_CURSOR, previous_cursor_mode);
        io.ClearEventsQueue();
        io.ClearInputKeys();
        io.ClearInputMouse();
        io.SetAppAcceptingEvents(previous_accepting_events);
        if (!previous_no_mouse) io.ConfigFlags &= ~ImGuiConfigFlags_NoMouse;
        io.AddFocusEvent(glfwGetWindowAttrib(window_handle, GLFW_FOCUSED) == GLFW_TRUE);
        owns_game_mouse_capture = false;
    }
}

void editor_t::new_frame(context_t *ctx) {
    // Restoring a maximized Wayland/X11 window is asynchronous. Apply the
    // requested size only after the window manager has finished restoring it.
    if (pending_window_width > 0 && !glfwGetWindowAttrib(window_handle, GLFW_MAXIMIZED)) {
        glfwSetWindowSize(window_handle, pending_window_width, pending_window_height);
        pending_window_width = pending_window_height = 0;
    }
    if (owns_game_mouse_capture && (!glfwGetWindowAttrib(window_handle, GLFW_FOCUSED) || !game_view_open ||
                                    current_state != runtime || ctx->input_manager->was_key_pressed(KEY_ESCAPE)))
        set_game_mouse_capture(false);
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void editor_t::end_frame() {
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    GLFWwindow *backup_current_context = glfwGetCurrentContext();
    ImGui::UpdatePlatformWindows();
    ImGui::RenderPlatformWindowsDefault();
    glfwMakeContextCurrent(backup_current_context);
}

void editor_t::start(context_t *ctx) {
    for (std::shared_ptr<panel_base> panel : panels)
        panel->start(ctx);
}

void editor_t::build_default_layout(ImGuiID dockspace, const ImVec2 &size) {
    editor_view_open = game_view_open = true;
    if (auto *panel = get_panel<hierarchy_panel>()) panel->is_open = true;
    if (auto *panel = get_panel<inspector_panel>()) panel->is_open = true;
    if (auto *panel = get_panel<resource_browser_panel>()) panel->is_open = true;

    // Proportions from sandbox/imgui.ini, expressed as splits so they scale with the window.
    ImGui::DockBuilderRemoveNode(dockspace);
    ImGui::DockBuilderAddNode(dockspace, ImGuiDockNodeFlags_DockSpace | ImGuiDockNodeFlags_PassthruCentralNode);
    ImGui::DockBuilderSetNodeSize(dockspace, size);
    ImGuiID center = dockspace;
    const ImGuiID outline = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 205.f / 1920.f, nullptr, &center);
    const ImGuiID inspector = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 347.f / 1713.f, nullptr, &center);
    const ImGuiID assets = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 472.f / 990.f, nullptr, &center);
    const ImGuiID game = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 680.f / 1362.f, nullptr, &center);
    ImGui::DockBuilderDockWindow("Outline###Hierarchy", outline);
    ImGui::DockBuilderDockWindow("Inspector", inspector);
    ImGui::DockBuilderDockWindow("Assets###Resource Browser", assets);
    ImGui::DockBuilderDockWindow("Editor View", center);
    ImGui::DockBuilderDockWindow("Game View", game);
    ImGui::DockBuilderFinish(dockspace);
    ImGui::MarkIniSettingsDirty();
}

void editor_t::draw(context_t *ctx, float dt) {
    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            const bool editable = current_state == editor;
            if (ImGui::MenuItem("Save Scene", nullptr, false, editable)) {
                if (ctx->scene_manager->save_project_scene("scene.json", scene_message)) scene_message = "Scene saved.";
                show_scene_result = true;
            }
            if (ImGui::MenuItem("Reload Scene...", nullptr, false, editable)) confirm_scene_reload = true;
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Editor")) {
            if (ImGui::MenuItem("Default Layout")) apply_default_layout = true;
            ImGui::EndMenu();
        }
        if (ImGui::BeginMenu("Window")) {
            int window_width = 0, window_height = 0;
            glfwGetWindowSize(window_handle, &window_width, &window_height);
            const auto width_16_9 = static_cast<long long>(window_height) * 16 / 9;
            const bool can_resize = window_height > 0 && width_16_9 > 0 && width_16_9 <= window_width;
            if (ImGui::MenuItem("16:9", nullptr, false, can_resize) && width_16_9 < window_width) {
                if (glfwGetWindowAttrib(window_handle, GLFW_MAXIMIZED)) {
                    pending_window_width = static_cast<int>(width_16_9);
                    pending_window_height = window_height;
                    glfwRestoreWindow(window_handle);
                } else {
                    glfwSetWindowSize(window_handle, static_cast<int>(width_16_9), window_height);
                }
            }
            if (!can_resize && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("The window is too narrow to reach 16:9 without widening it.");
            ImGui::Separator();
            ImGui::MenuItem("Editor View", nullptr, &editor_view_open);
            ImGui::MenuItem("Game View", nullptr, &game_view_open);
            for (const auto &panel : panels)
                if (panel->show_in_window_menu())
                    ImGui::MenuItem(panel->name(), nullptr, &panel->is_open);
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }

    if (confirm_scene_reload) { ImGui::OpenPopup("Reload scene?"); confirm_scene_reload = false; }
    if (ImGui::BeginPopupModal("Reload scene?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("Reload scene.json and discard unsaved scene changes?");
        if (ImGui::Button("Reload")) {
            if (ctx->scene_manager->load_project_scene("scene.json", scene_message)) {
                if (auto *hierarchy = get_panel<hierarchy_panel>()) hierarchy->selected_entity = entt::null;
                ctx->scene_manager->invoke_all(ctx->scene_manager->systems.init, stage_t::editor, ctx);
                ctx->scene_manager->invoke_all(ctx->scene_manager->systems.scene_loaded, stage_t::editor, ctx);
                scene_message = "Scene loaded.";
            }
            ImGui::CloseCurrentPopup(); show_scene_result = true;
        }
        ImGui::SameLine(); if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (show_scene_result) { ImGui::OpenPopup("Scene result"); show_scene_result = false; }
    if (ImGui::BeginPopupModal("Scene result", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextWrapped("%s", scene_message.c_str());
        if (ImGui::Button("OK")) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGuiDockNodeFlags dockspace_flags = ImGuiDockNodeFlags_PassthruCentralNode;
    ImGuiViewport *viewport = ImGui::GetMainViewport();
    dockspace_id = ImGui::GetID("MyDockspace");

    if (apply_default_layout && viewport->WorkSize.x > 0.f && viewport->WorkSize.y > 0.f) {
        build_default_layout(dockspace_id, viewport->WorkSize);
        apply_default_layout = false;
    }
    ImGui::DockSpaceOverViewport(dockspace_id, viewport, dockspace_flags);

    editor_view_visible = false;
    game_view_visible = false;
    game_view_focused = false;
    if (game_view_open) {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        bool visible = ImGui::Begin("Game View", &game_view_open);
        game_view_focused = visible && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows);
        ImGui::PopStyleVar();
        ImVec2 size = ImGui::GetContentRegionAvail();
        if (visible && size.x >= 1.f && size.y >= 1.f) {
            const ImVec2 view_pos = ImGui::GetCursorScreenPos();
            const float button_size = ImGui::GetFrameHeight();
            const ImVec2 button_pos(view_pos.x + 6.f, view_pos.y + 6.f);
            const ImVec2 button_end(button_pos.x + button_size, button_pos.y + button_size);
            const auto scale = ImGui::GetIO().DisplayFramebufferScale;
            ctx->renderer->resize_game_view({std::max(1, (int)(size.x * scale.x)), std::max(1, (int)(size.y * scale.y))});
            game_view_visible = true;
            ImGui::Image((ImTextureID)(intptr_t)ctx->renderer->game_view_texture(), size, ImVec2(0, 1), ImVec2(1, 0));
            const bool over_button = ImGui::IsMouseHoveringRect(button_pos, button_end, false);
            if (current_state == runtime && !over_button && ImGui::IsItemClicked(ImGuiMouseButton_Left))
                set_game_mouse_capture(true);
            auto cameras = ctx->scene_manager->scene.view<camera_component, transform_component>();
            ImGui::PushClipRect(view_pos, ImVec2(view_pos.x + size.x, view_pos.y + size.y), true);
            if (cameras.begin() == cameras.end() || std::distance(cameras.begin(), cameras.end()) > 4) {
                ImGui::SetCursorScreenPos(ImVec2(button_end.x + 6.f, button_pos.y + (button_size - ImGui::GetTextLineHeight()) * .5f));
                ImGui::TextDisabled("%s", cameras.begin() == cameras.end() ? "No scene cameras" : "Showing the first four cameras");
            }
            ImGui::SetCursorScreenPos(button_pos);
            const bool playing = current_state == runtime;
            if (ImGui::InvisibleButton("##GamePlayStop", ImVec2(button_size, button_size)))
                current_state = playing ? editor : runtime;
            auto *draw = ImGui::GetWindowDrawList();
            const ImU32 background = ImGui::GetColorU32(playing ? ImGuiCol_ButtonActive : ImGui::IsItemHovered() ? ImGuiCol_ButtonHovered : ImGuiCol_Button);
            const ImU32 foreground = ImGui::GetColorU32(ImGuiCol_Text);
            draw->AddRectFilled(button_pos, button_end, background, ImGui::GetStyle().FrameRounding);
            const ImVec2 center(button_pos.x + button_size * .5f, button_pos.y + button_size * .5f);
            const float r = button_size * .22f;
            if (playing)
                draw->AddRectFilled(ImVec2(center.x - r, center.y - r), ImVec2(center.x + r, center.y + r), foreground);
            else
                draw->AddTriangleFilled(ImVec2(center.x - r * .7f, center.y - r), ImVec2(center.x + r, center.y), ImVec2(center.x - r * .7f, center.y + r), foreground);
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", playing ? "Stop (Escape releases the mouse)" : "Play");
            ImGui::PopClipRect();
        }
        ImGui::End();
    }
    if (!game_view_visible || current_state != runtime)
        set_game_mouse_capture(false);
    for (std::shared_ptr<panel_base> panel : panels)
        panel->draw(ctx, dt);
}

} // namespace dt
