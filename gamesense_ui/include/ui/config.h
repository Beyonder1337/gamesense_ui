#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <imgui/imgui.h>

#include "ui/menu.h"

namespace ui
{
    struct config_values
    {
        std::unordered_map<std::string, bool>          m_checks   = {};
        std::unordered_map<std::string, int>           m_numbers  = {};
        std::unordered_map<std::string, std::uint32_t> m_masks    = {};
        std::unordered_map<std::string, binding>       m_bindings = {};
        std::unordered_map<std::string, ImVec4>        m_colors   = {};
    };

    bool                     init_configs();
    std::vector<std::string> list_configs();
    bool                     load_config(std::string_view name, config_values& values);
    bool                     save_config(std::string_view name, const config_values& values);
    bool                     delete_config(std::string_view name);
}
