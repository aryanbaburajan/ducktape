#pragma once
#include "core/module.h"
#include "core/context.h"
#include <stdexcept>

// Export one or more of these symbols from a native project library. Callbacks
// run on the engine thread; the library must use the same C++ ABI as Ducktape.
#ifdef _WIN32
#define DT_SCRIPT_EXPORT extern "C" __declspec(dllexport)
#else
#define DT_SCRIPT_EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace dt {
class native_script {
  public:
    explicit native_script(const std::filesystem::path &path) : library(path) {
        if (!library.valid()) throw std::runtime_error("Cannot load native script " + path.string() + ": " + library.error());
        register_callback = library.get_symbol_address<init_fn>("ducktape_script_register");
        scene_loaded_callback = library.get_symbol_address<init_fn>("ducktape_script_scene_loaded");
        init_callback = library.get_symbol_address<init_fn>("ducktape_script_init");
        tick_callback = library.get_symbol_address<tick_fn>("ducktape_script_tick");
        shutdown_callback = library.get_symbol_address<init_fn>("ducktape_script_shutdown");
        if (!register_callback && !scene_loaded_callback && !init_callback && !tick_callback && !shutdown_callback)
            throw std::runtime_error("Native script exports no Ducktape callbacks: " + path.string());
    }
    void register_components(context_t *ctx) { if (register_callback) register_callback(ctx); }
    void scene_loaded(context_t *ctx) { if (scene_loaded_callback) scene_loaded_callback(ctx); }
    void init(context_t *ctx) { if (init_callback) init_callback(ctx); }
    void tick(context_t *ctx, float dt) { if (tick_callback) tick_callback(ctx, dt); }
    void shutdown(context_t *ctx) { if (shutdown_callback) shutdown_callback(ctx); }
  private:
    using init_fn = void (*)(context_t *);
    using tick_fn = void (*)(context_t *, float);
    module library;
    init_fn register_callback = nullptr, scene_loaded_callback = nullptr, init_callback = nullptr, shutdown_callback = nullptr;
    tick_fn tick_callback = nullptr;
};
}
