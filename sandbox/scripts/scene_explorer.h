#pragma once
#include <entt/entt.hpp>
namespace dt { class context_t; }

// Sandbox-owned behavior, registered with Ducktape rather than built into the engine.
struct spin_component {
    float degrees_per_second = 57.29578f;
};

class scene_explorer {
  public:
    void register_components(dt::context_t *ctx);
    void setup(dt::context_t *ctx);
    void tick(dt::context_t *ctx, float dt);
    void inspector(dt::context_t *ctx, float dt, entt::entity entity);
    void component_menu(dt::context_t *ctx, float dt, entt::entity entity);
};
