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

#include "components/first_person_controller.h"
#include "components/model_renderer.h"
#include "components/tag.h"
#include "core/application.h"
#include "core/native_script.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include "../sandbox/scripts/scene_explorer.h"
#include <filesystem>

using namespace dt;

int main(int argc, char **argv) {
    std::filesystem::path default_project;
    try {
        default_project = platform::user_data_directory() / "ducktape" / "sandbox";
        if (argc <= 1) {
            const auto bundled = platform::executable_directory() / "sandbox";
            const auto marker = default_project / ".ducktape-initialized";
            if (!std::filesystem::exists(marker)) {
                if (!std::filesystem::is_directory(bundled / "assets"))
                    throw std::runtime_error("Bundled sandbox assets are missing: " + bundled.string());
                std::filesystem::create_directories(default_project);
                std::filesystem::copy(bundled, default_project,
                    std::filesystem::copy_options::recursive | std::filesystem::copy_options::skip_existing);
                std::ofstream initialized(marker);
                if (!(initialized << "Ducktape sandbox\n") || !initialized.flush())
                    throw std::runtime_error("Cannot initialize sandbox in " + default_project.string());
            }
        }
    } catch (const std::exception &e) {
        std::cerr << "Cannot initialize project: " << e.what() << '\n';
        return 1;
    }
    const std::filesystem::path project_dir = argc > 1 ? argv[1] : default_project;
    std::error_code error;
    std::filesystem::current_path(project_dir, error);
    if (error || !std::filesystem::is_directory("assets")) {
        std::cerr << "Project directory must contain an assets directory: " << project_dir << '\n';
        return 1;
    }
    std::unique_ptr<native_script> script;
    try {
        if (std::filesystem::exists("project.json")) {
            std::ifstream config("project.json");
            nlohmann::json project; config >> project;
            if (project.contains("native_library")) {
                const auto library = project.at("native_library").get<std::string>();
                if (library.empty()) throw std::runtime_error("native_library must not be empty");
                script = std::make_unique<native_script>(std::filesystem::absolute(library));
            }
        }
    } catch (const std::exception &e) { std::cerr << "Project configuration error: " << e.what() << '\n'; return 1; }
    application_t app;
    auto &scene = app.scene_manager.scene;
    scene_explorer demo;
    const bool sandbox_project = std::filesystem::equivalent(std::filesystem::current_path(), default_project, error) && !error;
    if (sandbox_project) demo.register_components(&app.context);
    if (script) script->register_components(&app.context);
    if (std::filesystem::exists("scene.json")) {
        std::string scene_error;
        if (!app.scene_manager.load_project_scene("scene.json", scene_error)) {
            std::cerr << scene_error << '\n';
            return 1;
        }
    } else if (sandbox_project) {
        app.context.capture_mouse_on_runtime_start = true;
        demo.setup(&app.context);
    } else {
        auto camera = scene.create();
        scene.emplace<tag_component>(camera).name = "Camera";
        scene.emplace<camera_component>(camera);
        scene.emplace<transform_component>(camera).position = {0.f, 0.f, -3.f};
        auto &controller = scene.emplace<first_person_controller_component>(camera);
        controller.body_entity = controller.head_entity = camera;
    }

    if (sandbox_project)
        app.scene_manager.bind<&scene_explorer::tick>(demo, app.scene_manager.systems.tick, stage_t::runtime);
    if (script) {
        auto &manager = app.scene_manager;
        manager.bind<&native_script::init>(*script, manager.systems.init, stage_t::runtime);
        manager.bind<&native_script::tick>(*script, manager.systems.tick, stage_t::runtime);
        manager.bind<&native_script::shutdown>(*script, manager.systems.shutdown, stage_t::runtime);
        manager.bind<&native_script::scene_loaded>(*script, manager.systems.scene_loaded, stage_t::both);
        script->scene_loaded(&app.context);
    }
    app.run();
    return 0;
}
