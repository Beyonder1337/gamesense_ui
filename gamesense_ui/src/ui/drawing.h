#pragma once

#include <cfloat>
#include <cstddef>

#include <imgui/imgui.h>
#include <imgui/imgui_internal.h>

#include "ui/menu.h"

namespace ui
{
    struct panel_frame
    {
        ImVec2 m_position = {};
        ImVec2 m_size     = {};
        float  m_row_y    = 0;
        float  m_row_left = -FLT_MAX;
    };

    struct panel_slot
    {
        ImGuiID      m_id     = 0;
        panel_layout m_layout = {};
    };

    struct menu_frame
    {
        menu_style  m_style               = {};
        panel_frame m_panel               = {};
        panel_slot  m_swap_source         = {};
        panel_slot  m_swap_target         = {};
        bool        m_swap_source_hovered = false;
        ImGuiID     m_hovered_panel       = 0;
        float       m_page_offset         = 0;
        bool        m_page_transition     = false;
    };

    inline menu_frame    g_frame            = {};
    inline const ImGuiID combo_popup_marker = ImHashStr("##combo_popup");

    void scrollbar(ImGuiWindow* content, ImVec2 rail, float rail_height, bool wheel_hovered, bool combo_open = false);

    inline float px(float units)
    {
        return units * g_frame.m_style.m_scale;
    }

    inline ImVec2 point(float x, float y)
    {
        return {px(x), px(y)};
    }

    inline ImU32 gray(int value, int opacity = 255)
    {
        return ImGui::GetColorU32(IM_COL32(value, value, value, opacity));
    }

    inline ImU32 accent()
    {
        return ImGui::GetColorU32(g_frame.m_style.m_accent);
    }

    inline ImU32 caption(bool highlighted)
    {
        return highlighted ? ImGui::GetColorU32(IM_COL32(182, 182, 101, 255)) : gray(205);
    }

    inline bool hit(const char* id, ImVec2 position, ImVec2 size, ImGuiButtonFlags flags = 0, bool* hovered = nullptr, bool* held = nullptr)
    {
        const ImGuiID item = ImGui::GetID(id);
        const ImRect  bounds(position, position + size);
        if (!ImGui::ItemAdd(bounds, item, nullptr, ImGuiItemFlags_NoNav))
        {
            if (hovered)
            {
                *hovered = false;
            }
            if (held)
            {
                *held = false;
            }
            return false;
        }
        return ImGui::ButtonBehavior(bounds, item, hovered, held, flags);
    }

    inline ImDrawList* draw_list()
    {
        return ImGui::GetWindowDrawList();
    }

    inline void fill(ImVec2 position, ImVec2 size, ImU32 color)
    {
        draw_list()->AddRectFilled(position, position + size, color);
    }

    inline void outline(ImVec2 position, ImVec2 size, ImU32 color)
    {
        draw_list()->AddRect(position, position + size, color);
    }

    inline void gradient(ImVec2 position, ImVec2 size, ImU32 start, ImU32 end, bool vertical = true)
    {
        if (size.x > 0 && size.y > 0)
        {
            draw_list()->AddRectFilledMultiColor(position, position + size, start, vertical ? start : end, end, vertical ? end : start);
        }
    }

    inline void line(ImVec2 position, ImVec2 end, ImU32 color)
    {
        draw_list()->AddLine(position, end, color);
    }

    inline void triangle(ImVec2 a, ImVec2 b, ImVec2 c, ImU32 color)
    {
        draw_list()->AddTriangleFilled(a, b, c, color);
    }

    inline void equilateral_triangle(ImVec2 center, float side, bool points_down, ImU32 color)
    {
        const float half_side   = side * 0.5f;
        const float half_height = half_side * 0.8660254f;
        const float tip         = points_down ? half_height : -half_height;
        const float right       = points_down ? -half_side : half_side;
        triangle(center + ImVec2(0, tip), center + ImVec2(right, -tip), center + ImVec2(-right, -tip), color);
    }

    inline ImFont* text_font(font_weight weight)
    {
        return g_frame.m_style.m_fonts[static_cast<std::size_t>(weight)];
    }

    inline ImVec2 text_size(const char* text, ImFont* font, float size = 12, const char* end = nullptr)
    {
        return (font ? font : ImGui::GetFont())->CalcTextSizeA(px(size), FLT_MAX, 0, text, end);
    }

    inline void draw_text(ImVec2 position, const char* text, ImU32 color, ImFont* font, float size = 12, const char* end = nullptr)
    {
        draw_list()->AddText(font, px(size), ImFloor(position), color, text, end);
    }
}
