#!/bin/bash
set -euo pipefail
if (( EUID != 0 )); then
    echo "Please run as root to install the required dependencies" >&2
    exit 1
fi
read -r -p "Choose GLFW backend [x11/wayland] (default: x11): " backend
case "${backend,,}" in
    ''|x11|x) glfw=glfw-x11 ;;
    wayland) glfw=glfw-wayland ;;
    *) echo "Unknown backend: $backend" >&2; exit 1 ;;
esac
pacman -S --needed base-devel cmake git libx11 libxrandr libxinerama libxcursor libxi mesa glu assimp "$glfw"
