#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <format>
#include <fstream>
#include <initializer_list>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <ImAnim/im_anim.h>
#include <imgui/imgui.h>
#include <imgui/imgui_internal.h>

#include "../src/demo/demo.h"
#include "ui/config.h"
#include "ui/ui.h"

namespace
{
    struct item
    {
        ImGuiID m_id     = 0;
        ImRect  m_bounds = {};
    };

    std::vector<item>  g_items           = {};
    const ImGuiWindow* g_counted_window  = nullptr;
    int                g_submitted_items = 0;
}

void ImGuiTestEngineHook_ItemAdd(ImGuiContext* context, ImGuiID id, const ImRect& bounds, const ImGuiLastItemData* item_data)
{
    if (id != 0 && item_data && bounds.Overlaps(context->CurrentWindow->ClipRect))
    {
        g_items.push_back({id, bounds});
    }
    if (id != 0 && item_data && context->CurrentWindow == g_counted_window)
    {
        ++g_submitted_items;
    }
}

void ImGuiTestEngineHook_ItemInfo(ImGuiContext*, ImGuiID, const char*, ImGuiItemStatusFlags)
{
}
void ImGuiTestEngineHook_Log(ImGuiContext*, const char*, ...)
{
}
const char* ImGuiTestEngine_FindItemDebugLabel(ImGuiContext*, ImGuiID)
{
    return nullptr;
}

namespace
{
    using clock_type = std::chrono::steady_clock;
    using font_array = std::array<ImFont*, static_cast<std::size_t>(ui::font_role::count)>;

    void require(bool condition, const char* message)
    {
        if (!condition)
        {
            throw std::runtime_error(message);
        }
    }

    class frames
    {
    public:
        frames()
        {
            ImGui::CreateContext();
            ImGuiIO& io                                                = ImGui::GetIO();
            io.IniFilename                                             = nullptr;
            io.DisplaySize                                             = {1280, 800};
            io.BackendFlags                                           |= ImGuiBackendFlags_RendererHasTextures;
            GImGui->TestEngineHookItems                                = true;
            ImFont* default_font                                       = io.Fonts->AddFontDefault();
            m_fonts[static_cast<std::size_t>(ui::font_role::regular)]  = default_font;
            m_fonts[static_cast<std::size_t>(ui::font_role::bold)]     = default_font;
            m_fonts[static_cast<std::size_t>(ui::font_role::light)]    = default_font;
        }

        ~frames()
        {
            g_counted_window = nullptr;
            iam_clip_shutdown();
            iam_pool_clear();
            ImGui::DestroyContext();
        }

        template <typename draw_type>
        void run(const draw_type& draw, int count = 1) const
        {
            ImGuiIO& io  = ImGui::GetIO();
            io.DeltaTime = 1.0f / 60;
            for (int index = 0; index < count; ++index)
            {
                g_items.clear();
                ImGui::NewFrame();
                iam_update_begin_frame();
                iam_clip_update(io.DeltaTime);
                draw();
                ImGui::Render();
                for (ImTextureData* texture : *ImGui::GetDrawData()->Textures)
                {
                    if (texture->Status == ImTextureStatus_WantCreate)
                    {
                        texture->SetTexID(texture->UniqueID);
                        texture->SetStatus(ImTextureStatus_OK);
                    }
                    else if (texture->Status == ImTextureStatus_WantUpdates)
                    {
                        texture->SetStatus(ImTextureStatus_OK);
                    }
                    else if (texture->Status == ImTextureStatus_WantDestroy)
                    {
                        texture->SetTexID(ImTextureID_Invalid);
                        texture->SetStatus(ImTextureStatus_Destroyed);
                    }
                }
            }
        }

        template <typename draw_type>
        void click(const draw_type& draw, ImVec2 position, int button = 0) const
        {
            ImGui::GetIO().AddMousePosEvent(position.x, position.y);
            run(draw);
            ImGui::GetIO().AddMouseButtonEvent(button, true);
            run(draw);
            ImGui::GetIO().AddMouseButtonEvent(button, false);
            run(draw);
        }

        template <typename draw_type>
        void press_key(const draw_type& draw, ImGuiKey key) const
        {
            ImGui::GetIO().AddKeyEvent(key, true);
            run(draw);
            ImGui::GetIO().AddKeyEvent(key, false);
            run(draw);
        }

        font_array m_fonts = {};
    };

    ImGuiWindow* find_window(const char* name)
    {
        ImGuiWindow* window = ImGui::FindWindowByName(name);
        require(window != nullptr, "expected window was not submitted");
        return window;
    }

    std::optional<ImRect> find_item(ImGuiID id)
    {
        for (const item& candidate : g_items)
        {
            if (candidate.m_id == id)
            {
                return candidate.m_bounds;
            }
        }
        return {};
    }

    ImRect item_bounds(ImGuiID id)
    {
        const std::optional<ImRect> result = find_item(id);
        require(result.has_value(), "expected item was not visible");
        return *result;
    }

    ImGuiWindow* item_window(const char* root_name, const char* path)
    {
        const ImGuiWindow* root = find_window(root_name);
        for (ImGuiWindow* window : GImGui->Windows)
        {
            if (window->RootWindow == root && std::string(window->Name).find(path) != std::string::npos && window->Active)
            {
                return window;
            }
        }
        throw std::runtime_error(std::format("could not find active window with path {}", path));
    }

    void write_preset(const std::string& name, const char* json)
    {
        std::ofstream file(std::filesystem::path("configs") / (name + ".json"));
        file << json;
        file.close();
        require(static_cast<bool>(file), "could not write preset fixture");
    }

    void test_menu_mouse_key()
    {
        write_preset("legacy_mouse", std::format(R"({{"checks":{{}},"numbers":{{}},"masks":{{}},"bindings":{{"menu_key":{{"key":{},"mode":0}}}},"colors":{{}}}})", static_cast<int>(ImGuiKey_MouseLeft)).c_str());
        const frames app;
        const auto   draw = [&]
        {
            demo::draw(app.m_fonts, 1);
        };
        app.run(draw, 10);
        ImGuiWindow* menu = find_window("GameSense");
        app.click(draw, item_bounds(menu->GetID("H")).GetCenter());
        app.run(draw, 20);
        ImGuiWindow* presets = item_window("GameSense", "preset_list");
        app.click(draw, item_bounds(presets->GetID("legacy_mouse")).GetCenter());
        app.click(draw, item_bounds(presets->ParentWindow->GetID("Load")).GetCenter());
        app.press_key(draw, ImGuiKey_Insert);
        require(!menu->Active, "legacy mouse binding did not fall back to Insert");
        app.press_key(draw, ImGuiKey_Insert);
        require(menu->Active, "fallback key did not reopen the menu on release");
        app.click(draw, item_bounds(menu->GetID("E")).GetCenter());
        app.run(draw, 20);

        const int         page_index  = 4;
        const ImGuiID     page_seed   = ImHashData(&page_index, sizeof(page_index), menu->ID);
        const ImGuiID     settings_id = ImHashStr("settings", 0, page_seed);
        const std::string suffix      = std::format("_{:08X}", ImHashStr("##contents", 0, settings_id));
        ImGuiWindow*      child       = item_window("GameSense", suffix.c_str());
        const ImGuiID     reset       = child->GetID("Reset menu layout");
        const ImVec2      center      = item_bounds(reset).GetCenter();
        app.click(draw, center);
        app.run(draw);
        const ImGuiID revision = menu->GetID("layout_revision");
        require(menu->StateStorage.GetInt(revision) == 1, "control click did not reset layout with the default key");

        const ImGuiID bind_seed = child->GetID("menu_key");
        const ImGuiID capture   = ImHashStr("##capture", 0, bind_seed);
        const ImVec2  blank     = menu->Pos + ImVec2(90, 20);
        app.click(draw, item_bounds(ImHashStr("##binding", 0, bind_seed)).GetCenter());
        require(ImGui::GetActiveID() == capture, "binding did not enter capture mode");
        app.click(draw, blank);
        require(ImGui::GetActiveID() == capture && menu->Active, "menu accepted a mouse key during capture");
        app.press_key(draw, ImGuiKey_F8);
        require(ImGui::GetActiveID() != capture && menu->Active, "releasing the captured key toggled the menu or left capture active");
        app.press_key(draw, ImGuiKey_Insert);
        require(menu->Active, "previous binding still toggled the menu");
        app.press_key(draw, ImGuiKey_F8);
        require(!menu->Active, "new keyboard binding did not hide the menu on release");
        app.press_key(draw, ImGuiKey_F8);
        require(menu->Active, "new keyboard binding did not reopen the menu on release");
        app.click(draw, center);
        app.run(draw);
        require(menu->Active && menu->StateStorage.GetInt(revision) == 2, "reset click did not complete while leaving the menu open");
        std::puts("[pass] menu toggles immediately and rebinding does not trigger the shortcut");
    }

    void test_dpi()
    {
        const frames   app;
        ui::menu_style style = {.m_fonts = app.m_fonts};
        const auto     draw  = [&]
        {
            if (ui::begin_menu("DPI", true, style))
            {
                ui::end_menu();
            }
        };
        app.run(draw, 10);
        ImGuiWindow* menu = find_window("DPI");
        require(menu->Size.x == 660 && menu->Size.y == 560, "100% DPI control has unexpected menu size");
        style.m_scale = 2;
        app.run(draw, 2);
        const auto check_fit = [&]
        {
            const ImVec2 viewport = ImGui::GetIO().DisplaySize;
            require(ImRect(ImVec2(0, 0), viewport).Contains(menu->Rect()), "menu extends beyond the viewport");
            require(find_item(menu->GetID("##menu_resize")).has_value(), "resize grip is out of reach");
        };
        check_fit();
        ImGui::GetIO().DisplaySize = {600, 500};
        app.run(draw, 2);
        check_fit();
        ImGui::GetIO().DisplaySize = {1600, 1200};
        app.run(draw, 2);
        check_fit();
        require(menu->Size.x == 1320 && menu->Size.y == 1120, "requested DPI did not return once the viewport had space");
        std::puts("[pass] menu and resize grip fit after scaling and resizing the viewport");
    }

    void test_popup()
    {
        const frames         app;
        const ui::menu_style style     = {.m_fonts = app.m_fonts};
        int                  selection = 0;
        ImGuiID              preview   = 0;
        ImGuiID              option    = 0;
        const auto           draw      = [&]
        {
            if (ui::begin_menu("Popup", true, style))
            {
                if (ui::begin_panel("panel", "Panel", ui::panel_flags::none, {0, 8, 3, 2}))
                {
                    ImGui::PushID("Combo");
                    preview = ImGui::GetID("##preview");
                    ImGui::PopID();
                    ui::single_select("Combo", selection, {"First", "Second", "Third", "Fourth", "Fifth", "Sixth"});
                    ui::end_panel();
                }
                ui::end_menu();
            }
        };
        const auto open_sixth = [&]
        {
            app.click(draw, item_bounds(preview).GetCenter());
            app.run(draw, 2);
            require(!GImGui->OpenPopupStack.empty(), "combo popup did not open");
            const ImGuiWindow* popup  = GImGui->OpenPopupStack.back().Window;
            const int          index  = 5;
            const ImGuiID      row_id = ImHashData(&index, sizeof(index), popup->ID);
            option                    = ImHashStr("Sixth", 0, row_id);
            return popup;
        };
        app.run(draw, 10);
        ImGui::SetWindowPos("Popup", {200, 80});
        app.run(draw, 2);
        open_sixth();
        app.click(draw, item_bounds(option).GetCenter());
        require(selection == 5, "control click did not select sixth option away from viewport edge");

        selection               = 0;
        const ImGuiWindow* menu = find_window("Popup");
        const float        y    = menu->Pos.y + 750 - item_bounds(preview).GetCenter().y;
        ImGui::SetWindowPos("Popup", {200, y});
        app.run(draw, 2);
        const ImRect trigger = item_bounds(preview);
        require(trigger.Max.y < 800, "edge fixture must leave the trigger fully visible");
        const ImGuiWindow* popup = open_sixth();
        require(popup->Rect().Max.y <= trigger.Min.y && popup->Rect().Min.y >= 0, "edge popup did not flip above the trigger");
        app.click(draw, item_bounds(option).GetCenter());
        require(selection == 5, "last option is unreachable after the popup flipped");
        std::puts("[pass] edge popup flips above the trigger and its last option is clickable");
    }

    void test_mask()
    {
        write_preset("mask", R"({"checks":{},"numbers":{},"masks":{"Multi-point":64},"bindings":{},"colors":{}})");
        ui::config_values values = {};
        require(ui::load_config("mask", values), "mask preset did not load");
        std::uint32_t&       selection = values.m_masks.at("Multi-point");
        const frames         app;
        const ui::menu_style style   = {.m_fonts = app.m_fonts};
        ImGuiID              preview = 0;
        bool                 changed = false;
        const auto           draw    = [&]
        {
            if (ui::begin_menu("Mask", true, style))
            {
                if (ui::begin_panel("panel", "Panel", ui::panel_flags::none))
                {
                    ImGui::PushID("Multi-point");
                    preview = ImGui::GetID("##preview");
                    ImGui::PopID();
                    changed = ui::multi_select("Multi-point", selection, {"Head", "Chest", "Stomach", "Arms", "Legs", "Feet"});
                    ui::end_panel();
                }
                ui::end_menu();
            }
        };
        app.run(draw, 10);
        require(selection == 0, "unknown mask bit survived rendering");
        app.click(draw, item_bounds(preview).GetCenter());
        app.run(draw, 2);
        require(!GImGui->OpenPopupStack.empty(), "mask combo did not open");
        const ImGuiWindow* popup   = GImGui->OpenPopupStack.back().Window;
        const int          first   = 0;
        const ImGuiID      row_id  = ImHashData(&first, sizeof(first), popup->ID);
        const ImVec2       control = item_bounds(ImHashStr("Head", 0, row_id)).GetCenter();
        app.click(draw, control);
        require(changed && selection == 1, "first option did not set its bit");
        app.click(draw, control);
        require(changed && selection == 0, "clearing the first option left an unknown bit");
        require(ui::delete_config("mask"), "could not remove mask fixture");
        std::puts("[pass] Multi-point discards unknown mask bits and keeps working after a preset load");
    }

    void test_slider()
    {
        const frames         app;
        const ui::menu_style style   = {.m_fonts = app.m_fonts};
        constexpr int        maximum = std::numeric_limits<int>::max();
        int                  minimum = 0;
        int                  limit   = 100;
        int                  value   = 0;
        ImGuiID              bar     = 0;
        ImGuiID              plus    = 0;
        const auto           draw    = [&]
        {
            if (ui::begin_menu("Slider", true, style))
            {
                if (ui::begin_panel("panel", "Panel", ui::panel_flags::none))
                {
                    ImGui::PushID("Range");
                    bar  = ImGui::GetID("##bar");
                    plus = ImGui::GetID("##plus");
                    ImGui::PopID();
                    ui::slider_int("Range", value, minimum, limit);
                    ui::end_panel();
                }
                ui::end_menu();
            }
        };
        app.run(draw, 10);
        const ImRect bounds = item_bounds(bar);
        const ImVec2 middle = bounds.GetCenter();
        const ImVec2 beyond = {bounds.Max.x + 5, middle.y};
        const auto   drag   = [&]
        {
            ImGuiIO& io = ImGui::GetIO();
            io.AddMousePosEvent(middle.x, middle.y);
            app.run(draw);
            io.AddMouseButtonEvent(0, true);
            app.run(draw);
            io.AddMousePosEvent(beyond.x, beyond.y);
            app.run(draw);
            const int dragged = value;
            io.AddMouseButtonEvent(0, false);
            app.run(draw);
            return dragged;
        };
        require(drag() == 100, "control slider did not reach a normal maximum");
        limit             = maximum;
        const int dragged = drag();
        require(dragged == maximum, "right endpoint did not reach INT_MAX");
        value = maximum;
        app.click(draw, item_bounds(plus).GetCenter());
        require(value == maximum, "increment at INT_MAX did not stay at the upper bound");

        minimum = std::numeric_limits<int>::min();
        app.click(draw, middle);
        require(value >= -1 && value <= 1, "full-width slider midpoint is not approximately zero");
        std::puts("[pass] integer slider preserves endpoints and interpolates across the full int range");
    }

    void test_presets_and_list_cost()
    {
        const frames app;
        const auto   draw = [&]
        {
            demo::draw(app.m_fonts, 1);
        };
        app.run(draw, 10);
        ImGuiWindow* menu = find_window("GameSense");
        app.click(draw, item_bounds(menu->GetID("H")).GetCenter());
        app.run(draw, 20);
        ImGuiWindow*  list = item_window("GameSense", "preset_list");
        const ImGuiID live = list->GetID("external");
        require(!find_item(live), "external fixture already existed");
        constexpr const char* empty_preset = R"({"checks":{},"numbers":{},"masks":{},"bindings":{},"colors":{}})";
        write_preset("external", empty_preset);
        app.run(draw);
        require(!find_item(live), "the presets page rescanned the directory on the next idle frame");
        app.run(draw, 65);
        require(find_item(live).has_value(), "an external file did not appear after periodic refresh");
        app.click(draw, item_bounds(live).GetCenter());
        app.click(draw, item_bounds(list->ParentWindow->GetID("Delete")).GetCenter());
        app.run(draw);
        require(!find_item(live), "deleting a preset did not invalidate the cache");
        app.click(draw, item_bounds(list->ParentWindow->GetID("Save")).GetCenter());
        app.run(draw);
        require(find_item(live).has_value(), "saving a preset did not invalidate the cache");
        require(ui::delete_config("external"), "could not delete external fixture");
        app.run(draw);
        require(find_item(live).has_value(), "an external deletion bypassed the refresh interval");
        app.run(draw, 65);
        require(!find_item(live), "an external deletion did not appear after periodic refresh");

        constexpr int sample_frames = 120;
        constexpr int entries       = 1000;
        for (int index = 0; index < entries; ++index)
        {
            write_preset(std::format("preset_{:04}", index), empty_preset);
        }
        const std::vector<std::string> names = ui::list_configs();
        require(names.size() == entries, "benchmark fixture has the wrong number of presets");
        app.run(draw, 65);
        g_counted_window  = list;
        g_submitted_items = 0;
        app.run(draw, 10);
        require(g_submitted_items > 0 && g_submitted_items < 160, "the production list submitted more than its visible rows");
        ImGui::SetScrollY(list, list->ScrollMax.y);
        app.run(draw, 2);
        require(find_item(list->GetID("preset_0999")).has_value(), "last preset was not visible at the production list's scroll limit");
        g_counted_window                        = nullptr;
        std::size_t                  scan_count = 0;
        const clock_type::time_point scan_start = clock_type::now();
        for (int frame = 0; frame < sample_frames; ++frame)
        {
            scan_count += ui::list_configs().size();
        }
        const double scan_ms = std::chrono::duration<double, std::milli>(clock_type::now() - scan_start).count() / sample_frames;
        require(scan_count == names.size() * sample_frames, "directory scan lost entries");
        std::printf("[pass] presets refresh after Save/Delete and on the periodic scan; %d entries, list_configs %.3f ms/call over %d calls\n", entries, scan_ms, sample_frames);

        bool       clip      = false;
        int        submitted = 0;
        const auto draw_list = [&]
        {
            const ui::menu_style style = {.m_fonts = app.m_fonts};
            if (ui::begin_menu("List cost", true, style))
            {
                if (ui::begin_panel("panel", "Presets", ui::panel_flags::none))
                {
                    if (ui::begin_listbox("list"))
                    {
                        if (clip)
                        {
                            ImGuiListClipper clipper;
                            clipper.Begin(entries, 16);
                            while (clipper.Step())
                            {
                                for (int index = clipper.DisplayStart; index < clipper.DisplayEnd; ++index)
                                {
                                    ui::selectable(names[index].c_str(), false);
                                    ++submitted;
                                }
                            }
                        }
                        else
                        {
                            for (const std::string& name : names)
                            {
                                ui::selectable(name.c_str(), false);
                                ++submitted;
                            }
                        }
                        ui::end_listbox();
                        ImGui::Dummy({0, 0});
                    }
                    ui::end_panel();
                }
                ui::end_menu();
            }
        };
        app.run(draw_list, 10);
        ImGuiWindow* test_list           = item_window("List cost", "/list_");
        const float  original_scroll_max = test_list->ScrollMax.y;
        GImGui->TestEngineHookItems      = false;
        submitted                        = 0;
        clock_type::time_point start     = clock_type::now();
        app.run(draw_list, sample_frames);
        const double full_ms = std::chrono::duration<double, std::milli>(clock_type::now() - start).count() / sample_frames;
        require(submitted == entries * sample_frames, "full list did not submit all rows");

        clip = true;
        app.run(draw_list, 5);
        submitted = 0;
        start     = clock_type::now();
        app.run(draw_list, sample_frames);
        const double clipped_ms = std::chrono::duration<double, std::milli>(clock_type::now() - start).count() / sample_frames;
        require(submitted < 16 * sample_frames && test_list->ScrollMax.y == original_scroll_max, "clipper did not reduce submissions while preserving scroll range");
        std::printf("[confirmed] list experiment: %d vs %.1f rows/frame, %.3f vs %.3f ms/frame, scroll range %.0f px\n", entries, static_cast<double>(submitted) / sample_frames, full_ms, clipped_ms, original_scroll_max);

        GImGui->TestEngineHookItems = true;
        ImGui::SetScrollY(test_list, original_scroll_max);
        app.run(draw_list, 2);
        require(find_item(test_list->GetID(names.back().c_str())).has_value(), "last entry was not visible at the clipped list's scroll limit");
    }

    void test_checkbox_binding_overlap()
    {
        frames  app;
        ImFont* light = ImGui::GetIO().Fonts->AddFontFromFileTTF("MapleMono-NF-CN-Light.ttf");
        require(light != nullptr, "could not load the production shortcut font");
        app.m_fonts[static_cast<std::size_t>(ui::font_role::light)]   = light;
        ui::menu_style   style                                        = {.m_fonts = app.m_fonts};
        ui::panel_layout layout                                       = {};
        bool             enabled                                      = false;
        ui::binding      binding                                      = {};
        ImGuiID          checkbox_id                                  = 0;
        ImGuiID          binding_id                                   = 0;
        ImGuiID          capture_id                                   = 0;
        const auto       draw                                         = [&]
        {
            if (ui::begin_menu("Inline binding", true, style))
            {
                if (ui::begin_panel("rage_aimbot", "Aimbot", ui::panel_flags::swappable, layout))
                {
                    const char* label          = layout.m_width == 3 ? "Enabled" : "Enable the optional controls in this panel";
                    checkbox_id                = ImGui::GetID(label);
                    const ImGuiID binding_seed = ImGui::GetID("rage_enabled");
                    binding_id                 = ImHashStr("##binding", 0, binding_seed);
                    capture_id                 = ImHashStr("##capture", 0, binding_seed);
                    ui::checkbox(label, enabled);
                    ui::key_bind("rage_enabled", binding);
                    ui::end_panel();
                }
                ui::end_menu();
            }
        };
        app.run(draw, 10);
        app.click(draw, item_bounds(binding_id).GetCenter());
        require(ImGui::GetActiveID() == capture_id && !enabled, "short binding control did not enter capture independently");
        app.press_key(draw, ImGuiKey_KeypadSubtract);
        require(binding.m_key == ImGuiKey_KeypadSubtract, "fixture could not bind KeypadSubtract");

        const ImRect default_checkbox = item_bounds(checkbox_id);
        const ImRect default_shortcut = item_bounds(binding_id);
        const float  default_gap      = default_shortcut.Min.x - default_checkbox.Max.x;
        std::printf("[measurement] default panel: KeypadSubtract shortcut is %.2f px wide, horizontal gap to checkbox is %.2f px\n", default_shortcut.GetWidth(), default_gap);
        require(default_gap >= 0, "shortcut overlaps checkbox at default width");
        app.click(draw, {default_shortcut.Min.x + 1, default_shortcut.GetCenter().y});
        require(!enabled && ImGui::GetActiveID() == capture_id, "default layout should allow clicking the left side of the shortcut");
        app.press_key(draw, ImGuiKey_KeypadSubtract);

        layout.m_width = 2;
        ++style.m_layout_revision;
        app.run(draw, 3);

        const ImRect checkbox = item_bounds(checkbox_id);
        const ImRect shortcut = item_bounds(binding_id);
        require(!checkbox.Overlaps(shortcut), "shortcut overlaps checkbox in a narrow panel");
        app.click(draw, {shortcut.Min.x + 1, shortcut.GetCenter().y});
        require(!enabled && ImGui::GetActiveID() == capture_id, "left side of a narrow shortcut did not enter capture independently");
        app.press_key(draw, ImGuiKey_KeypadSubtract);
        app.click(draw, checkbox.GetCenter());
        require(enabled && ImGui::GetActiveID() != capture_id, "checkbox did not toggle independently");
        std::puts("[pass] checkbox and long shortcut remain independently clickable at default and narrow widths");
    }

    void test_listbox_at_panel_end()
    {
        const frames         app;
        const ui::menu_style style                       = {.m_fonts = app.m_fonts};
        int                  cursor_errors               = 0;
        int                  other_errors                = 0;
        bool                 add_trailing_item           = true;
        bool                 list_visible                = false;
        ImGui::GetIO().ConfigErrorRecoveryEnableAssert   = false;
        ImGui::GetIO().ConfigErrorRecoveryEnableDebugLog = false;
        ImGui::GetIO().ConfigErrorRecoveryEnableTooltip  = false;
        auto capture_error                               = [&cursor_errors, &other_errors](std::string_view message)
        {
            if (message.find("SetCursorPos()/SetCursorScreenPos() to extend window/parent boundaries") != std::string_view::npos)
            {
                ++cursor_errors;
            }
            else
            {
                ++other_errors;
            }
        };
        GImGui->ErrorCallbackUserData = &capture_error;
        GImGui->ErrorCallback         = [](ImGuiContext*, void* user_data, const char* message)
        {
            (*static_cast<const decltype(capture_error)*>(user_data))(message);
        };
        const auto draw = [&]
        {
            if (ui::begin_menu("Listbox at panel end", true, style))
            {
                if (ui::begin_panel("panel", "Panel", ui::panel_flags::none))
                {
                    list_visible = ui::begin_listbox("list");
                    if (list_visible)
                    {
                        ui::selectable("Entry", false);
                        ui::end_listbox();
                        if (add_trailing_item)
                        {
                            ImGui::Dummy({0, 0});
                        }
                    }
                    ui::end_panel();
                }
                ui::end_menu();
            }
        };
        app.run(draw, 10);
        require(list_visible && cursor_errors == 0 && other_errors == 0, "listbox control with a trailing item failed");
        add_trailing_item = false;
        app.run(draw, 5);
        require(list_visible && cursor_errors == 0 && other_errors == 0, "listbox at end of panel produced a layout error");
        std::puts("[pass] listbox can end a panel without an ImGui layout error");
    }

    void test_config_save_load_validation()
    {
        constexpr std::string_view name  = "review_round_trip";
        ui::config_values          valid = {};
        valid.m_colors["color"]          = {0.5f, 0, 0, 1};
        valid.m_bindings["binding"]      = {ImGuiKey_F8, ui::bind_mode::toggle};
        ui::config_values loaded         = {};
        require(ui::save_config(name, valid) && ui::load_config(name, loaded), "valid preset did not round trip");
        require(loaded.m_colors.at("color").x == 0.5f && loaded.m_bindings.at("binding").m_key == ImGuiKey_F8, "valid preset returned different values");

        const auto require_rejected = [&](const ui::config_values& invalid, const char* message)
        {
            require(!ui::save_config(name, invalid), message);
            loaded = {};
            require(ui::load_config(name, loaded), "a rejected save left an unreadable preset");
            require(loaded.m_colors.at("color").x == 0.5f && loaded.m_bindings.at("binding").m_mode == ui::bind_mode::toggle, "a rejected save changed the existing preset");
        };
        ui::config_values invalid      = valid;
        invalid.m_colors.at("color").x = 1.1f;
        require_rejected(invalid, "out-of-range color was accepted");
        invalid.m_colors.at("color").x = std::numeric_limits<float>::quiet_NaN();
        require_rejected(invalid, "non-finite color was accepted");
        invalid                                = valid;
        invalid.m_bindings.at("binding").m_key = ImGuiKey_NamedKey_END;
        require_rejected(invalid, "out-of-range key was accepted");
        invalid                                 = valid;
        invalid.m_bindings.at("binding").m_mode = static_cast<ui::bind_mode>(4);
        require_rejected(invalid, "invalid bind mode was accepted");
        invalid                  = valid;
        invalid.m_checks["\xff"] = true;
        require_rejected(invalid, "invalid UTF-8 key was accepted");
        require(ui::delete_config(name), "could not remove the round-trip fixture");
        std::puts("[pass] invalid colors, bindings and UTF-8 are rejected before replacing a preset");
    }

    void test_offscreen_widget_cost()
    {
        const frames         app;
        const ui::menu_style style                     = {.m_fonts = app.m_fonts};
        constexpr int        pairs                     = 16;
        constexpr int        sample_frames             = 1000;
        int                  slider_value              = 50;
        std::uint32_t        selection                 = 63;
        int                  offscreen_sliders         = 0;
        int                  offscreen_selects         = 0;
        int                  offscreen_slider_vertices = 0;
        int                  offscreen_select_vertices = 0;
        int                  panel_vertices            = 0;
        ImGuiWindow*         panel                     = nullptr;
        const auto           draw                      = [&]
        {
            if (ui::begin_menu("Offscreen widgets", true, style))
            {
                if (ui::begin_panel("panel", "Panel", ui::panel_flags::none))
                {
                    panel               = ImGui::GetCurrentWindow();
                    const auto draw_row = [&](float height, int& offscreen_rows, int& offscreen_vertices, const auto& draw_widget)
                    {
                        const float y = ImGui::GetCursorScreenPos().y;
                        // Reserve extra space around the row for labels and bar decorations.
                        const bool offscreen = y + height + 8 < panel->ClipRect.Min.y || y - 8 > panel->ClipRect.Max.y;
                        const int  before    = panel->DrawList->VtxBuffer.Size;
                        draw_widget();
                        if (offscreen)
                        {
                            ++offscreen_rows;
                            offscreen_vertices += panel->DrawList->VtxBuffer.Size - before;
                        }
                    };
                    for (int index = 0; index < pairs; ++index)
                    {
                        ImGui::PushID(index);
                        draw_row(24, offscreen_sliders, offscreen_slider_vertices, [&]
                        { ui::slider_int("Slider", slider_value, 0, 100, "%d%%"); });
                        draw_row(32, offscreen_selects, offscreen_select_vertices, [&]
                        { ui::multi_select("Options", selection, {"First option", "Second option", "Third option", "Fourth option", "Fifth option", "Sixth option"}); });
                        ImGui::PopID();
                    }
                    panel_vertices += panel->DrawList->VtxBuffer.Size;
                    ui::end_panel();
                }
                ui::end_menu();
            }
        };
        app.run(draw, 10);
        require(panel != nullptr && panel->ScrollMax.y > 0, "widget fixture did not exceed the panel viewport");
        ImGui::SetScrollY(panel, panel->ScrollMax.y / 2);
        GImGui->TestEngineHookItems = false;
        app.run(draw, 10);
        const float scroll_max = panel->ScrollMax.y;
        const float scroll_y   = panel->Scroll.y;
        slider_value           = 110;
        selection              = 127;
        app.run(draw);
        require(slider_value == 100 && selection == 63, "controls did not normalize out-of-range values");
        slider_value      = 50;
        offscreen_sliders = offscreen_selects = offscreen_slider_vertices = offscreen_select_vertices = panel_vertices = 0;
        const clock_type::time_point start                                                                             = clock_type::now();
        app.run(draw, sample_frames);
        const double full_us = std::chrono::duration<double, std::micro>(clock_type::now() - start).count() / sample_frames;
        require(offscreen_sliders > 0 && offscreen_selects > 0 && offscreen_slider_vertices == 0 && offscreen_select_vertices == 0, "offscreen controls emitted vertices");
        require(panel->ScrollMax.y == scroll_max && panel->Scroll.y == scroll_y, "panel layout or scroll position changed");
        std::printf("[pass] offscreen sliders and multi-selects emit no vertices; %d widget pairs, %.1f vertices and %.2f us/frame\n", pairs, static_cast<double>(panel_vertices) / sample_frames, full_us);
    }

    template <std::size_t count, std::size_t... indices>
    bool draw_single_select(int& selection, const std::array<std::string, count>& options, std::index_sequence<indices...>)
    {
        return ui::single_select("Options", selection, {options[indices].c_str()...});
    }

    template <std::size_t count>
    void measure_single_select_cost(float scale)
    {
        const frames                   app;
        const ui::menu_style           style   = {.m_fonts = app.m_fonts, .m_scale = scale};
        std::array<std::string, count> options = {};
        for (std::size_t index = 0; index < count; ++index)
        {
            options[index] = std::format("Option {:03}", index + 1);
        }
        int        selection  = 0;
        ImGuiID    preview_id = 0;
        const auto draw       = [&]
        {
            if (ui::begin_menu("Long combo", true, style))
            {
                if (ui::begin_panel("panel", "Panel", ui::panel_flags::none))
                {
                    preview_id = ImHashStr("##preview", 0, ImGui::GetID("Options"));
                    draw_single_select(selection, options, std::make_index_sequence<count>());
                    ui::end_panel();
                }
                ui::end_menu();
            }
        };
        app.run(draw, 10);
        app.click(draw, item_bounds(preview_id).GetCenter());
        app.run(draw, 10);
        require(!GImGui->OpenPopupStack.empty(), "combo fixture did not open");
        ImGuiWindow* popup = GImGui->OpenPopupStack.back().Window;
        require(popup && popup->ScrollMax.y > 0, "combo fixture was not scrollable");
        g_counted_window  = popup;
        g_submitted_items = 0;
        app.run(draw);

        std::size_t   visible_options = 0;
        constexpr int last_index      = static_cast<int>(count) - 1;
        ImGuiID       last_id         = 0;
        for (int index = 0; index <= last_index; ++index)
        {
            const ImGuiID seed  = ImHashData(&index, sizeof(index), popup->ID);
            last_id             = ImHashStr(options[index].c_str(), 0, seed);
            visible_options    += find_item(last_id).has_value();
        }
        const int submitted_options = g_submitted_items - 1;
        require(visible_options == 6 && submitted_options >= 6 && submitted_options <= 7, "combo submitted rows outside its visible range");
        GImGui->TestEngineHookItems                = false;
        constexpr int                sample_frames = 1000;
        const clock_type::time_point start         = clock_type::now();
        app.run(draw, sample_frames);
        const double frame_us = std::chrono::duration<double, std::micro>(clock_type::now() - start).count() / sample_frames;

        GImGui->TestEngineHookItems = true;
        g_counted_window            = nullptr;
        ImGui::SetScrollY(popup, popup->ScrollMax.y);
        app.run(draw, 2);
        const ImVec2 last_position = item_bounds(last_id).GetCenter();
        ImGuiIO&     io            = ImGui::GetIO();
        io.AddMousePosEvent(last_position.x, last_position.y);
        app.run(draw);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, true);
        app.run(draw);
        require(ImGui::GetActiveID() == last_id, "press did not activate the last option");
        ImGui::SetScrollY(popup, 0);
        app.run(draw, 2);
        require(!find_item(last_id) && ImGui::GetActiveID() == last_id, "clipping cleared the pressed option before release");
        ImGui::SetScrollY(popup, popup->ScrollMax.y);
        app.run(draw, 2);
        io.AddMouseButtonEvent(ImGuiMouseButton_Left, false);
        app.run(draw);
        require(selection == last_index, "last option was not selectable at the scroll limit");
        std::printf("[pass] combo with %zu options at %.2fx: %zu visible, %d submitted, %.2f us/frame, last option selectable\n", count, scale, visible_options, submitted_options, frame_us);
    }

    void test_long_single_select_cost()
    {
        measure_single_select_cost<8>(1);
        measure_single_select_cost<256>(1);
        measure_single_select_cost<256>(1.25f);
    }
}

int main()
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (!ui::init_configs() || !ui::list_configs().empty())
    {
        std::fputs("Run in an empty test directory using run_ui_review_tests.ps1.\n", stderr);
        return 1;
    }

    constexpr void (*tests[])() = {test_dpi, test_popup, test_mask, test_slider, test_presets_and_list_cost, test_menu_mouse_key, test_checkbox_binding_overlap, test_listbox_at_panel_end, test_config_save_load_validation, test_offscreen_widget_cost, test_long_single_select_cost};
    int            failures     = 0;
    for (void (*test)() : tests)
    {
        try
        {
            test();
        }
        catch (const std::exception& error)
        {
            std::fprintf(stderr, "[fail] %s\n", error.what());
            ++failures;
        }
    }
    return failures == 0 ? 0 : 1;
}
