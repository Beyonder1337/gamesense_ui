#include "ui/ui.h"

#include <array>
#include <cstddef>

#include <ImAnim/im_anim.h>
#include <imgui/imgui.h>
#include <imgui/imgui_internal.h>

#include "drawing.h"

namespace ui
{
    namespace
    {
        constexpr float sidebar_top        = 19;
        constexpr float sidebar_tab_height = 66;

        void fill_sidebar_edge(ImVec2 origin, ImVec2 min, ImVec2 max, ImU32 color)
        {
            const ImVec2 start = ImFloor(origin + point(min.x, min.y) + ImVec2(0.5f, 0.5f));
            const ImVec2 end   = ImFloor(origin + point(max.x, max.y) + ImVec2(0.5f, 0.5f));
            fill(start, end - start, color);
        }

        void draw_border(ImVec2 origin, ImVec2 size)
        {
            fill(origin, size, gray(17));
            constexpr std::array<int, 6> shades = {12, 61, 43, 43, 43, 61};
            for (std::size_t index = 0; index < shades.size(); ++index)
            {
                const float inset = static_cast<float>(index);
                outline(origin + point(inset, inset), size - point(2 * inset, 2 * inset), gray(shades[index]));
            }
            const float  half    = size.x / 2 - px(7);
            const ImVec2 stripe  = origin + point(7, 7);
            const ImU32  cyan    = ImGui::GetColorU32(IM_COL32(55, 177, 218, 255));
            const ImU32  magenta = ImGui::GetColorU32(IM_COL32(204, 70, 205, 255));
            const ImU32  lime    = ImGui::GetColorU32(IM_COL32(204, 227, 53, 255));
            fill(origin + point(6, 6), {size.x - px(12), px(4)}, gray(12));
            gradient(stripe, {half, px(2)}, cyan, magenta, false);
            gradient(stripe + ImVec2(half, 0), {half, px(2)}, magenta, lime, false);
            fill(origin + point(7, 8), {size.x - px(14), px(1)}, gray(0, 119));
            fill(origin + point(7, 9), {size.x - px(14), px(1)}, gray(6));
            fill_sidebar_edge(origin, {6, 10}, {79, sidebar_top}, gray(12));
            fill_sidebar_edge(origin, {80, 10}, {81, sidebar_top}, gray(40));
            fill_sidebar_edge(origin, {79, 10}, {80, sidebar_top}, gray(0));
        }

        void draw_panel(ImVec2 position, ImVec2 size, const char* title, bool swapping)
        {
            ImFont*      font       = text_font(font_weight::bold);
            const ImVec2 end        = position + size;
            const ImVec2 title_size = text_size(title, font);
            const float  border     = ImFloor(px(2) + 0.5f);
            const ImVec2 padding    = {border, border};
            fill(position + padding, size - padding * 2, gray(23));
            for (short inset = 0; inset < 2; ++inset)
            {
                const float  outer      = ImFloor(px(inset) + 0.5f);
                const float  inner      = ImFloor(px(inset + 1.0f) + 0.5f);
                const float  thickness  = inner - outer;
                const ImVec2 start      = position + ImVec2(outer, outer);
                const ImVec2 finish     = end - ImVec2(outer, outer);
                const float  gap_start  = ImClamp(ImFloor(position.x + px(10) + 0.5f), start.x + thickness, finish.x - thickness);
                const float  gap_end    = ImClamp(ImFloor(position.x + px(16) + title_size.x + 0.5f), gap_start, finish.x - thickness);
                const float  side_start = start.y + thickness;
                const float  side_size  = finish.y - side_start - thickness;
                const ImU32  color      = gray(inset ? 40 : 12);
                fill(start, {gap_start - start.x, thickness}, color);
                fill({gap_end, start.y}, {finish.x - gap_end, thickness}, color);
                fill({start.x, side_start}, {thickness, side_size}, color);
                fill({finish.x - thickness, side_start}, {thickness, side_size}, color);
                fill({start.x, finish.y - thickness}, {finish.x - start.x, thickness}, color);
            }
            const ImVec2 caption_position = position + ImVec2(px(13), -title_size.y / 2);
            draw_text(caption_position + point(1, 1), title, gray(15), font);
            draw_text(caption_position, title, swapping ? accent() : gray(205), font);
        }

        void store_panel_layout(ImGuiStorage& storage, ImGuiID id, const panel_layout& layout)
        {
            storage.SetInt(ImHashStr("x", 0, id), layout.m_x);
            storage.SetInt(ImHashStr("y", 0, id), layout.m_y);
            storage.SetInt(ImHashStr("width", 0, id), layout.m_width);
            storage.SetInt(ImHashStr("height", 0, id), layout.m_height);
        }
    }

    bool begin_menu(const char* id, bool open, const menu_style& style)
    {
        const ImGuiWindow* menu = ImGui::FindWindowByName(id);
        if (!open)
        {
            for (int index = 0; index < GImGui->OpenPopupStack.Size; ++index)
            {
                const ImGuiWindow* popup = GImGui->OpenPopupStack[index].Window;
                if (popup && popup->ParentWindow && popup->ParentWindow->RootWindow == menu)
                {
                    ImGui::ClosePopupToLevel(index, false);
                    break;
                }
            }
            return false;
        }
        constexpr ImVec2     base_size = {660, 560};
        const ImGuiViewport* viewport  = ImGui::GetMainViewport();
        const ImVec2         work_size = ImFloor(viewport->WorkSize);
        if (work_size.x <= 0 || work_size.y <= 0)
        {
            return false;
        }
        const float fit_scale         = ImMin(work_size.x / base_size.x, work_size.y / base_size.y);
        g_frame.m_style               = style;
        g_frame.m_style.m_scale       = ImMin(ImMax(style.m_scale, 0.1f), fit_scale);
        g_frame.m_swap_source         = {};
        g_frame.m_swap_target         = {};
        g_frame.m_swap_source_hovered = false;
        g_frame.m_hovered_panel       = 0;
        const ImVec2 minimum_size     = ImFloor(base_size * g_frame.m_style.m_scale + ImVec2(0.5f, 0.5f));
        const ImVec2 maximum_size     = ImMin(work_size, ImFloor(point(1920, 1080) + ImVec2(0.5f, 0.5f)));
        ImGui::SetNextWindowPos(viewport->GetWorkCenter(), ImGuiCond_FirstUseEver, {0.5f, 0.5f});
        ImGui::SetNextWindowSize(minimum_size, ImGuiCond_FirstUseEver);
        if (menu)
        {
            const float old_scale  = menu->StateStorage.GetFloat(ImHashStr("layout_scale", 0, menu->ID), g_frame.m_style.m_scale);
            const int   revision   = menu->StateStorage.GetInt(ImHashStr("layout_revision", 0, menu->ID), style.m_layout_revision);
            const float old_width  = menu->StateStorage.GetFloat(ImHashStr("work_width", 0, menu->ID), work_size.x);
            const float old_height = menu->StateStorage.GetFloat(ImHashStr("work_height", 0, menu->ID), work_size.y);
            if (revision != style.m_layout_revision)
            {
                ImGui::SetNextWindowPos(viewport->GetWorkCenter(), ImGuiCond_Always, {0.5f, 0.5f});
                ImGui::SetNextWindowSize(minimum_size);
            }
            else if (old_scale != g_frame.m_style.m_scale || old_width != work_size.x || old_height != work_size.y)
            {
                const ImVec2 scaled_size = menu->SizeFull * (g_frame.m_style.m_scale / old_scale);
                const ImVec2 size        = ImClamp(ImFloor(scaled_size + ImVec2(0.5f, 0.5f)), minimum_size, maximum_size);
                ImGui::SetNextWindowPos(ImClamp(menu->Pos, viewport->WorkPos, viewport->WorkPos + work_size - size));
                ImGui::SetNextWindowSize(size);
            }
        }
        ImGui::SetNextWindowSizeConstraints(minimum_size, maximum_size);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, point(0, 6));
        ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings;
        if (style.m_lock_layout)
        {
            flags |= ImGuiWindowFlags_NoMove;
        }
        flags |= ImGuiWindowFlags_NoResize;
        if (!ImGui::Begin(id, nullptr, flags))
        {
            end_menu();
            return false;
        }
        ImGuiStorage* storage = ImGui::GetStateStorage();
        storage->SetInt(ImGui::GetID("layout_revision"), style.m_layout_revision);
        storage->SetFloat(ImGui::GetID("layout_scale"), g_frame.m_style.m_scale);
        storage->SetFloat(ImGui::GetID("work_width"), work_size.x);
        storage->SetFloat(ImGui::GetID("work_height"), work_size.y);
        const ImVec2 origin = ImGui::GetWindowPos();
        const ImVec2 size   = ImGui::GetWindowSize();
        if (!style.m_lock_layout)
        {
            bool held = false;
            hit("##menu_resize", origin + size - point(15, 15), point(15, 15), ImGuiButtonFlags_MouseButtonLeft, nullptr, &held);
            if (held && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
            {
                const ImVec2 available = ImClamp(viewport->WorkPos + work_size - origin, minimum_size, maximum_size);
                ImGui::SetWindowSize(ImClamp(ImGui::GetMousePos() - origin + point(1, 1), minimum_size, available));
            }
        }
        draw_border(origin, size);
        return true;
    }

    void end_menu()
    {
        if (g_frame.m_hovered_panel && !GImGui->HoveredId && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows))
        {
            ImGui::SetHoveredID(g_frame.m_hovered_panel);
        }
        const panel_slot& source = g_frame.m_swap_source;
        const panel_slot& target = g_frame.m_swap_target;
        if (source.m_id && target.m_id && !g_frame.m_swap_source_hovered && ImGui::IsMouseDragging(ImGuiMouseButton_Left))
        {
            ImGuiStorage& storage = *ImGui::GetStateStorage();
            store_panel_layout(storage, source.m_id, target.m_layout);
            store_panel_layout(storage, target.m_id, source.m_layout);
        }
        ImGui::End();
        ImGui::PopStyleVar(3);
    }

    static bool sidebar_tab(const sidebar_item& tab, int index, bool selected)
    {
        const ImVec2 origin    = ImGui::GetWindowPos();
        const float  top       = sidebar_top + sidebar_tab_height * static_cast<float>(index);
        const float  bottom    = top + sidebar_tab_height;
        const ImVec2 position  = origin + point(6, top);
        const ImVec2 size      = point(74, sidebar_tab_height);
        bool         hovered   = false;
        const bool   pressed   = hit(tab.m_id, position, size, ImGuiButtonFlags_PressedOnClick, &hovered);
        selected              |= pressed;
        if (!selected)
        {
            fill_sidebar_edge(origin, {6, top}, {79, bottom}, gray(12));
            fill_sidebar_edge(origin, {79, top}, {80, bottom}, gray(0));
            fill_sidebar_edge(origin, {80, top}, {81, bottom}, gray(40));
        }
        else
        {
            fill_sidebar_edge(origin, {6, top}, {81, top + 1}, gray(40));
            fill_sidebar_edge(origin, {6, top - 1}, {80, top}, gray(0));
            fill_sidebar_edge(origin, {6, bottom - 2}, {81, bottom - 1}, gray(40));
            fill_sidebar_edge(origin, {6, bottom - 1}, {80, bottom}, gray(0));
            fill_sidebar_edge(origin, {80, bottom - 1}, {81, bottom}, gray(40));
        }
        if (ImFont* font = g_frame.m_style.m_icon_font)
        {
            const float  font_size = px(36);
            ImFontBaked* baked     = font->GetFontBaked(font_size);
            if (const ImFontGlyph* glyph = baked->FindGlyphNoFallback(tab.m_glyph))
            {
                const ImVec2 glyph_center  = ImVec2(glyph->X0 + glyph->X1, glyph->Y0 + glyph->Y1) * (0.5f * font_size / baked->Size);
                const ImVec2 icon_position = ImFloor(position + size * 0.5f - glyph_center + ImVec2(0.5f, 0.5f));
                font->RenderChar(draw_list(), font_size, icon_position, gray(selected ? 210 : (hovered ? 140 : 90)), tab.m_glyph);
            }
        }
        return pressed;
    }

    void draw_pages(std::span<const sidebar_item> tabs, void (*draw_page)(int index, void* context), void* context)
    {
        if (tabs.empty())
        {
            return;
        }
        constexpr float duration     = 0.25f;
        const int       last_tab     = static_cast<int>(tabs.size()) - 1;
        ImGuiStorage&   storage      = *ImGui::GetStateStorage();
        const ImGuiID   current_id   = ImGui::GetID("##current_page");
        const ImGuiID   target_id    = ImGui::GetID("##target_page");
        const ImGuiID   requested_id = ImGui::GetID("##requested_page");
        const ImGuiID   elapsed_id   = ImGui::GetID("##page_elapsed");
        int             current      = ImClamp(storage.GetInt(current_id), 0, last_tab);
        int             target       = ImClamp(storage.GetInt(target_id, current), 0, last_tab);
        int             requested    = ImClamp(storage.GetInt(requested_id, target), 0, last_tab);
        float           elapsed      = storage.GetFloat(elapsed_id);
        for (int index = 0; index <= last_tab; ++index)
        {
            if (sidebar_tab(tabs[index], index, requested == index))
            {
                requested = index;
            }
        }
        const ImVec2 origin      = ImGui::GetWindowPos();
        const float  tabs_end    = sidebar_top + sidebar_tab_height * static_cast<float>(tabs.size());
        const float  sidebar_end = ImGui::GetWindowHeight() / g_frame.m_style.m_scale - 6;
        if (tabs_end < sidebar_end)
        {
            fill_sidebar_edge(origin, {6, tabs_end}, {79, sidebar_end}, gray(12));
            fill_sidebar_edge(origin, {80, tabs_end}, {81, sidebar_end}, gray(40));
            fill_sidebar_edge(origin, {79, tabs_end}, {80, sidebar_end}, gray(0));
        }
        if (current != target)
        {
            elapsed += ImGui::GetIO().DeltaTime;
            if (elapsed >= duration)
            {
                current = target;
            }
        }
        if (current == target && target != requested)
        {
            target  = requested;
            elapsed = 0;
        }
        storage.SetInt(current_id, current);
        storage.SetInt(target_id, target);
        storage.SetInt(requested_id, requested);
        storage.SetFloat(elapsed_id, elapsed);
        const auto render_page = [&](int index, float offset)
        {
            ImGui::PushID(index);
            g_frame.m_page_offset = offset;
            draw_page(index, context);
            ImGui::PopID();
        };
        const ImVec2 clip_min = origin + point(81, 10);
        const ImVec2 clip_max = origin + ImGui::GetWindowSize() - point(6, 6);
        ImGui::PushClipRect(clip_min, clip_max, true);
        if (current != target)
        {
            const float progress      = iam_eval_preset(iam_ease_out_quad, elapsed / duration);
            const float distance      = (clip_max.y - clip_min.y) * (target > current ? 1.0f : -1.0f);
            const float offset        = -progress * distance;
            g_frame.m_page_transition = true;
            ImGui::PushItemFlag(ImGuiItemFlags_Disabled, true);
            render_page(current, offset);
            render_page(target, offset + distance);
            ImGui::PopItemFlag();
            g_frame.m_page_transition = false;
        }
        else
        {
            render_page(current, 0);
        }
        g_frame.m_page_offset = 0;
        ImGui::PopClipRect();
    }

    bool begin_panel(const char* id, const char* title, panel_flags flags, const panel_layout& layout)
    {
        const ImGuiID panel_id = ImGui::GetID(id);
        ImGui::PushID(id);
        ImGuiStorage* storage     = ImGui::GetStateStorage();
        const ImGuiID revision_id = ImGui::GetID("revision");
        const int     revision    = g_frame.m_style.m_layout_revision;
        const bool    reset       = storage->GetInt(revision_id, -1) != revision;
        if (reset)
        {
            storage->SetInt(revision_id, revision);
        }
        panel_layout slot = layout;
        if (!reset)
        {
            slot.m_x      = storage->GetInt(ImGui::GetID("x"), layout.m_x);
            slot.m_y      = storage->GetInt(ImGui::GetID("y"), layout.m_y);
            slot.m_width  = storage->GetInt(ImGui::GetID("width"), layout.m_width);
            slot.m_height = storage->GetInt(ImGui::GetID("height"), layout.m_height);
        }
        const ImVec2 origin    = ImGui::GetWindowPos() + point(100, 30) + ImVec2(0, g_frame.m_page_offset);
        const ImVec2 available = ImGui::GetWindowSize() - point(124, 54);
        const ImVec2 minimum   = {available.x * 0.224f, available.y * 0.134f};
        const ImVec2 step      = {(available.x - minimum.x) / 9, (available.y - minimum.y) / 10};
        const ImVec2 position  = ImFloor(origin + ImVec2(slot.m_x * step.x, slot.m_y * step.y));
        const ImVec2 size      = ImFloor(minimum + ImVec2(slot.m_width * step.x, slot.m_height * step.y));
        const bool   swappable = (flags & panel_flags::swappable) != panel_flags::none;
        bool         swapping  = false;
        if (!g_frame.m_page_transition && ImGui::IsMouseHoveringRect(position - point(0, 7), position + size))
        {
            g_frame.m_hovered_panel = panel_id;
        }
        if (!g_frame.m_page_transition && !g_frame.m_style.m_lock_layout && !(ImGui::GetCurrentWindow()->Flags & ImGuiWindowFlags_NoInputs))
        {
            if (swappable)
            {
                hit("##title", position - point(0, 7), {size.x, px(24)}, ImGuiButtonFlags_MouseButtonLeft, nullptr, &swapping);
            }
            if (swapping)
            {
                g_frame.m_swap_source         = {panel_id, slot};
                g_frame.m_swap_source_hovered = ImGui::IsMouseHoveringRect(position, position + size);
            }
            else if (swappable && ImGui::IsMouseHoveringRect(position, position + size))
            {
                g_frame.m_swap_target = {panel_id, slot};
            }
        }
        if (reset)
        {
            store_panel_layout(*storage, panel_id, slot);
        }
        draw_panel(position, size, title, swapping);
        g_frame.m_panel           = {position, size, position.y + px(26)};
        constexpr float top_inset = 17;
        ImGui::SetNextWindowPos(position + point(2, top_inset));
        if (reset)
        {
            ImGui::SetNextWindowScroll({0, 0});
        }
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, point(20, 26 - top_inset));
        ImGuiWindowFlags child_flags  = ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoSavedSettings;
        child_flags                  |= ImGui::GetCurrentWindow()->Flags & ImGuiWindowFlags_NoInputs;
        if (g_frame.m_page_transition)
        {
            child_flags |= ImGuiWindowFlags_NoInputs;
        }
        const bool visible = ImGui::BeginChild("##contents", size - point(16, top_inset + 3), ImGuiChildFlags_AlwaysUseWindowPadding, child_flags);
        ImGui::PopStyleVar();
        if (!visible)
        {
            ImGui::EndChild();
            ImGui::PopID();
            return false;
        }
        return true;
    }

    void end_panel()
    {
        const ImVec2 position   = g_frame.m_panel.m_position;
        const ImVec2 size       = g_frame.m_panel.m_size;
        const float  scroll_max = ImGui::GetScrollMaxY();
        const float  scroll_y   = ImGui::GetScrollY();
        if (scroll_max <= 0)
        {
            ImGui::EndChild();
            ImGui::PopID();
            return;
        }
        ImGuiWindow*            content         = ImGui::GetCurrentWindow();
        const ImGuiWindow*      popup           = GImGui->OpenPopupStack.empty() ? nullptr : GImGui->OpenPopupStack.back().Window;
        const bool              combo_open      = popup && popup->ParentWindow && popup->ParentWindow->RootWindow == content->RootWindow && popup->StateStorage.GetBool(combo_popup_marker);
        const ImGuiHoveredFlags popup_flags     = combo_open ? ImGuiHoveredFlags_AllowWhenBlockedByPopup | ImGuiHoveredFlags_NoPopupHierarchy : 0;
        const bool              content_hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows | popup_flags);
        const ImVec2            clip_min        = content->InnerRect.Min;
        const ImVec2            clip_max        = content->InnerRect.Max;
        if (scroll_y > 0)
        {
            gradient(clip_min, {clip_max.x - clip_min.x, px(15)}, gray(23), gray(23, 0));
        }
        if (scroll_y < scroll_max)
        {
            gradient({clip_min.x, clip_max.y - px(15)}, {clip_max.x - clip_min.x, px(15)}, gray(23, 0), gray(23));
        }
        const ImVec2  rail        = position + ImVec2(size.x - px(7), px(1));
        const float   rail_height = size.y - px(2);
        const float   arrow_x     = rail.x - px(7);
        const ImRect& panel_clip  = content->ParentWindow->ClipRect;
        draw_list()->PushClipRect(panel_clip.Min, panel_clip.Max);
        if (scroll_y > 0)
        {
            equilateral_triangle({arrow_x, position.y + px(10)}, px(6), false, gray(157));
        }
        if (scroll_y < scroll_max)
        {
            equilateral_triangle({arrow_x, rail.y + rail_height - px(9)}, px(6), true, gray(157));
        }
        draw_list()->PopClipRect();
        ImGui::EndChild();
        const bool rail_hovered = ImGui::IsWindowHovered(popup_flags) && ImGui::IsMouseHoveringRect(rail, rail + ImVec2(px(6), rail_height));
        scrollbar(content, rail, rail_height, content_hovered || rail_hovered, combo_open);
        ImGui::PopID();
    }

    void scrollbar(ImGuiWindow* content, ImVec2 rail, float rail_height, bool wheel_hovered, bool combo_open)
    {
        const float  scroll_max    = content->ScrollMax.y;
        const float  scroll_y      = content->Scroll.y;
        const float  thumb_area    = rail_height - px(4);
        const float  thumb_height  = ImClamp(thumb_area * content->Size.y / (content->Size.y + scroll_max), ImMin(px(20), thumb_area), thumb_area);
        const float  travel        = thumb_area - thumb_height;
        const ImVec2 thumb         = rail + ImVec2(px(1), px(2) + travel * scroll_y / scroll_max);
        bool         hovered       = false;
        bool         held          = false;
        const bool   accepts_input = !g_frame.m_page_transition && !(ImGui::GetCurrentWindow()->Flags & ImGuiWindowFlags_NoInputs);
        if (travel > 0 && accepts_input)
        {
            ImGui::PushItemFlag(ImGuiItemFlags_NoWindowHoverableCheck, combo_open);
            ImGui::PushItemFlag(ImGuiItemFlags_NoFocus, combo_open);
            hit("##scroll_thumb", rail, {px(6), rail_height}, ImGuiButtonFlags_MouseButtonLeft, &hovered, &held);
            ImGui::PopItemFlag();
            ImGui::PopItemFlag();
            if (held && GImGui->ActiveIdIsJustActivated)
            {
                const float click_offset      = ImGui::GetMousePos().y - thumb.y;
                GImGui->ActiveIdClickOffset.y = click_offset >= 0 && click_offset < thumb_height ? click_offset : thumb_height / 2;
            }
        }
        if (held)
        {
            const float offset = ImGui::GetMousePos().y - GImGui->ActiveIdClickOffset.y - rail.y - px(2);
            ImGui::SetScrollY(content, ImSaturate(offset / travel) * scroll_max);
        }
        else if (accepts_input && wheel_hovered && ImGui::GetIO().MouseWheel != 0)
        {
            ImGui::SetScrollY(content, ImClamp(scroll_y - ImGui::GetIO().MouseWheel * px(20), 0.0f, scroll_max));
        }
        fill(rail, {px(6), rail_height}, gray(40));
        fill(thumb, {px(4), thumb_height}, gray(hovered || held ? 85 : 65));
    }

    float panel_width()
    {
        return g_frame.m_panel.m_size.x / g_frame.m_style.m_scale;
    }

    bool panel_tab(const char* glyph, float offset_x, float width, bool selected)
    {
        const ImVec2 position = g_frame.m_panel.m_position + point(offset_x, 0);
        const ImVec2 size     = {px(width), g_frame.m_panel.m_size.y};
        bool         hovered  = false;
        const bool   pressed  = hit(glyph, position, size, ImGuiButtonFlags_PressedOnClick, &hovered);
        ImFont*      font     = text_font(font_weight::bold);
        draw_text(position + (size - text_size(glyph, font, 32)) * 0.5f, glyph, gray(selected || pressed ? 210 : (hovered ? 140 : 90)), font, 32);
        return pressed;
    }
}
