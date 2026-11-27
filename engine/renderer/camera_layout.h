#pragma once
#include <algorithm>
#include <glm/glm.hpp>

namespace dt {
// Matches the editor game view and standalone layout, for up to four cameras.
inline glm::ivec4 camera_viewport(glm::ivec2 size, int count, int index) {
    count = std::clamp(count, 0, 4);
    if (count == 0 || index < 0 || index >= count) return {0, 0, 0, 0};
    const int columns = count == 4 ? 2 : count;
    const int rows = count == 4 ? 2 : 1;
    const int column = index % columns, row = index / columns;
    const int x0 = size.x * column / columns, x1 = size.x * (column + 1) / columns;
    const int y0 = size.y * (rows - row - 1) / rows, y1 = size.y * (rows - row) / rows;
    return {x0, y0, x1 - x0, y1 - y0};
}
}
