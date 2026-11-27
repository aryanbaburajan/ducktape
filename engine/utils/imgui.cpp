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

#include <utils/imgui.h>
#include <algorithm>
#include <cfloat>

ImVec2 ImGui::operator*(ImVec2 &iv2, float fl) {
    return {iv2.x * fl, iv2.y * fl};
}

ImVec2 ImGui::operator*(const ImVec2 &iv2, float fl) {
    return {iv2.x * fl, iv2.y * fl};
}

ImVec2 ImGui::operator*(ImVec2 &iv2, int i) {
    return {iv2.x * i, iv2.y * i};
}

ImVec2 ImGui::operator+(ImVec2 &iv2, ImVec2 &otheriv2) {
    return {iv2.x + otheriv2.x, iv2.y + otheriv2.y};
}

ImVec2 ImGui::operator+(const ImVec2 &iv2, const ImVec2 &otheriv2) {
    return {iv2.x + otheriv2.x, iv2.y + otheriv2.y};
}

void ImGui::PropertyLabel(const char *label, float min_widget_width) {
    const float start = ImGui::GetCursorPosX();
    const float width = ImGui::GetContentRegionAvail().x;
    const float label_width = ImGui::CalcTextSize(label).x;
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    const bool same_line = width >= label_width + spacing + min_widget_width;
    if (same_line) ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    if (same_line) {
        const float column_width = std::max(label_width + spacing, std::min(width * 0.25f, 110.0f));
        ImGui::SameLine(start + std::min(column_width, width - min_widget_width));
    }
    ImGui::SetNextItemWidth(-FLT_MIN);
}

static bool VectorProperty(const char *label, float *values, int count, float speed) {
    static const char *axes[] = {"X", "Y", "Z", "W"};
    static const ImU32 colors[] = {IM_COL32(235, 95, 95, 255), IM_COL32(105, 200, 115, 255), IM_COL32(100, 155, 245, 255), IM_COL32(220, 180, 90, 255)};
    ImGui::PushID(label);
    ImGui::PropertyLabel(label, count * 50.0f + ImGui::GetStyle().ItemInnerSpacing.x * (count - 1));
    const float spacing = ImGui::GetStyle().ItemInnerSpacing.x;
    const float width = std::max(1.0f, (ImGui::GetContentRegionAvail().x - spacing * (count - 1)) / count);
    bool changed = false;
    for (int i = 0; i < count; ++i) {
        if (i) ImGui::SameLine(0.0f, spacing);
        ImGui::PushID(i);
        const ImVec2 pos = ImGui::GetCursorScreenPos();
        const ImVec2 text_size = ImGui::CalcTextSize(axes[i]);
        const float height = ImGui::GetFrameHeight();
        const float axis_width = text_size.x + ImGui::GetStyle().FramePadding.x * 2.0f;
        ImGui::GetWindowDrawList()->AddRectFilled(pos, ImVec2(pos.x + axis_width, pos.y + height), ImGui::GetColorU32(ImGuiCol_FrameBg), ImGui::GetStyle().FrameRounding, ImDrawFlags_RoundCornersLeft);
        ImGui::GetWindowDrawList()->AddText(ImVec2(pos.x + ImGui::GetStyle().FramePadding.x, pos.y + (height - text_size.y) * 0.5f), colors[i], axes[i]);
        ImGui::Dummy(ImVec2(axis_width, height));
        ImGui::SameLine(0.0f, 0.0f);
        ImGui::SetNextItemWidth(std::max(1.0f, width - axis_width));
        changed |= ImGui::DragFloat("##value", &values[i], speed);
        ImGui::PopID();
    }
    ImGui::PopID();
    return changed;
}

bool ImGui::Vec2(const char *label, glm::vec2 *vec2, const float drag_speed) {
    return VectorProperty(label, &vec2->x, 2, drag_speed);
}

bool ImGui::Vec3(const char *label, glm::vec3 *vec3, const float drag_speed) {
    return VectorProperty(label, &vec3->x, 3, drag_speed);
}

bool ImGui::Vec4(const char *label, glm::vec4 *vec4, const float drag_speed) {
    return VectorProperty(label, &vec4->x, 4, drag_speed);
}

bool ImGui::Color(const char *label, glm::vec3 *color, const float drag_speed) {
    return ImGui::ColorEdit3(label, &color->x, drag_speed);
}

bool ImGui::Color(const char *label, glm::vec4 *color, const float drag_speed) {
    return ImGui::ColorEdit4(label, &color->x, drag_speed);
}
