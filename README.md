# Ducktape
A high-performance 3D game engine developed from scratch in C++ with focus on real-time rendering and extensible architecture.

![Screenshot](./branding/editor-screenshot.png)

### [Video Demo](https://www.youtube.com/watch?v=TGBrZrPsNwQ)

### Core Features:

- Real-time OpenGL renderer with 3D model loading using Assimp
- C++ DLL loading for native scripting and modular development
- Integrated ImGui-based editor for real-time debugging and content creation
- Cross-platform compatibility with CMake build system
- Entity Component System architecture using EnTT
- Asset pipeline supporting common 3D formats and load caching using Assimp

### Development Status:
Active development since 2021. The engine has been presented at KochiFOSS 2022 and continues to evolve with new rendering features and tooling improvements.

### Build Requirements:
- C++17 compliant compiler
- OpenGL 4.4+ compatible graphics drivers
- CMake 3.16+

### Linux build

Initialize dependencies with `git submodule update --init --recursive`, then install a C++ compiler, CMake, and the packages listed in `install-deps-debian.sh`. With CMake 3.20 or newer, configure and build using:

```sh
cmake --preset debug
cmake --build --preset debug -j
./build/debug/bin/DucktapeRuntime
```

Use the `release` preset for an optimized build. The executable defaults to an editable sandbox in the user data directory (`$XDG_DATA_HOME/ducktape/sandbox`, or `~/.local/share/ducktape/sandbox` on Linux; `%LOCALAPPDATA%/ducktape/sandbox` on Windows), independent of the working directory; pass a project directory containing `assets/` as its first argument to use another project. On first launch the bundled sandbox is copied there without overwriting existing files; deleting a build directory will not delete the project. Existing build-local sandbox data is copied on that first launch. Sandbox script source is in `sandbox/scripts/`. Each build directory has its own `bin/` output. With CMake 3.16–3.19, use `cmake -S . -B build/debug -DCMAKE_BUILD_TYPE=Debug` and `cmake --build build/debug` instead. Use `-DDT_EDITOR=OFF` when configuring for a runtime without the editor. Set `-DDT_BUILD_PROFILER=ON` to build the Tracy profiler; this additionally requires TBB and downloads profiler dependencies.

The project uses the official Dear ImGui docking commit `5c7c293a66d7a659d4e6a1abdf18291ce004c07e`, exported into the build directory. Git and that commit in the local ImGui object database are required. The previous local fork, including its commits and uncommitted changes, is preserved in `imgui-fork-changes.local.patch` and the existing `lib/imgui` submodule checkout for recovery. Official ImGui does not include the fork's custom styling and compact component-header arrows.

### Project scenes

A project directory may contain `scene.json` beside `assets/`. If present, the runtime loads its `entities` array; without it, it starts with an empty camera. For example:

```json
{"entities": [
  {"name": "Camera", "position": [0, 2, -5], "camera": {"controller": true, "can_fly": true}},
  {"name": "Model", "model": "models/example.glb", "position": [0, 0, 2], "rotation": [0, 45, 0], "scale": [1, 1, 1]}
]}
```

Transforms use degrees for rotation. Models are relative to the project `assets/` directory. A camera can also specify `field_of_view` and `skybox_faces` (six asset-relative paths in +X, -X, +Y, -Y, +Z, -Z order). Engine shaders and editor fonts are packaged in `engine-assets/` next to the executable, independently of the project. Copy that folder, the runtime libraries and the default `sandbox/` folder alongside the executable when moving a build; it seeds the user project on first launch. Play uses a copy of the editor scene and restores it on Stop; applications with custom components must register copyable components for Play. Serializable components can use `scene_manager.register_serializable_component<T>()`, which also registers them for Play.

The editor's **File → Save Scene** writes `scene.json`; **File → Reload Scene** replaces the current scene after confirmation. Built-in transforms, cameras, controllers, joints, models, and sprites are saved, including entity references. Scene files are versioned. Registered custom components are saved alongside built-in components; saving reports an error for unregistered component types rather than dropping them.

### Native scripts

Native scripting loads an optional C++ shared library named by the project-root `project.json`, for example `{"native_library": "build/MyGame.so"}` (`.dll` on Windows). The path is relative to the project directory. Build the library against the same Ducktape build, compiler and C++ ABI; it executes native code with the process's permissions. A library exports any of these C-linkage callbacks using `DT_SCRIPT_EXPORT` from `core/native_script.h`:

- `void ducktape_script_register(dt::context_t *)`: called once before the initial scene is loaded; register custom component codecs and Play copies here.
- `void ducktape_script_scene_loaded(dt::context_t *)`: called after the initial scene, each editor reload, and each Play/Stop scene transition; discard cached pointers and rebind here.
- `void ducktape_script_init(dt::context_t *)`: called when Play begins or the standalone runtime starts.
- `void ducktape_script_tick(dt::context_t *, float delta_seconds)`: called each runtime frame.
- `void ducktape_script_shutdown(dt::context_t *)`: called when Play stops or the running application exits.

See `examples/native_script.cpp` for a working example. Enable `-DDT_BUILD_EXAMPLES=ON` to build it; point `native_library` at the resulting library to rotate an entity named `Scripted object`. Scripts are project-wide callbacks; per-entity script binding is not yet implemented.

The sandbox’s Spin component demonstrates custom component registration, serialization, an inspector, and a runtime system in `sandbox/scripts/scene_explorer.cpp`.

The editor uses a built-in default layout when a project has no `imgui.ini`. Use **Editor → Default Layout** to restore it; existing layouts are loaded normally.

### Scene explorer

The default sandbox is a small scene with a free-fly camera, imported models, and a coin with a custom Spin component. Select the coin to adjust its speed or add Spin to another entity from the inspector. Older sandbox scenes receive the component when loaded and retain it when saved. In the editor, press Play and click the game view to capture the mouse; Escape releases it. Use WASD to move, the mouse to look, and Left Shift / Left Control to rise / descend. Stop returns to the editor. The included explorer models are from Kenney’s CC0 Platformer Kit; their license is in `sandbox/assets/models/explorer/LICENSE.txt`.

### Static models

Place models and their external textures under `sandbox/assets`. Assimp supports formats such as OBJ, FBX, glTF and GLB. In C++, add `model_renderer_component` to an entity with a transform and call `set_model("models/example.glb")`; paths are relative to `assets`. The method returns false on import failure and retains the previous model. In the editor, select an entity, add a Model Renderer in the inspector, then enter a path and press Enter or drag a model from the Resource Browser onto the path field.

The importer draws static triangle meshes with their node transforms, diffuse color and first diffuse texture, including embedded textures. Missing textures use white; import errors are logged. Animation, skinning and PBR materials are not supported. Linux builds require the Assimp development package; Windows builds use the bundled Assimp submodule.

The Resource Browser navigates folders with double-click and breadcrumbs. Its filter searches recursively, and the toolbar and context menu offer create, rename, and confirmed delete actions. Drag a model onto the inspector path field, or right-click it to assign it to the selected entity’s Model Renderer.

If xkbcommon reports invalid UTF-8 in an ISO-8859 Compose file on Linux, launch with a UTF-8 locale, for example `LANG=C.UTF-8 LC_ALL=C.UTF-8 ./build/debug/bin/DucktapeRuntime`. Check `XCOMPOSEFILE` if the errors persist.

Ducktape project code is licensed under [MIT](LICENSE). Bundled third-party libraries, fonts, models and skyboxes retain their own license terms.
