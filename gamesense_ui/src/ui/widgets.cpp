#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <type_traits>

#include <imgui/imgui.h>
#include <imgui/imgui_internal.h>

#include "drawing.h"
#include "ui/ui.h"

namespace ui
{
    namespace
    {
        constexpr float combo_row_height    = 18;
        constexpr float combo_row_spacing   = 2;
        constexpr int   combo_visible_items = 6;

        ImVec2 row(float height, float width = 1)
        {
            const ImVec2 position = ImGui::GetCursorScreenPos();
            ImGui::Dummy(point(width, height));
            g_frame.m_panel.m_row_y    = position.y;
            g_frame.m_panel.m_row_left = position.x;
            return position;
        }

        bool row_visible(float top, float bottom)
        {
            const ImRect& clip = ImGui::GetCurrentWindow()->ClipRect;
            return top < clip.Max.y && bottom > clip.Min.y;
        }

        float field_width(float deduction, float minimum, float maximum)
        {
            return ImClamp(g_frame.m_panel.m_size.x - px(deduction), px(minimum), px(maximum));
        }

        ImVec2 inline_position(float right, float width)
        {
            return {g_frame.m_panel.m_position.x + g_frame.m_panel.m_size.x - px(right) - width, g_frame.m_panel.m_row_y};
        }

        void row_label(ImVec2 position, const char* text, bool highlighted = false)
        {
            draw_text(position, text, caption(highlighted), text_font(font_weight::regular), 12, ImGui::FindRenderedTextEnd(text));
        }

        bool begin_popup(const char* id, ImVec2 position, ImVec2 size, int background = 35, ImGuiCond position_condition = ImGuiCond_Appearing,
                         ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse)
        {
            if (!ImGui::IsPopupOpen(id))
            {
                return false;
            }
            const ImGuiViewport* viewport = ImGui::GetMainViewport();
            const ImVec2         maximum  = ImMax(viewport->WorkPos, viewport->WorkPos + viewport->WorkSize - size);
            ImGui::SetNextWindowPos(ImClamp(position, viewport->WorkPos, maximum), position_condition);
            ImGui::SetNextWindowSize(size);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, point(1, 1));
            ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, px(1));
            ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 0);
            ImGui::PushStyleColor(ImGuiCol_PopupBg, IM_COL32(background, background, background, 255));
            ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(12, 12, 12, 255));
            const bool visible = ImGui::BeginPopup(id, flags);
            ImGui::PopStyleColor(2);
            ImGui::PopStyleVar(3);
            return visible;
        }

        bool select_row(const char* text, bool selected, bool active, float height, bool highlight_hover)
        {
            const ImVec2 position = ImGui::GetCursorScreenPos();
            const float  width    = ImGui::GetContentRegionAvail().x;
            ImGui::Dummy({width, px(height)});
            bool       hovered = false;
            const bool pressed = hit(text, position, {width, px(height)}, highlight_hover ? 0 : ImGuiButtonFlags_PressedOnClick, &hovered);
            if ((highlight_hover && hovered) || (!highlight_hover && selected))
            {
                fill(position, {width, px(height)}, gray(25));
            }
            ImFont* font = text_font(selected || (highlight_hover && hovered) ? font_weight::bold : font_weight::regular);
            draw_text(position + ImVec2(px(10), (px(height) - text_size(text, font).y) / 2), text, active ? accent() : gray(205), font, 12, ImGui::FindRenderedTextEnd(text));
            return pressed;
        }

        void combo_preview(ImVec2 position, const char* text)
        {
            draw_text(position, text, gray(157), text_font(font_weight::regular));
        }

        bool begin_combo(const char* text, int items, const auto& draw_preview)
        {
            const ImVec2 position = row(32) + point(20, -4);
            const ImVec2 frame    = position + point(0, 16);
            const ImVec2 size     = {field_width(90, 63, 200), px(20)};
            bool         hover    = false;
            if (hit("##preview", frame, size, 0, &hover))
            {
                ImGui::OpenPopup("##options");
            }
            bool open = ImGui::IsPopupOpen("##options");
            if (open && !ImGui::IsRectVisible(frame, frame + size))
            {
                ImGui::ClosePopupToLevel(GImGui->BeginPopupStack.Size, true);
                open = false;
            }
            if (!row_visible(position.y, frame.y + size.y + px(1)))
            {
                return false;
            }
            row_label(position + point(0, 1), text);
            const int top = hover || open ? 41 : 31;
            gradient(frame + point(1, 1), size - point(2, 2), gray(top), gray(top + 5));
            outline(frame, size, gray(12));
            const float icon_side    = px(5);
            const float icon_padding = px(5);
            const float right        = frame.x + size.x;
            ImGui::PushClipRect(frame, {right - icon_side - 2 * icon_padding, frame.y + size.y}, true);
            draw_preview(frame + point(10, 4));
            ImGui::PopClipRect();
            equilateral_triangle({right - icon_padding - icon_side / 2, frame.y + size.y / 2}, icon_side, true, gray(157));
            if (!open)
            {
                return false;
            }
            const int   visible_items = ImMin(items, combo_visible_items);
            const bool  scrollable    = items > visible_items;
            const float row_step      = ImFloor(px(combo_row_height + combo_row_spacing));
            const float popup_height  = ImCeil(row_step * static_cast<float>(visible_items - 1) + px(combo_row_height + 2));
            if (scrollable)
            {
                const float content_height = row_step * static_cast<float>(items - 1) + px(combo_row_height);
                ImGui::SetNextWindowContentSize({0, ImCeil(content_height)});
            }
            else
            {
                ImGui::SetNextWindowContentSize({0, 0});
                ImGui::SetNextWindowScroll({0, 0});
            }
            constexpr ImGuiWindowFlags flags          = ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
            const ImGuiViewport*       viewport       = ImGui::GetMainViewport();
            ImVec2                     popup_position = frame + point(0, 21);
            const float                above          = frame.y - px(1) - popup_height;
            if (popup_position.y + popup_height > viewport->WorkPos.y + viewport->WorkSize.y && above >= viewport->WorkPos.y)
            {
                popup_position.y = above;
            }
            const bool visible = begin_popup("##options", popup_position, {size.x, popup_height}, 35, ImGuiCond_Always, flags);
            if (visible)
            {
                ImGui::GetStateStorage()->SetBool(combo_popup_marker, true);
                if (scrollable)
                {
                    const ImGuiWindow* popup = ImGui::GetCurrentWindow();
                    ImGui::PushClipRect(popup->ClipRect.Min, {popup->Pos.x + popup->Size.x - px(7), popup->ClipRect.Max.y}, true);
                }
            }
            return visible;
        }

        void end_combo(int items)
        {
            if (items > combo_visible_items)
            {
                ImGui::PopClipRect();
                ImGuiWindow* popup = ImGui::GetCurrentWindow();
                if (popup->ScrollMax.y > 0)
                {
                    const ImVec2 rail = popup->Pos + ImVec2(popup->Size.x - px(7), px(1));
                    scrollbar(popup, rail, popup->Size.y - px(2), ImGui::IsWindowHovered());
                }
            }
            ImGui::EndPopup();
        }

        template <typename value_type>
        bool slider(const char* text, value_type& value, value_type minimum, value_type maximum, const char* format, value_type step, value_type display_offset)
        {
            const ImVec2     position = row(24) + point(20, -3);
            const ImVec2     bar      = position + point(0, 16);
            const float      width    = field_width(90, 63, 202);
            const value_type previous = value;
            value                     = ImClamp(value, minimum, maximum);
            const double range        = static_cast<double>(maximum) - minimum;
            bool         hovered      = false;
            bool         held         = false;
            ImGui::PushID(text);
            hit("##bar", bar, {width, px(7)}, ImGuiButtonFlags_PressedOnClick, &hovered, &held);
            if (held)
            {
                const float  fraction = ImSaturate((ImGui::GetMousePos().x - bar.x) / width);
                const double scaled   = minimum + fraction * range;
                if constexpr (std::is_integral_v<value_type>)
                {
                    value = static_cast<value_type>(ImClamp(std::round(scaled), static_cast<double>(minimum), static_cast<double>(maximum)));
                }
                else
                {
                    value = static_cast<value_type>(scaled);
                }
            }
            bool minus_hovered = false;
            bool plus_hovered  = false;
            if (hit("##minus", bar - point(7, 0), point(7, 7), ImGuiButtonFlags_PressedOnClick, &minus_hovered) || (hovered && ImGui::IsKeyPressed(ImGuiKey_LeftArrow)))
            {
                value = static_cast<value_type>(ImMax(static_cast<double>(minimum), static_cast<double>(value) - step));
            }
            if (hit("##plus", bar + ImVec2(width, 0), point(7, 7), ImGuiButtonFlags_PressedOnClick, &plus_hovered) || (hovered && ImGui::IsKeyPressed(ImGuiKey_RightArrow)))
            {
                value = static_cast<value_type>(ImMin(static_cast<double>(maximum), static_cast<double>(value) + step));
            }
            ImGui::PopID();
            if (!row_visible(position.y, bar.y + px(14)))
            {
                return value != previous;
            }
            row_label(position, text);
            const int tone = hovered || held || minus_hovered || plus_hovered ? 72 : 52;
            gradient(bar + point(0, 1), {width, px(5)}, gray(tone), gray(tone + 20));
            const float fraction = range > 0 ? static_cast<float>((static_cast<double>(value) - minimum) / range) : 0;
            const float filled   = ImMax(0.0f, ImSaturate(fraction) * width - px(1));
            if (filled > 0)
            {
                fill(bar + point(1, 1), {filled, px(6)}, accent());
                gradient(bar + point(1, 1), {filled, px(6)}, gray(0, 0), gray(0, 120));
            }
            outline(bar, {width, px(7)}, gray(12));
            std::array<char, 64> value_text = {};
            if constexpr (std::is_integral_v<value_type>)
            {
                const double displayed = static_cast<double>(value) - display_offset;
                const double safe      = ImClamp(displayed, static_cast<double>(std::numeric_limits<value_type>::min()), static_cast<double>(std::numeric_limits<value_type>::max()));
                std::snprintf(value_text.data(), value_text.size(), format, static_cast<value_type>(safe));
            }
            else
            {
                std::snprintf(value_text.data(), value_text.size(), format, value - display_offset);
            }
            ImFont*      font          = text_font(font_weight::bold);
            const ImVec2 text_position = bar + ImVec2(filled - text_size(value_text.data(), font).x / 2, 0);
            draw_text(text_position + point(1, 1), value_text.data(), gray(12), font);
            draw_text(text_position, value_text.data(), gray(255, 200), font);
            return value != previous;
        }
    }

    void label(const char* text, bool highlighted)
    {
        row_label(row(12) + point(20, -3), text, highlighted);
    }

    bool checkbox(const char* text, bool& value, bool highlighted)
    {
        const ImVec2 position       = row(12);
        const ImVec2 label_position = position + point(20, -3);
        const char*  end            = ImGui::FindRenderedTextEnd(text);
        ImFont*      font           = text_font(font_weight::regular);
        const float  label_right    = label_position.x + text_size(text, font, 12, end).x;
        const float  binding_right  = inline_position(25, 0).x;
        const float  right          = ImMax(position.x + px(8), ImMin(label_right + px(4), binding_right - px(48)));
        g_frame.m_panel.m_row_left  = right;
        bool hovered                = false;
        if (hit(text, position - point(0, 2), {right - position.x, px(14)}, ImGuiButtonFlags_PressedOnClick, &hovered))
        {
            value = !value;
        }
        const ImU32   tint  = accent();
        const ImVec4& color = g_frame.m_style.m_accent;
        const ImU32   lower = ImGui::GetColorU32({color.x * 0.70f, color.y * 0.70f, color.z * 0.70f, color.w});
        gradient(position + point(1, 1), point(6, 6), value ? tint : gray(hovered ? 85 : 77), value ? lower : gray(hovered ? 55 : 47));
        outline(position, point(8, 8), gray(12));
        if (label_right > right)
        {
            ImGui::PushClipRect({position.x, label_position.y}, {right, label_position.y + px(14)}, true);
        }
        draw_text(label_position, text, caption(highlighted), font, 12, end);
        if (label_right > right)
        {
            ImGui::PopClipRect();
        }
        return value;
    }

    bool button(const char* text)
    {
        const ImVec2 position = row(25) + point(20, 0);
        const ImVec2 size     = {field_width(101, 61, 200), px(25)};
        bool         hovered  = false;
        bool         held     = false;
        const bool   pressed  = hit(text, position, size, 0, &hovered, &held);
        gradient(position, size, gray(held ? 26 : (hovered ? 40 : 34)), gray(held ? 34 : (hovered ? 32 : 26)));
        outline(position, size, gray(12));
        outline(position + point(1, 1), size - point(2, 2), gray(50));
        const char*  end              = ImGui::FindRenderedTextEnd(text);
        ImFont*      font             = text_font(font_weight::regular);
        const ImVec2 measured         = text_size(text, font, 12, end);
        const ImVec2 caption_position = position + ImVec2(ImMax(px(3), (size.x - measured.x) / 2), (size.y - measured.y) / 2);
        ImGui::PushClipRect(position, position + size - point(5, 0), true);
        draw_text(caption_position + point(1, 1), text, gray(15), font, 12, end);
        draw_text(caption_position, text, gray(205), font, 12, end);
        ImGui::PopClipRect();
        return pressed;
    }

    bool slider_int(const char* text, int& value, int minimum, int maximum, const char* format, int display_offset)
    {
        return slider(text, value, minimum, maximum, format, 1, display_offset);
    }

    bool slider_float(const char* text, float& value, float minimum, float maximum, const char* format, float step)
    {
        return slider(text, value, minimum, maximum, format, step, 0.0f);
    }

    bool single_select(const char* text, int& selection, std::initializer_list<const char*> options)
    {
        if (options.size() == 0)
        {
            return false;
        }
        const int old   = selection;
        const int count = static_cast<int>(options.size());
        selection       = ImClamp(selection, 0, count - 1);
        ImGui::PushID(text);
        if (begin_combo(text, count, [&](ImVec2 position)
        { combo_preview(position, options.begin()[selection]); }))
        {
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, point(0, combo_row_spacing));
            ImGuiListClipper clipper = {};
            clipper.Begin(count, ImFloor(px(combo_row_height + combo_row_spacing)));
            ImGuiStorage* storage       = ImGui::GetStateStorage();
            const ImGuiID active_row_id = ImGui::GetID("##active_option");
            if (ImGui::GetActiveID() != 0 && GImGui->ActiveIdWindow == ImGui::GetCurrentWindow())
            {
                const int active_row = storage->GetInt(active_row_id, -1);
                if (active_row >= 0 && active_row < count)
                {
                    ImGui::PushID(active_row);
                    const ImGuiID option_id = ImGui::GetID(options.begin()[active_row]);
                    ImGui::PopID();
                    if (ImGui::GetActiveID() == option_id)
                    {
                        clipper.IncludeItemByIndex(active_row);
                    }
                }
            }
            while (clipper.Step())
            {
                for (int index = clipper.DisplayStart; index < clipper.DisplayEnd; ++index)
                {
                    ImGui::PushID(index);
                    if (select_row(options.begin()[index], index == selection, index == selection, combo_row_height, true))
                    {
                        selection = index;
                        ImGui::CloseCurrentPopup();
                    }
                    if (ImGui::IsItemActive())
                    {
                        storage->SetInt(active_row_id, index);
                    }
                    ImGui::PopID();
                }
            }
            ImGui::PopStyleVar();
            end_combo(count);
        }
        ImGui::PopID();
        return old != selection;
    }

    bool multi_select(const char* text, std::uint32_t& selection, std::initializer_list<const char*> options)
    {
        constexpr std::uint32_t first_bit = 1;
        constexpr int           digits    = std::numeric_limits<std::uint32_t>::digits;
        const int               count     = static_cast<int>(std::min<std::size_t>(options.size(), digits));
        const std::uint32_t     old       = selection;
        if (count < digits)
        {
            selection &= (first_bit << count) - 1;
        }
        if (count == 0)
        {
            return old != selection;
        }
        ImGui::PushID(text);
        if (begin_combo(text, count, [&](ImVec2 position)
        {
            std::string preview = {};
            for (int index = 0; index < count; ++index)
            {
                if (selection & (first_bit << index))
                {
                    if (!preview.empty())
                    {
                        preview += ", ";
                    }
                    preview += options.begin()[index];
                }
            }
            combo_preview(position, preview.empty() ? "-" : preview.c_str());
        }))
        {
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, point(0, combo_row_spacing));
            for (int index = 0; index < count; ++index)
            {
                const std::uint32_t bit      = first_bit << index;
                const bool          selected = (selection & bit) != 0;
                ImGui::PushID(index);
                if (select_row(options.begin()[index], selected, selected, combo_row_height, true))
                {
                    selection ^= bit;
                }
                ImGui::PopID();
            }
            ImGui::PopStyleVar();
            end_combo(count);
        }
        ImGui::PopID();
        return selection != old;
    }

    bool color_picker(const char* id, ImVec4& color)
    {
        const ImVec4 old      = color;
        const ImVec2 position = inline_position(24, px(17));
        ImGui::PushID(id);
        if (hit("##swatch", position, point(17, 9)))
        {
            ImGui::OpenPopup("##picker");
        }
        fill(position + point(1, 1), point(15, 7), ImGui::GetColorU32({color.x, color.y, color.z, 1}));
        gradient(position + point(1, 1), point(15, 7), gray(255, 20), gray(0, 20));
        outline(position, point(17, 9), gray(12));
        if (begin_popup("##picker", position + point(-1, 10), point(180, 175), 40))
        {
            const ImVec2  origin     = ImGui::GetWindowPos();
            ImGuiStorage* storage    = ImGui::GetStateStorage();
            const ImGuiID hue_id     = ImGui::GetID("hue");
            const ImGuiID sat_id     = ImGui::GetID("saturation");
            const ImGuiID red_id     = ImGui::GetID("red");
            const ImGuiID green_id   = ImGui::GetID("green");
            const ImGuiID blue_id    = ImGui::GetID("blue");
            float         hue        = 0;
            float         saturation = 0;
            float         value      = 0;
            ImGui::ColorConvertRGBtoHSV(color.x, color.y, color.z, hue, saturation, value);
            if (color.x == storage->GetFloat(red_id, -1) && color.y == storage->GetFloat(green_id, -1) && color.z == storage->GetFloat(blue_id, -1))
            {
                hue        = storage->GetFloat(hue_id);
                saturation = storage->GetFloat(sat_id);
            }
            const ImVec2 sv         = origin + point(5, 5);
            const ImVec2 hue_bar    = origin + point(160, 5);
            const ImVec2 alpha_bar  = origin + point(5, 160);
            bool         sv_held    = false;
            bool         hue_held   = false;
            bool         alpha_held = false;
            const float  sv_size    = px(150);
            hit("##sv", sv, {sv_size, sv_size}, ImGuiButtonFlags_PressedOnClick, nullptr, &sv_held);
            hit("##hue", hue_bar, {px(15), sv_size}, ImGuiButtonFlags_PressedOnClick, nullptr, &hue_held);
            hit("##alpha", alpha_bar, {sv_size, px(10)}, ImGuiButtonFlags_PressedOnClick, nullptr, &alpha_held);
            const ImVec2 mouse = ImGui::GetMousePos();
            if (sv_held)
            {
                saturation = ImSaturate((mouse.x - sv.x) / sv_size);
                value      = 1 - ImSaturate((mouse.y - sv.y) / sv_size);
            }
            if (hue_held)
            {
                hue = 1 - ImSaturate((mouse.y - hue_bar.y) / sv_size);
            }
            if (sv_held || hue_held)
            {
                ImGui::ColorConvertHSVtoRGB(hue, saturation, value, color.x, color.y, color.z);
            }
            if (alpha_held)
            {
                color.w = ImSaturate((mouse.x - alpha_bar.x) / sv_size);
            }
            storage->SetFloat(hue_id, hue);
            storage->SetFloat(sat_id, saturation);
            storage->SetFloat(red_id, color.x);
            storage->SetFloat(green_id, color.y);
            storage->SetFloat(blue_id, color.z);
            ImVec4 saturated = {0, 0, 0, 1};
            ImGui::ColorConvertHSVtoRGB(hue, 1, 1, saturated.x, saturated.y, saturated.z);
            gradient(sv, point(150, 150), gray(255), ImGui::GetColorU32(saturated), false);
            gradient(sv, point(150, 150), gray(0, 0), gray(0));
            outline(sv - point(1, 1), point(152, 152), gray(12));
            fill(alpha_bar, point(150, 10), ImGui::GetColorU32(color));
            outline(alpha_bar - point(1, 1), point(152, 12), gray(12));
            constexpr std::array<ImU32, 7> hues = {IM_COL32(220, 30, 34, 255), IM_COL32(220, 30, 216, 255), IM_COL32(30, 34, 220, 255), IM_COL32(30, 220, 216, 255), IM_COL32(34, 219, 30, 255), IM_COL32(220, 187, 30, 255), IM_COL32(220, 33, 30, 255)};
            for (std::size_t index = 0; index + 1 < hues.size(); ++index)
            {
                gradient(hue_bar + point(0, 25.0f * static_cast<float>(index)), point(15, 25), ImGui::GetColorU32(hues[index]), ImGui::GetColorU32(hues[index + 1]));
            }
            outline(hue_bar - point(1, 1), point(17, 152), gray(12));
            const ImVec2 dot          = sv + ImVec2(sv_size * saturation, sv_size * (1 - value));
            const ImVec2 alpha_marker = alpha_bar + ImVec2((sv_size - px(4)) * ImSaturate(color.w), 0);
            const ImVec2 hue_marker   = hue_bar + ImVec2(0, sv_size * (1 - hue));
            outline(dot - point(2, 2), point(4, 4), gray(12));
            outline(dot - point(1, 1), point(2, 2), gray(255, 127));
            outline(alpha_marker, point(4, 10), gray(12));
            outline(alpha_marker + point(1, 1), point(2, 8), gray(255, 140));
            outline(hue_marker - point(0, 2), point(15, 4), gray(12, 180));
            outline(hue_marker + point(1, -1), point(13, 2), gray(255, 140));
            ImGui::EndPopup();
        }
        ImGui::PopID();
        return old.x != color.x || old.y != color.y || old.z != color.z || old.w != color.w;
    }

    bool key_bind(const char* id, binding& value, bool keyboard_only)
    {
        const binding old = value;
        ImGui::PushID(id);
        const ImGuiID capture_id = ImGui::GetID("##capture");
        const bool    capturing  = ImGui::GetActiveID() == capture_id;
        if (capturing)
        {
            ImGui::KeepAliveID(capture_id);
            for (int index = ImGuiKey_NamedKey_BEGIN; index < ImGuiKey_NamedKey_END; ++index)
            {
                const ImGuiKey key = static_cast<ImGuiKey>(index);
                if (keyboard_only && !ImGui::IsKeyboardKey(key))
                {
                    continue;
                }
                if ((key >= ImGuiKey_MouseWheelX && key <= ImGuiKey_MouseWheelY) || ImGui::IsGamepadKey(key) || (ImGui::IsAliasKey(key) && !ImGui::IsMouseKey(key)))
                {
                    continue;
                }
                if (ImGui::IsKeyPressed(key, false))
                {
                    ImGui::SetKeyOwner(key, capture_id, ImGuiInputFlags_LockUntilRelease);
                    if (key != ImGuiKey_Escape || !keyboard_only)
                    {
                        value.m_key = key == ImGuiKey_Escape ? ImGuiKey_None : key;
                    }
                    ImGui::ClearActiveID();
                    break;
                }
            }
        }
        const std::string text     = value.m_key == ImGuiKey_None ? "[-]" : std::string("[") + ImGui::GetKeyName(value.m_key) + "]";
        ImFont*           font     = text_font(font_weight::light);
        const ImVec2      measured = text_size(text.c_str(), font, 8);
        const ImVec2      position = inline_position(25, measured.x);
        const float       right    = position.x + ImMax(px(10), measured.x);
        const float       height   = ImMax(px(9), measured.y);
        const float       left     = ImClamp(g_frame.m_panel.m_row_left, position.x, right);
        bool              hovered  = false;
        if (left < right && hit("##binding", {left, position.y}, {right - left, height}, 0, &hovered) && !capturing)
        {
            ImGui::SetActiveID(capture_id, ImGui::GetCurrentWindow());
        }
        const ImU32 ink = capturing ? ImGui::GetColorU32(IM_COL32(255, 0, 0, 255)) : gray(hovered ? 141 : 114);
        if (left > position.x)
        {
            ImGui::PushClipRect({left, position.y}, {right, position.y + height + px(1)}, true);
        }
        draw_text(position + point(1, 1), text.c_str(), gray(12), font, 8);
        draw_text(position, text.c_str(), ink, font, 8);
        if (left > position.x)
        {
            ImGui::PopClipRect();
        }
        if (hovered && ImGui::IsMouseReleased(ImGuiMouseButton_Right))
        {
            ImGui::OpenPopup("##mode");
        }
        if (begin_popup("##mode", position - point(109, 2), point(100, 80)))
        {
            constexpr std::array<const char*, 4> modes = {"Always on", "On hotkey", "Toggle", "Off hotkey"};
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, point(0, 2));
            for (std::size_t index = 0; index < modes.size(); ++index)
            {
                const bind_mode mode = static_cast<bind_mode>(index);
                if (select_row(modes[index], value.m_mode == mode, value.m_mode == mode, 18, true))
                {
                    value.m_mode = mode;
                    ImGui::CloseCurrentPopup();
                }
            }
            ImGui::PopStyleVar();
            ImGui::EndPopup();
        }
        ImGui::PopID();
        return old.m_key != value.m_key || old.m_mode != value.m_mode;
    }

    bool begin_listbox(const char* id)
    {
        const ImVec2 position = ImGui::GetCursorScreenPos() + point(20, 0);
        const ImVec2 size     = {field_width(101, 64, 200), px(126)};
        fill(position + point(1, 1), size - point(2, 2), gray(35));
        outline(position, size, gray(12));
        ImGui::SetCursorScreenPos(position + point(1, 1));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, point(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, point(0, 0));
        const bool visible = ImGui::BeginChild(id, size - point(2, 2), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar);
        if (!visible)
        {
            end_listbox();
        }
        return visible;
    }

    bool selectable(const char* text, bool selected, bool active)
    {
        return select_row(text, selected, active, 16, false);
    }

    void end_listbox()
    {
        ImGui::PopStyleVar();
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::Dummy({0, 0});
    }

    bool input_text(const char* id, char* buffer, std::size_t capacity)
    {
        const ImVec2                 start    = ImGui::GetCursorScreenPos();
        const ImVec2                 position = start + point(20, 0);
        const ImVec2                 size     = {field_width(101, 63, 200), px(20)};
        constexpr std::array<int, 3> tones    = {12, 50, 16};
        for (std::size_t inset = 0; inset < tones.size(); ++inset)
        {
            const float offset = static_cast<float>(inset);
            outline(position + point(offset, offset), size - point(2 * offset, 2 * offset), gray(tones[inset]));
        }
        ImGui::SetCursorScreenPos(position);
        ImGui::SetNextItemWidth(size.x);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, point(5, 4));
        ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(205, 205, 205, 255));
        ImFont* font = text_font(font_weight::regular);
        ImGui::PushFont(font, px(12) / ImGui::GetStyle().FontScaleDpi);
        const bool changed = ImGui::InputText(id, buffer, capacity);
        if (!ImGui::IsItemActive())
        {
            const float cursor_x = text_size(buffer, font).x;
            ImGui::PushClipRect(position, position + size - point(4, 0), true);
            draw_text(position + point(5, 4) + ImVec2(cursor_x, 0), "_", gray(205), font);
            ImGui::PopClipRect();
        }
        ImGui::PopFont();
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar();
        g_frame.m_panel.m_row_y    = start.y;
        g_frame.m_panel.m_row_left = start.x;
        return changed;
    }
}
