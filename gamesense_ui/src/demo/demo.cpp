#include "demo.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include <imgui/imgui_internal.h>

#include "ui/config.h"

namespace demo
{
    namespace
    {
        constexpr ui::panel_flags layout_controls = ui::panel_flags::swappable;

        struct demo_state
        {
            ui::config_values        m_values              = {};
            ui::binding              m_menu_key            = {ImGuiKey_Insert};
            ImVec4                   m_menu_color          = ui::menu_style{}.m_accent;
            int                      m_weapon_tab          = 0;
            int                      m_layout_revision     = 0;
            bool                     m_open                = true;
            std::array<char, 64>     m_preset_name         = {};
            std::string              m_active_preset       = {};
            const char*              m_preset_error        = nullptr;
            std::vector<std::string> m_preset_names        = {};
            double                   m_next_preset_refresh = 0;
            int                      m_last_preset_frame   = -1;
        };

        void rage_page(ui::config_values& values)
        {
            const std::initializer_list<const char*> hitboxes = {"Head", "Chest", "Stomach", "Arms", "Legs", "Feet"};
            if (ui::begin_panel("rage_aimbot", "Aimbot", layout_controls))
            {
                ui::checkbox("Enabled", values.m_checks["rage_enabled"]);
                ui::key_bind("rage_enabled", values.m_bindings["rage_enabled"]);
                ui::single_select("Target selection", values.m_numbers["Target selection"], {"Highest damage", "Cycle", "Cycle (2x)", "Near crosshair", "Best hit chance"});
                ui::multi_select("Target hitbox", values.m_masks["Target hitbox"], hitboxes);
                ui::multi_select("Multi-point", values.m_masks["Multi-point"], hitboxes);
                if (values.m_masks["Multi-point"] != 0)
                {
                    ui::single_select("##multi_point_amount", values.m_numbers["##multi_point_amount"], {"Low", "Medium", "High"});
                    int& scale = values.m_numbers["Multi-point scale"];
                    ui::slider_int("Multi-point scale", scale, 24, 100, scale == 24 ? "Auto" : "%d%%");
                }
                ui::key_bind("multi_point", values.m_bindings["multi_point"]);
                ui::checkbox("Prefer safe point", values.m_checks["Prefer safe point"]);
                ui::label("Force safe point");
                ui::key_bind("force_safe_point", values.m_bindings["force_safe_point"]);
                ui::multi_select("Avoid unsafe hitboxes", values.m_masks["Avoid unsafe hitboxes"], hitboxes);
                ui::checkbox("Automatic fire", values.m_checks["Automatic fire"]);
                ui::checkbox("Automatic penetration", values.m_checks["Automatic penetration"]);
                ui::checkbox("Silent aim", values.m_checks["Silent aim"]);
                int& chance = values.m_numbers["Minimum hit chance"];
                ui::slider_int("Minimum hit chance", chance, 0, 100, chance == 0 ? "Off" : "%d%%");
                int& damage = values.m_numbers["Minimum damage"];
                ui::slider_int("Minimum damage", damage, 0, 126, damage == 0 ? "Auto" : (damage > 100 ? "HP+%d" : "%d"), damage > 100 ? 100 : 0);
                ui::checkbox("Automatic scope", values.m_checks["Automatic scope"]);
                ui::checkbox("Reduce aim step", values.m_checks["Reduce aim step"]);
                ui::slider_int("Maximum FOV", values.m_numbers["Maximum FOV"], 0, 180, "%d°");
                ui::checkbox("Log misses due to spread", values.m_checks["Log misses due to spread"]);
                ui::multi_select("Low FPS mitigations", values.m_masks["Low FPS mitigations"], {"Force low accuracy boost", "Disable multipoint: feet", "Disable multipoint: arms", "Disable multipoint: legs", "Disable hitbox: feet", "Force low multipoint", "Lower hit chance precision", "Limit targets per tick"});
                ui::end_panel();
            }
            if (ui::begin_panel("rage_other", "Other", layout_controls, {6, 0, 3, 10}))
            {
                ui::checkbox("Remove recoil", values.m_checks["Remove recoil"]);
                ui::single_select("Accuracy boost", values.m_numbers["Accuracy boost"], {"Low", "Medium", "High", "Maximum"});
                ui::checkbox("Delay shot", values.m_checks["Delay shot"]);
                ui::checkbox("Quick stop", values.m_checks["Quick stop"]);
                ui::key_bind("quick_stop", values.m_bindings["quick_stop"]);
                if (values.m_checks["Quick stop"])
                {
                    ui::multi_select("Quick stop options", values.m_masks["Quick stop options"], {"Early", "Slow motion", "Duck", "Fake duck", "Move between shots", "Ignore molotov", "Taser"});
                }
                ui::checkbox("Quick peek assist", values.m_checks["Quick peek assist"]);
                ui::key_bind("quick_peek", values.m_bindings["quick_peek"]);
                if (values.m_checks["Quick peek assist"])
                {
                    ui::multi_select("Quick peek assist mode", values.m_masks["Quick peek assist mode"], {"Retreat on shot", "Retreat on key release"});
                    ui::color_picker("quick_peek_color", values.m_colors["quick_peek_color"]);
                    int& distance = values.m_numbers["Quick peek assist distance"];
                    ui::slider_int("Quick peek assist distance", distance, 16, 200, distance == 200 ? "∞" : "%din");
                }
                if (ui::checkbox("Anti-aim correction", values.m_checks["Anti-aim correction"]))
                {
                    ui::label("Anti-aim correction override");
                    ui::key_bind("correction_override", values.m_bindings["correction_override"]);
                }
                if ((values.m_masks["Target hitbox"] & 6) != 0 && ui::checkbox("Prefer body aim", values.m_checks["Prefer body aim"]))
                {
                    ui::multi_select("Prefer body aim disablers", values.m_masks["Prefer body aim disablers"], {"Low inaccuray", "Target shot fired", "Target resolved", "Safe point headshot", "Low damage"});
                }
                ui::label("Force body aim");
                ui::key_bind("force_body_aim", values.m_bindings["force_body_aim"]);
                ui::checkbox("Force body aim on peek", values.m_checks["Force body aim on peek"]);
                ui::label("Duck peek assist");
                ui::key_bind("duck_peek", values.m_bindings["duck_peek"]);
                ui::checkbox("Double tap", values.m_checks["Double tap"], true);
                ui::key_bind("double_tap", values.m_bindings["double_tap"]);
                if (values.m_checks["Double tap"])
                {
                    ui::single_select("Double tap mode", values.m_numbers["Double tap mode"], {"Offensive", "Defensive"});
                    ui::slider_int("Double tap hit chance", values.m_numbers["Double tap hit chance"], 0, 100, "%d%%");
                    ui::slider_int("Double tap fake lag limit", values.m_numbers["Double tap fake lag limit"], 0, 10);
                    ui::multi_select("Double tap quick stop", values.m_masks["Double tap quick stop"], {"Slow motion", "Duck", "Move between shots"});
                }
                ui::end_panel();
            }
        }

        void angles_page(ui::config_values& values)
        {
            if (ui::begin_panel("angles", "Anti-aimbot angles", layout_controls))
            {
                ui::checkbox("Enabled", values.m_checks["angles_enabled"]);
                ui::single_select("Pitch", values.m_numbers["Pitch"], {"Off", "Default", "Up", "Down", "Minimal", "Random"});
                ui::single_select("Yaw base", values.m_numbers["Yaw base"], {"Local view", "At targets"});
                int& yaw = values.m_numbers["Yaw"];
                ui::single_select("Yaw", yaw, {"Off", "180", "Spin", "Static", "180 Z", "Crosshair"});
                if (yaw != 0)
                {
                    constexpr const char* offsets[] = {"##yaw_180", "##yaw_spin", "##yaw_static", "##yaw_180_z", "##yaw_crosshair"};
                    const char*           offset    = offsets[yaw - 1];
                    ui::slider_int(offset, values.m_numbers[offset], -180, 180, "%d°");
                    int& jitter = values.m_numbers["Yaw jitter"];
                    ui::single_select("Yaw jitter", jitter, {"Off", "Offset", "Center", "Random"});
                    if (jitter != 0)
                    {
                        ui::slider_int("a", values.m_numbers["a"], -180, 180, "%d°");
                    }
                }
                int& body_yaw = values.m_numbers["Body yaw"];
                ui::single_select("Body yaw", body_yaw, {"Off", "Opposite", "Jitter", "Static"});
                if (body_yaw >= 2)
                {
                    const char* offset = body_yaw == 2 ? "##body_jitter" : "##body_static";
                    ui::slider_int(offset, values.m_numbers[offset], -180, 180, "%d°");
                }
                if (body_yaw != 0)
                {
                    ui::checkbox("Freestanding body yaw", values.m_checks["Freestanding body yaw"]);
                    ui::slider_int("##fake_yaw_limit", values.m_numbers["##fake_yaw_limit"], 0, 60, "%d°");
                }
                ui::checkbox("Edge yaw", values.m_checks["Edge yaw"]);
                ui::key_bind("edge_yaw", values.m_bindings["edge_yaw"]);
                ui::multi_select("Freestanding", values.m_masks["Freestanding"], {"Default"});
                ui::end_panel();
            }
            if (ui::begin_panel("fake_lag", "Fake lag", layout_controls, {6, 0, 3, 5}))
            {
                ui::checkbox("Enabled", values.m_checks["lag_enabled"]);
                ui::key_bind("lag_enabled", values.m_bindings["lag_enabled"]);
                ui::single_select("Amount", values.m_numbers["Amount"], {"Dynamic", "Maximum", "Fluctuate"});
                ui::slider_int("Variance", values.m_numbers["Variance"], 0, 100, "%d%%");
                ui::slider_int("Limit", values.m_numbers["Limit"], 0, 15);
                ui::end_panel();
            }
            if (ui::begin_panel("angles_other", "Other", layout_controls, {6, 7, 3, 3}))
            {
                ui::checkbox("Slow motion", values.m_checks["Slow motion"]);
                ui::key_bind("slow_motion", values.m_bindings["slow_motion"]);
                ui::single_select("Slow motion type", values.m_numbers["Slow motion type"], {"Favor high speed", "Favor anti-aim"});
                ui::single_select("Leg movement", values.m_numbers["Leg movement"], {"Off", "Always slide", "Never slide"});
                ui::checkbox("On shot anti-aim", values.m_checks["On shot anti-aim"], true);
                ui::key_bind("on_shot", values.m_bindings["on_shot"]);
                ui::label("Fake peek", true);
                ui::key_bind("fake_peek", values.m_bindings["fake_peek"]);
                ui::end_panel();
            }
        }

        void empty_panel(const char* id, const char* title, const ui::panel_layout& layout = {})
        {
            if (ui::begin_panel(id, title, layout_controls, layout))
            {
                ui::end_panel();
            }
        }

        void weapon_page(int& active)
        {
            if (ui::begin_panel("weapon_types", "Weapon type", ui::panel_flags::none, {0, 0, 9, 0}))
            {
                constexpr const char* glyphs[] = {"A", "B", "C", "D", "E", "F"};
                constexpr float       margin   = 12;
                const float           width    = (ui::panel_width() - 2 * margin) / IM_ARRAYSIZE(glyphs);
                for (int index = 0; index < IM_ARRAYSIZE(glyphs); ++index)
                {
                    if (ui::panel_tab(glyphs[index], margin + width * static_cast<float>(index), width, index == active))
                    {
                        active = index;
                    }
                }
                ui::end_panel();
            }
            empty_panel("legit_aim", "Aimbot", {0, 2, 3, 8});
            empty_panel("legit_trigger", "Triggerbot", {6, 2, 3, 5});
            empty_panel("legit_other", "Other", {6, 9, 3, 1});
        }

        void visuals_page(ui::config_values& values)
        {
            if (ui::begin_panel("players_esp", "Player ESP", layout_controls, {0, 0, 3, 6}))
            {
                ui::label("Activation type");
                ui::key_bind("esp_activation", values.m_bindings["esp_activation"]);
                ui::checkbox("Teammates", values.m_checks["Teammates"]);
                ui::checkbox("Dormant", values.m_checks["Dormant"]);
                ui::checkbox("Bounding box", values.m_checks["Bounding box"]);
                ui::color_picker("box_color", values.m_colors["box_color"]);
                ui::checkbox("Health bar", values.m_checks["Health bar"]);
                ui::checkbox("Name", values.m_checks["Name"]);
                ui::color_picker("name_color", values.m_colors["name_color"]);
                ui::checkbox("Flags", values.m_checks["Flags"]);
                ui::end_panel();
            }
            empty_panel("colored_models", "Colored models", {0, 8, 3, 2});
            empty_panel("other_esp", "Other ESP", {6, 0, 3, 3});
            empty_panel("effects", "Effects", {6, 5, 3, 5});
        }

        void misc_page(demo_state& state)
        {
            ui::config_values& values = state.m_values;
            if (ui::begin_panel("combo_demo", "Dropdown demo", ui::panel_flags::none, {0, 0, 3, 1}))
            {
                const std::initializer_list<const char*> options = {"Option 1", "Option 2", "Option 3", "Option 4", "Option 5", "Option 6", "Option 7", "Option 8"};
                ui::single_select("Single select", values.m_numbers["Single select"], options);
                ui::multi_select("Multi select", values.m_masks["Multi select"], options);
                ui::label("Drag the panel scrollbar");
                ui::label("Scroll the list to see all 8 options");
                ui::end_panel();
            }
            empty_panel("movement", "Movement", {6, 0, 3, 4});
            if (ui::begin_panel("settings", "Settings", layout_controls, {6, 6, 3, 4}))
            {
                ui::label("Menu key");
                ui::key_bind("menu_key", state.m_menu_key, true);
                ui::label("Menu color");
                ui::color_picker("menu_color", state.m_menu_color);
                ui::single_select("DPI scale", values.m_numbers["DPI scale"], {"100%", "125%", "150%", "175%", "200%"});
                ui::checkbox("Anti-untrusted", values.m_checks["Anti-untrusted"]);
                ui::checkbox("Hide from OBS", values.m_checks["Hide from OBS"]);
                ui::checkbox("Low FPS warning", values.m_checks["Low FPS warning"]);
                ui::checkbox("Lock menu layout", values.m_checks["Lock menu layout"]);
                if (ui::button("Reset menu layout"))
                {
                    ++state.m_layout_revision;
                }
                if (ui::button("Unload"))
                {
                    state.m_open = false;
                }
                ui::end_panel();
            }
        }

        void presets_page(demo_state& state)
        {
            if (ui::begin_panel("presets", "Presets", layout_controls))
            {
                const int    frame = ImGui::GetFrameCount();
                const double time  = ImGui::GetTime();
                if (state.m_last_preset_frame != frame - 1 || time >= state.m_next_preset_refresh)
                {
                    state.m_preset_names = ui::list_configs();
                    std::erase_if(state.m_preset_names, [&state](const std::string& name)
                    { return name.size() >= state.m_preset_name.size(); });
                    std::sort(state.m_preset_names.begin(), state.m_preset_names.end());
                    state.m_next_preset_refresh = time + 1;
                }
                state.m_last_preset_frame = frame;
                if (ui::begin_listbox("preset_list"))
                {
                    ImGuiListClipper clipper = {};
                    clipper.Begin(static_cast<int>(state.m_preset_names.size()));
                    while (clipper.Step())
                    {
                        for (int index = clipper.DisplayStart; index < clipper.DisplayEnd; ++index)
                        {
                            const std::string& name = state.m_preset_names[index];
                            if (ui::selectable(name.c_str(), state.m_preset_name.data() == name, state.m_active_preset == name))
                            {
                                name.copy(state.m_preset_name.data(), name.size());
                                state.m_preset_name[name.size()] = '\0';
                            }
                        }
                    }
                    ui::end_listbox();
                }
                ui::input_text("##preset_name", state.m_preset_name.data(), state.m_preset_name.size());
                const std::string_view name = state.m_preset_name.data();
                if (ui::button("Load"))
                {
                    if (ui::load_config(name, state.m_values))
                    {
                        state.m_active_preset = name;
                        state.m_preset_error  = nullptr;
                    }
                    else
                    {
                        state.m_preset_error = "Could not load preset.";
                    }
                }
                if (ui::button("Save"))
                {
                    const bool saved     = ui::save_config(name, state.m_values);
                    state.m_preset_error = saved ? nullptr : "Could not save preset.";
                    if (saved)
                    {
                        state.m_next_preset_refresh = 0;
                    }
                }
                if (ui::button("Delete"))
                {
                    const bool removed   = ui::delete_config(name);
                    state.m_preset_error = removed ? nullptr : "Could not delete preset.";
                    if (removed)
                    {
                        state.m_next_preset_refresh = 0;
                        if (state.m_active_preset == name)
                        {
                            state.m_active_preset.clear();
                        }
                    }
                }
                if (ui::button("Reset"))
                {
                    state.m_values       = {};
                    state.m_preset_error = nullptr;
                }
                ui::button("Import from clipboard");
                ui::button("Export to clipboard");
                if (state.m_preset_error)
                {
                    ui::label(state.m_preset_error);
                }
                ui::end_panel();
            }
            empty_panel("lua", "Lua", {6, 0, 3, 10});
        }

        void draw_page(int index, void* context)
        {
            demo_state& state = *static_cast<demo_state*>(context);
            switch (index)
            {
                case 0:
                    rage_page(state.m_values);
                    break;
                case 1:
                    angles_page(state.m_values);
                    break;
                case 2:
                    weapon_page(state.m_weapon_tab);
                    break;
                case 3:
                    visuals_page(state.m_values);
                    break;
                case 4:
                    misc_page(state);
                    break;
                case 5:
                    presets_page(state);
                    break;
            }
        }
    }

    void draw(const std::array<ImFont*, static_cast<std::size_t>(ui::font_weight::count)>& fonts, float dpi_scale, ImFont* icon_font)
    {
        static demo_state state      = {};
        ImGuiKey&         toggle_key = state.m_menu_key.m_key;
        if (toggle_key < ImGuiKey_Tab || toggle_key >= ImGuiKey_GamepadStart)
        {
            toggle_key = ImGuiKey_Insert;
        }
        if (!ImGui::GetIO().WantTextInput && ImGui::IsKeyReleased(toggle_key, ImGuiKeyOwner_NoOwner))
        {
            state.m_open = !state.m_open;
        }

        const float          menu_scale = 1 + 0.25f * std::clamp(state.m_values.m_numbers["DPI scale"], 0, 4);
        const ui::menu_style style      = {fonts, state.m_menu_color, menu_scale * dpi_scale, state.m_values.m_checks["Lock menu layout"], state.m_layout_revision, icon_font};
        if (!ui::begin_menu("GameSense", state.m_open, style))
        {
            return;
        }

        constexpr ui::sidebar_item tabs[] = {
            {"A", 0xe62e}, // 地球
            {"B", 0xe60d}, // 可视
            {"C", 0xe679}, // 瞄准
            {"D", 0xe639}, // 用户
            {"E", 0xe64b}, // 杂项
            {"H", 0xe782}, // save-3-fill
        };
        ui::draw_pages(tabs, draw_page, &state);
        ui::end_menu();
    }

}
