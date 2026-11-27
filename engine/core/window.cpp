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

#include <fmt/format.h>

#include "core/context.h"
#include "core/log.h"
#include "core/window.h"
#include "renderer/renderer.h"
#include "core/platform.h"
#include "utils/stb_image.h"
#ifdef __linux__
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#endif

namespace dt {
#ifdef __linux__
namespace {
// GNOME's GTK3 libdecor plugin doesn't automatically follow the newer
// color-scheme preference. GTK is optional and loaded only on Wayland.
void apply_wayland_dark_preference() {
    const char *session = std::getenv("XDG_SESSION_TYPE");
    if (!session || std::strcmp(session, "wayland") != 0 || std::getenv("GTK_THEME")) return;
    static void *gtk = dlopen("libgtk-3.so.0", RTLD_LAZY | RTLD_LOCAL);
    if (!gtk) return;
    auto sym = [&](const char *name) { return dlsym(gtk, name); };
    auto gtk_init = reinterpret_cast<int (*)(int *, char ***)>(sym("gtk_init_check"));
    auto get_gtk_settings = reinterpret_cast<void *(*)()>(sym("gtk_settings_get_default"));
    auto get_source = reinterpret_cast<void *(*)()>(sym("g_settings_schema_source_get_default"));
    auto lookup = reinterpret_cast<void *(*)(void *, const char *, int)>(sym("g_settings_schema_source_lookup"));
    auto has_key = reinterpret_cast<int (*)(void *, const char *)>(sym("g_settings_schema_has_key"));
    auto new_settings = reinterpret_cast<void *(*)(void *, void *, const char *)>(sym("g_settings_new_full"));
    auto get_string = reinterpret_cast<char *(*)(void *, const char *)>(sym("g_settings_get_string"));
    auto set_property = reinterpret_cast<void (*)(void *, const char *, ...)>(sym("g_object_set"));
    auto unref = reinterpret_cast<void (*)(void *)>(sym("g_object_unref"));
    auto unref_schema = reinterpret_cast<void (*)(void *)>(sym("g_settings_schema_unref"));
    auto free_string = reinterpret_cast<void (*)(void *)>(sym("g_free"));
    if (!gtk_init || !get_gtk_settings || !get_source || !lookup || !has_key || !new_settings ||
        !get_string || !set_property || !unref || !unref_schema || !free_string || !gtk_init(nullptr, nullptr)) return;
    auto *source = get_source();
    auto *schema = source ? lookup(source, "org.gnome.desktop.interface", 1) : nullptr;
    if (!schema) return;
    if (has_key(schema, "color-scheme")) {
        auto *settings = new_settings(schema, nullptr, nullptr);
        if (settings) {
            char *scheme = get_string(settings, "color-scheme");
            if (scheme && std::strcmp(scheme, "prefer-dark") == 0) {
                if (auto *gtk_settings = get_gtk_settings())
                    set_property(gtk_settings, "gtk-application-prefer-dark-theme", 1, nullptr);
            }
            free_string(scheme);
            unref(settings);
        }
    }
    unref_schema(schema);
}
}
#endif
window_t::window_t() {
    if (!glfwInit()) throw std::runtime_error("Failed to initialize GLFW");
#ifdef __linux__
    apply_wayland_dark_preference();
#endif

    glfwSetErrorCallback((GLFWerrorfun)error_callback);

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 4);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, true);
#ifdef __linux__
    // Match the desktop entry so compositors can identify the application.
    glfwWindowHintString(GLFW_WAYLAND_APP_ID, "ducktape");
    glfwWindowHintString(GLFW_X11_CLASS_NAME, "Ducktape");
    glfwWindowHintString(GLFW_X11_INSTANCE_NAME, "ducktape");
#endif

#ifdef __APPLE_
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, true);
#endif

    handle = glfwCreateWindow(1280, 720, "Ducktape", nullptr, nullptr);
    if (handle == nullptr) {
        ERROR("failed to create glfw window");
        glfwTerminate();
        throw std::runtime_error("Failed to create GLFW window");
    }

#ifdef __linux__
    // Wayland gets its icon from the desktop entry; X11 uses the window icon.
    if (glfwGetPlatform() != GLFW_PLATFORM_WAYLAND) {
        const auto icon_path = platform::executable_directory() / "engine-assets/icons/app.png";
        int width = 0, height = 0, channels = 0;
        stbi_set_flip_vertically_on_load(false);
        auto *pixels = stbi_load(icon_path.string().c_str(), &width, &height, &channels, 4);
        stbi_set_flip_vertically_on_load(true);
        if (pixels) {
            GLFWimage icon{width, height, pixels};
            glfwSetWindowIcon(handle, 1, &icon);
            stbi_image_free(pixels);
        }
    }
#endif
    glfwMakeContextCurrent(handle);
    glfwSwapInterval(1);
    glfwSetFramebufferSizeCallback(handle, framebuffer_size_callback);

    LOG("created glfw window");
}

window_t::~window_t() {
    if (handle) glfwDestroyWindow(handle);
    glfwTerminate();
}

void window_t::error_callback(int code, const char *description) {
    ERROR("[glfw] [{}] {}", code, description);
}

void window_t::framebuffer_size_callback(GLFWwindow *glfwWindow, int width, int height) {
    context_t *context = reinterpret_cast<context_t *>(glfwGetWindowUserPointer(glfwWindow));
    if (!context) return;
    context->renderer->update_viewport(glm::ivec2(width, height));
    context->window->size = {width, height};
}
} // namespace dt