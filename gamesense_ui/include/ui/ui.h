#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>

#include <imgui/imgui.h>

namespace ui
{
    enum class font_weight : std::size_t
    {
        regular,
        bold,
        light,
        count
    };

    enum class panel_flags : std::uint8_t
    {
        none      = 0,
        swappable = 1 << 0
    };

    enum class bind_mode : std::uint8_t
    {
        always_on  = 0,
        on_hotkey  = 1,
        toggle     = 2,
        off_hotkey = 3
    };

    struct menu_style
    {
        std::array<ImFont*, static_cast<std::size_t>(font_weight::count)> m_fonts           = {};
        ImVec4                                                            m_accent          = {163.0f / 255, 212.0f / 255, 31.0f / 255, 1};
        float                                                             m_scale           = 1;
        bool                                                              m_lock_layout     = false;
        int                                                               m_layout_revision = 0;
        ImFont*                                                           m_icon_font       = nullptr;
    };

    struct sidebar_item
    {
        const char* m_id    = nullptr;
        ImWchar     m_glyph = 0;
    };

    struct panel_layout
    {
        int m_x      = 0;
        int m_y      = 0;
        int m_width  = 3;
        int m_height = 10;
    };

    struct binding
    {
        ImGuiKey  m_key  = ImGuiKey_None;
        bind_mode m_mode = bind_mode::always_on;
    };

    constexpr panel_flags operator|(panel_flags left, panel_flags right)
    {
        return static_cast<panel_flags>(static_cast<std::uint8_t>(left) | static_cast<std::uint8_t>(right));
    }

    constexpr panel_flags operator&(panel_flags left, panel_flags right)
    {
        return static_cast<panel_flags>(static_cast<std::uint8_t>(left) & static_cast<std::uint8_t>(right));
    }

    bool  begin_menu(const char* id, bool open, const menu_style& style);
    void  end_menu();
    void  draw_pages(std::span<const sidebar_item> tabs, void (*draw_page)(int index, void* context), void* context);
    bool  begin_panel(const char* id, const char* title, panel_flags flags, const panel_layout& layout = {});
    void  end_panel();
    float panel_width();
    bool  panel_tab(const char* glyph, float offset_x, float width, bool selected);
    void  label(const char* text, bool highlighted = false);
    bool  checkbox(const char* text, bool& value, bool highlighted = false);
    bool  button(const char* text);
    bool  slider_int(const char* text, int& value, int minimum, int maximum, const char* format = "%d", int display_offset = 0);
    bool  slider_float(const char* text, float& value, float minimum, float maximum, const char* format = "%.2f", float step = 1);
    bool  single_select(const char* text, int& selection, std::initializer_list<const char*> options);
    bool  multi_select(const char* text, std::uint32_t& selection, std::initializer_list<const char*> options);
    bool  color_picker(const char* id, ImVec4& color);
    bool  key_bind(const char* id, binding& value, bool keyboard_only = false);
    bool  begin_listbox(const char* id);
    bool  selectable(const char* text, bool selected, bool active = false);
    void  end_listbox();
    bool  input_text(const char* id, char* buffer, std::size_t capacity);
}
