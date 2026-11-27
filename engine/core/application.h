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

#include <iostream>

#include <fmt/core.h>
#include <utils/math.h>

#include "components/joint.h"
#include "components/model_renderer.h"
#include "components/sprite_renderer.h"
#include "core/context.h"
#include "core/input_manager.h"
#include "core/log.h"
#include "core/module.h"
#include "core/serialization.h"
#include "core/window.h"
#include "renderer/renderer.h"
#include "scene/scene_manager.h"

#ifdef DT_EDITOR
#include "editor.h"
#include "panels/hierarchy_panel.h"
#include "panels/inspector_panel.h"
#include "panels/resource_browser_panel.h"
#include "panels/world_view_panel.h"
#endif

#include <tracy/Tracy.hpp>

namespace dt {
class application_t {
  public:
    window_t window; // window must be the first constructed object
    renderer_t renderer;
    input_manager_t input_manager;
    scene_manager_t scene_manager;
    #ifdef DT_EDITOR
    editor_t editor;
    #endif

    tag_system_t tag_system;
    joint_system_t joint_system;
    camera_system_t camera_system;
    transform_system_t transform_system;
    sprite_renderer_system_t sprite_renderer_system;
    model_renderer_system_t model_renderer_system;
    first_person_controller_system_t first_person_controller_system;

    context_t context;

    application_t() : renderer(&window), input_manager(&window)
#ifdef DT_EDITOR
        , editor(window)
#endif
    {
        scene_manager.bind<&tag_system_t::inspector>(tag_system, scene_manager.systems.inspector, stage_t::both);

        scene_manager.bind<&transform_system_t::inspector>(transform_system, scene_manager.systems.inspector, stage_t::both);

        scene_manager.bind<&camera_system_t::init>(camera_system, scene_manager.systems.init, stage_t::both);
        scene_manager.bind<&camera_system_t::inspector>(camera_system, scene_manager.systems.inspector, stage_t::both);

        scene_manager.bind<&sprite_renderer_system_t::render>(sprite_renderer_system, scene_manager.systems.render, stage_t::both);
        scene_manager.bind<&sprite_renderer_system_t::inspector>(sprite_renderer_system, scene_manager.systems.inspector, stage_t::both);

        scene_manager.bind<&first_person_controller_system_t::init>(first_person_controller_system, scene_manager.systems.init, stage_t::runtime);
        scene_manager.bind<&first_person_controller_system_t::tick>(first_person_controller_system, scene_manager.systems.tick, stage_t::runtime);
        scene_manager.bind<&first_person_controller_system_t::inspector>(first_person_controller_system, scene_manager.systems.inspector, stage_t::both);

        scene_manager.bind<&joint_system_t::tick>(joint_system, scene_manager.systems.post_tick, stage_t::both);
        scene_manager.bind<&camera_system_t::tick>(camera_system, scene_manager.systems.post_tick, stage_t::both);
        scene_manager.bind<&joint_system_t::inspector>(joint_system, scene_manager.systems.inspector, stage_t::both);

        scene_manager.bind<&model_renderer_system_t::render>(model_renderer_system, scene_manager.systems.render, stage_t::both);
        scene_manager.bind<&model_renderer_system_t::inspector>(model_renderer_system, scene_manager.systems.inspector, stage_t::both);

        // editor
#ifdef DT_EDITOR
        editor.panels.push_back(std::make_shared<inspector_panel>());
        editor.panels.push_back(std::make_shared<hierarchy_panel>());
        editor.panels.push_back(std::make_shared<world_view_panel>());
        editor.panels.push_back(std::make_shared<resource_browser_panel>());
#endif

#ifdef DT_EDITOR
        context = {&window, &scene_manager, &renderer, &input_manager, &editor};
#else
        context = {&window, &scene_manager, &renderer, &input_manager, nullptr};
#endif
        glfwSetWindowUserPointer(window.handle, reinterpret_cast<void *>(&context));
    }

    void run() {
#ifdef DT_EDITOR
        scene_manager.invoke_all(scene_manager.systems.init, stage_t::editor, &context);
        editor.start(&context);
#else
        scene_manager.invoke_all(scene_manager.systems.init, stage_t::runtime, &context);
        if (context.capture_mouse_on_runtime_start)
            glfwSetInputMode(window.handle, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
#endif

#ifdef DT_EDITOR
        auto previous_state = editor.current_state;
#endif
        float last_time = static_cast<float>(glfwGetTime());
        while (!glfwWindowShouldClose(window.handle)) {
            glfwPollEvents();

            if (glfwWindowShouldClose(window.handle))
                break;

            float delta_time = glfwGetTime() - last_time;
            last_time = glfwGetTime();

            input_manager.process_input();

#ifdef DT_EDITOR
            editor.new_frame(&context);
            editor.draw(&context, delta_time);
            if (editor.current_state != previous_state) {
                if (editor.current_state == editor_t::runtime) {
                    std::string play_error;
                    if (scene_manager.begin_play(play_error)) {
                        scene_manager.invoke_all(scene_manager.systems.scene_loaded, stage_t::runtime, &context);
                        scene_manager.invoke_all(scene_manager.systems.init, stage_t::runtime, &context);
                        editor.set_game_mouse_capture(true);
                    } else {
                        editor.current_state = editor_t::editor;
                        editor.show_scene_message(play_error);
                    }
                } else {
                    scene_manager.invoke_all(scene_manager.systems.shutdown, stage_t::runtime, &context);
                    editor.set_game_mouse_capture(false);
                    scene_manager.end_play();
                    scene_manager.invoke_all(scene_manager.systems.init, stage_t::editor, &context);
                    scene_manager.invoke_all(scene_manager.systems.scene_loaded, stage_t::editor, &context);
                }
                previous_state = editor.current_state;
            }
#endif

#ifdef DT_EDITOR
            if (editor.current_state == editor_t::state::runtime)
                scene_manager.invoke_all(scene_manager.systems.tick, stage_t::runtime, &context, delta_time);
            else if (editor.current_state == editor_t::state::editor)
                scene_manager.invoke_all(scene_manager.systems.tick, stage_t::editor, &context, delta_time);
#else
            scene_manager.invoke_all(scene_manager.systems.tick, stage_t::runtime, &context, delta_time);
#endif

#ifdef DT_EDITOR
            const auto frame_stage = editor.current_state == editor_t::runtime ? stage_t::runtime : stage_t::editor;
#else
            const auto frame_stage = stage_t::runtime;
#endif
            scene_manager.invoke_all(scene_manager.systems.post_tick, frame_stage, &context, delta_time);
            renderer.render(context, delta_time);

#ifdef DT_EDITOR
            editor.end_frame();
#endif
            input_manager.clear_tick_state();

            glfwSwapBuffers(window.handle);

            FrameMark;
        }
#ifdef DT_EDITOR
        if (editor.current_state == editor_t::runtime)
#endif
            scene_manager.invoke_all(scene_manager.systems.shutdown, stage_t::runtime, &context);
    }

    ~application_t() {
        scene_manager.scene.clear();
        asset<model_t>::cleanup();
        mesh_t::cleanup_quad();
        asset<material_t>::cleanup();
        asset<shader_t>::cleanup();
        asset<texture_t>::cleanup();
    }
};
} // namespace dt
