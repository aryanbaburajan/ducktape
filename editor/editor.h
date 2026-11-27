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

#include "panels/panel_base.h"
#include <filesystem>
#include <functional>
#include <unordered_map>

struct GLFWwindow;

namespace dt {
class context_t;
class window_t;

class editor_t {
  public:
    std::vector<std::shared_ptr<panel_base>> panels;
    bool editor_view_open = true;
    bool editor_view_visible = false;
    bool game_view_open = true;
    bool game_view_visible = false;
    bool game_view_focused = false;

    enum state {
        runtime,
        editor
    } current_state = state::editor;

    editor_t(const window_t &window);
    ~editor_t();

    template <typename T>
    T *get_panel() {
        for (auto &p : panels) {
            if (auto ptr = dynamic_cast<T *>(p.get())) {
                return ptr;
            }
        }
        return nullptr;
    }

    void new_frame(context_t *ctx);
    void end_frame();
    void set_game_mouse_capture(bool capture);
    bool game_mouse_captured() const { return owns_game_mouse_capture; }

    void show_scene_message(const std::string &message) { scene_message = message; show_scene_result = true; }
    void start(context_t *ctx);
    void draw(context_t *ctx, float dt);

    // Extensions are case-insensitive; handlers receive an absolute path and report errors.
    using asset_open_handler = std::function<bool(const std::filesystem::path &, std::string &)>;
    void register_asset_open_handler(std::string extension, asset_open_handler handler);
    bool open_asset(const std::filesystem::path &path, std::string &error);
    std::string poll_asset_open_errors();


  private:
    std::string scene_message;
    bool confirm_scene_reload = false;
    bool show_scene_result = false;
    bool apply_default_layout = false;
    int pending_window_width = 0, pending_window_height = 0;
    void build_default_layout(ImGuiID dockspace, const ImVec2 &size);
    ImGuiID dockspace_id;
    GLFWwindow *window_handle = nullptr;
    bool owns_game_mouse_capture = false;
    bool previous_accepting_events = true;
    bool previous_no_mouse = false;
    int previous_cursor_mode = 0;
    std::unordered_map<std::string, asset_open_handler> asset_open_handlers;
    struct pending_asset_open { int process_id; std::filesystem::path path; };
    std::vector<pending_asset_open> pending_asset_opens;
};
} // namespace dt
