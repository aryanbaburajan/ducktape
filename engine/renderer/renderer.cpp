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

#include <tracy/Tracy.hpp>
#ifdef DT_EDITOR
#include "editor.h"
#endif

#include "components/tag.h"
#include "core/log.h"
#include "renderer/renderer.h"
#include "renderer/camera_layout.h"
#include "scene/scene_manager.h"

GLenum glCheckError_(const char *file, int line) {
    GLenum error_code;
    while ((error_code = glGetError()) != GL_NO_ERROR) {
        std::string error;
        switch (error_code) {
        case GL_INVALID_ENUM:
            error = "[INVALID_ENUM]";
            break;
        case GL_INVALID_VALUE:
            error = "[INVALID_VALUE]";
            break;
        case GL_INVALID_OPERATION:
            error = "[INVALID_OPERATION]";
            break;
        case GL_OUT_OF_MEMORY:
            error = "[OUT_OF_MEMORY]";
            break;
        case GL_INVALID_FRAMEBUFFER_OPERATION:
            error = "[INVALID_FRAMEBUFFER_OPERATION]";
            break;
        }
        std::cout << "" << error << " [" << file << "] [" << line << "]\n";
    }
    return error_code;
}

namespace dt {
renderer_t::renderer_t(window_t *window) : window(window) {
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        ERROR("failed to initialize glad.");
        return;
    }
    LOG("initialized glad.");

    int flags;
    glGetIntegerv(GL_CONTEXT_FLAGS, &flags);
    if (flags & GL_CONTEXT_FLAG_DEBUG_BIT) {
        glEnable(GL_DEBUG_OUTPUT);
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
        glDebugMessageCallback(gl_debug_output, nullptr);
        glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DONT_CARE, 0, nullptr, GL_TRUE);
    }

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    unsigned char white[] = {255, 255, 255, 255};
    glGenTextures(1, &fallback_diffuse);
    glBindTexture(GL_TEXTURE_2D, fallback_diffuse);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    update_viewport();
}

renderer_t::~renderer_t() {
    if (fallback_diffuse) glDeleteTextures(1, &fallback_diffuse);
    if (game_depth) glDeleteRenderbuffers(1, &game_depth);
    if (game_color) glDeleteTextures(1, &game_color);
    if (game_framebuffer) glDeleteFramebuffers(1, &game_framebuffer);
    if (editor_depth) glDeleteRenderbuffers(1, &editor_depth);
    if (editor_color) glDeleteTextures(1, &editor_color);
    if (editor_framebuffer) glDeleteFramebuffers(1, &editor_framebuffer);
}

void renderer_t::resize_game_view(glm::ivec2 size) {
    if (size.x <= 0 || size.y <= 0 || size == game_size) return;
    game_size = size;
    if (!game_framebuffer) {
        glGenFramebuffers(1, &game_framebuffer);
        glGenTextures(1, &game_color);
        glGenRenderbuffers(1, &game_depth);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, game_framebuffer);
    glBindTexture(GL_TEXTURE_2D, game_color);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, size.x, size.y, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, game_color, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, game_depth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, size.x, size.y);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, game_depth);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        ERROR("game view framebuffer is incomplete");
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
}

void renderer_t::resize_editor_view(glm::ivec2 size) {
    if (size.x <= 0 || size.y <= 0 || size == editor_size) return;
    editor_size = size;
    if (!editor_framebuffer) {
        glGenFramebuffers(1, &editor_framebuffer);
        glGenTextures(1, &editor_color);
        glGenRenderbuffers(1, &editor_depth);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, editor_framebuffer);
    glBindTexture(GL_TEXTURE_2D, editor_color);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, size.x, size.y, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, editor_color, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, editor_depth);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, size.x, size.y);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, editor_depth);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        ERROR("editor view framebuffer is incomplete");
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
}

void renderer_t::update_shader_uniforms(shader_t &shader, const camera_component *active_camera) {
    shader.use();
    shader.set_mat4("projection", active_camera->projection);
    shader.set_mat4("view", active_camera->view);
    shader.set_vec3("viewPos", active_camera->shared_transform->position);
}

void renderer_t::render_cameras(context_t &ctx, float dt, glm::ivec2 size, stage_t stage) {
    auto view = ctx.scene_manager->scene.view<camera_component, transform_component>();
    std::vector<entt::entity> cameras(view.begin(), view.end());
    std::sort(cameras.begin(), cameras.end(), [](entt::entity a, entt::entity b) { return entt::to_integral(a) < entt::to_integral(b); });
    const int count = std::min(4, static_cast<int>(cameras.size()));
    const GLboolean scissor_enabled = glIsEnabled(GL_SCISSOR_TEST);
    GLint old_scissor[4], old_viewport[4];
    glGetIntegerv(GL_SCISSOR_BOX, old_scissor);
    glGetIntegerv(GL_VIEWPORT, old_viewport);
    glEnable(GL_SCISSOR_TEST);
    for (int i = 0; i < count; ++i) {
        const auto viewport = camera_viewport(size, count, i);
        if (viewport.z <= 0 || viewport.w <= 0) continue;
        auto &camera = view.get<camera_component>(cameras[i]);
        camera.shared_transform = &view.get<transform_component>(cameras[i]);
        const auto old_projection = camera.projection, old_view = camera.view;
        camera.update_projection_view_matrix({viewport.z, viewport.w});
        glViewport(viewport.x, viewport.y, viewport.z, viewport.w);
        glScissor(viewport.x, viewport.y, viewport.z, viewport.w);
        glClearColor(camera.background_color.r, camera.background_color.g, camera.background_color.b, camera.background_color.a);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        skyboxes.draw(camera);
        ctx.scene_manager->invoke_all(ctx.scene_manager->systems.render, stage, &ctx, dt, &camera);
        camera.projection = old_projection; camera.view = old_view;
    }
    glScissor(old_scissor[0], old_scissor[1], old_scissor[2], old_scissor[3]);
    if (!scissor_enabled) glDisable(GL_SCISSOR_TEST);
    glViewport(old_viewport[0], old_viewport[1], old_viewport[2], old_viewport[3]);
}

void renderer_t::render(context_t &ctx, float dt) {
    ZoneScoped;

#ifdef DT_EDITOR
    if (ctx.editor) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        update_viewport();
        const ImVec4 &background = ImGui::GetStyle().Colors[ImGuiCol_WindowBg];
        glClearColor(background.x, background.y, background.z, background.w);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        if (ctx.editor_camera && ctx.editor->editor_view_visible && editor_framebuffer) {
            auto &camera = *ctx.editor_camera;
            glBindFramebuffer(GL_FRAMEBUFFER, editor_framebuffer);
            update_viewport(editor_size);
            glClearColor(camera.background_color.r, camera.background_color.g, camera.background_color.b, camera.background_color.a);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            if (camera.skybox_enabled) {
                skyboxes.draw(camera);
            } else {
                // Preview the first configured scene sky using the editor camera's orientation.
                auto scene_cameras = ctx.scene_manager->scene.view<camera_component>();
                camera_component *source = nullptr;
                entt::entity first = entt::null;
                for (auto entity : scene_cameras) {
                    auto &candidate = scene_cameras.get<camera_component>(entity);
                    if (candidate.skybox_enabled && (first == entt::null || entt::to_integral(entity) < entt::to_integral(first))) {
                        first = entity;
                        source = &candidate;
                    }
                }
                if (source) {
                    camera_component preview;
                    preview.skybox_enabled = true;
                    preview.skybox_faces = source->skybox_faces;
                    preview.projection = camera.projection;
                    preview.view = camera.view;
                    preview.is_orthographic = camera.is_orthographic;
                    skyboxes.draw(preview);
                    source->skybox_error = preview.skybox_error;
                }
            }
            ctx.scene_manager->invoke_all(ctx.scene_manager->systems.render, stage_t::editor, &ctx, dt, &camera);
        }
        if (ctx.editor->game_view_visible && game_framebuffer) {
            glBindFramebuffer(GL_FRAMEBUFFER, game_framebuffer);
            update_viewport(game_size);
            const GLboolean scissor_enabled = glIsEnabled(GL_SCISSOR_TEST);
            GLint previous_scissor[4];
            glGetIntegerv(GL_SCISSOR_BOX, previous_scissor);
            glDisable(GL_SCISSOR_TEST);
            glClearColor(background.x, background.y, background.z, 1.f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            render_cameras(ctx, dt, game_size, ctx.editor->current_state == editor_t::runtime ? stage_t::runtime : stage_t::editor);
            glScissor(previous_scissor[0], previous_scissor[1], previous_scissor[2], previous_scissor[3]);
            if (scissor_enabled) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        update_viewport();
        return;
    }
#endif
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    update_viewport();
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    render_cameras(ctx, dt, window->size, stage_t::runtime);
}

void renderer_t::draw(const glm::mat4 &model, const mesh_t &draw_mesh, material_t &material) {
    std::shared_ptr<shader_t> active_shader = material.shader_asset.get();
    if (!active_shader) return;

    const auto color = material.uniforms.find("color");
    active_shader->set_vec3("material.color", color != material.uniforms.end() ? std::get<glm::vec3>(color->second) : glm::vec3(1.f));
    const auto opacity = material.uniforms.find("opacity");
    active_shader->set_float("material.opacity", opacity != material.uniforms.end() ? std::get<float>(opacity->second) : 1.f);
    if (material.uniforms.find("shininess") != material.uniforms.end())
        active_shader->set_float("material.shininess", std::get<float>(material.uniforms.at("shininess")));
    active_shader->set_mat4("model", model);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, material.diffuse_texture ? material.diffuse_texture->id : fallback_diffuse);
    active_shader->set_int("material.diffuse", 0);
    int current_texture_index = 1;

    for (auto &texture_asset : material.texture_assets) {
        glActiveTexture(GL_TEXTURE0 + current_texture_index);
        if (!texture_asset.second.has()) continue;
        glBindTexture(GL_TEXTURE_2D, texture_asset.second->id);
        active_shader->set_int("material." + texture_asset.first, current_texture_index);
        current_texture_index++;
    }

    glBindVertexArray(draw_mesh.vao);
    glDrawElements(GL_TRIANGLES, static_cast<unsigned int>(draw_mesh.indices.size()), GL_UNSIGNED_INT, 0);

    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0);
}

void renderer_t::update_viewport() {
    update_viewport(window->size);
}

void renderer_t::update_viewport(glm::ivec2 viewport_size) {
    glViewport(0, 0, viewport_size.x, viewport_size.y);
}

bool renderer_t::get_free_directional_light_spot(unsigned int *spot) {
    for (int i = 0; i < MAX_LIGHT_NO; i++) {
        if (occupied_directional_lights[i] == false) {
            occupied_directional_lights[i] = true;
            *spot = i;
            return true;
        }
    }
    return false;
}

void renderer_t::unoccupy_directional_light_spot(unsigned int spot) {
    occupied_directional_lights[spot] = false;
}

bool renderer_t::get_free_point_light_spot(unsigned int *spot) {
    for (int i = 0; i < MAX_LIGHT_NO; i++) {
        if (occupied_point_lights[i] == false) {
            occupied_point_lights[i] = true;
            *spot = i;
            return true;
        }
    }
    return false;
}

void renderer_t::unoccupy_point_light_spot(unsigned int spot) {
    occupied_point_lights[spot] = false;
}

void APIENTRY renderer_t::gl_debug_output(GLenum source_enum, GLenum type_enum, GLuint id, GLenum severity_enum, GLsizei length, const GLchar *message, const void *userParam) {
    // UNUSED(length);
    // UNUSED(user_param);

    // if (id == 131169 || id == 131185 || id == 131218 || id == 131204) return;
    if (message[22] == 'G' || message[22] == 'D')
        return;

    std::string severity;
    std::string source;
    std::string type;

    switch (severity_enum) {
    case GL_DEBUG_SEVERITY_HIGH:
        severity = "FATAL";
        break;
    case GL_DEBUG_SEVERITY_MEDIUM:
        severity = "WARN";
        break;
    case GL_DEBUG_SEVERITY_LOW:
        severity = "WARN";
        break;
    case GL_DEBUG_SEVERITY_NOTIFICATION:
        severity = "NOTE";
        break;
    }

    switch (source_enum) {
    case GL_DEBUG_SOURCE_API:
        source = "API";
        break;
    case GL_DEBUG_SOURCE_WINDOW_SYSTEM:
        source = "Window System";
        break;
    case GL_DEBUG_SOURCE_SHADER_COMPILER:
        source = "Shader Compiler";
        break;
    case GL_DEBUG_SOURCE_THIRD_PARTY:
        source = "Third Party";
        break;
    case GL_DEBUG_SOURCE_APPLICATION:
        source = "Application";
        break;
    case GL_DEBUG_SOURCE_OTHER:
        source = "Other";
        break;
    }

    switch (type_enum) {
    case GL_DEBUG_TYPE_ERROR:
        type = "Error";
        break;
    case GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR:
        type = "Deprecated Behaviour";
        break;
    case GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR:
        type = "Undefined Behaviour";
        break;
    case GL_DEBUG_TYPE_PORTABILITY:
        type = "Portability";
        break;
    case GL_DEBUG_TYPE_PERFORMANCE:
        type = "Performance";
        break;
    case GL_DEBUG_TYPE_MARKER:
        type = "Marker";
        break;
    case GL_DEBUG_TYPE_PUSH_GROUP:
        type = "Push Group";
        break;
    case GL_DEBUG_TYPE_POP_GROUP:
        type = "Pop Group";
        break;
    case GL_DEBUG_TYPE_OTHER:
        type = "Other";
        break;
    }

    std::string error = fmt::format("[{}] [id:{}] [{}] [{}]\n{}", severity, id, source, type, message);
    std::cout << error << std::endl;
}
} // namespace dt
