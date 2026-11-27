# Ducktape

Ducktape is a 3D game engine built from scratch in C++, with a real-time renderer and an integrated editor.

![Screenshot](./branding/editor-screenshot.png)

[Watch the video demo](https://www.youtube.com/watch?v=OPWtP6mBRm0)

## Features

- Real-time 3D rendering and model loading
- An editor for creating and exploring scenes
- Native C++ scripting
- Support for common 3D model formats

Ducktape has been in active development since 2021 and was presented at KochiFOSS 2022.

## Getting started on Linux

You'll need a C++17 compiler, OpenGL 4.4 or newer, CMake 3.20 or newer, and the packages listed in `install-deps-debian.sh`.

```sh
git submodule update --init --recursive
cmake --preset debug
cmake --build --preset debug -j
./build/debug/bin/DucktapeRuntime
```

The first launch creates an editable copy of the sandbox in your user data directory. You can also pass a project directory containing `assets/` as the first argument.

## Exploring the sandbox

Press Play and click the game view to capture the mouse. Use WASD to move, the mouse to look, and Left Shift or Left Control to rise or descend. Press Escape to release the mouse and Stop to return to the editor.

Select an object to edit it in the inspector. The Resource Browser can be used to browse project assets and add models to a scene. Use **File → Save Scene** to save your changes.

## License

Ducktape is licensed under [MIT](LICENSE). Bundled third-party libraries, fonts, models, and skyboxes retain their own license terms.
