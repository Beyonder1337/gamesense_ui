#include "ui/config.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <ios>
#include <mutex>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <windows.h>

#include <imgui/imgui.h>
#include <nlohmann/json.hpp>

#include "ui/ui.h"

namespace ui
{
    namespace
    {
        const std::filesystem::path config_directory = L"configs";

        bool valid_config_name(std::string_view name)
        {
            constexpr std::string_view allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 _-";
            return !name.empty() && name.find_first_not_of(allowed) == std::string_view::npos;
        }

        std::filesystem::path config_path(std::string_view name)
        {
            if (!valid_config_name(name))
            {
                return {};
            }
            return config_directory / (std::string(name) + ".json");
        }

        bool valid_binding(int key, int mode)
        {
            return (key == ImGuiKey_None || (key >= ImGuiKey_NamedKey_BEGIN && key < ImGuiKey_NamedKey_END)) && mode >= static_cast<int>(bind_mode::always_on) && mode <= static_cast<int>(bind_mode::off_hotkey);
        }

        bool valid_color_channel(double channel)
        {
            return channel >= 0 && channel <= 1;
        }

        template <typename integer_type>
        bool read_integer(const nlohmann::json& json, integer_type& value)
        {
            if (json.is_number_unsigned())
            {
                const std::uint64_t number = json.get<std::uint64_t>();
                if (std::in_range<integer_type>(number))
                {
                    value = static_cast<integer_type>(number);
                    return true;
                }
            }
            else if (json.is_number_integer())
            {
                const std::int64_t number = json.get<std::int64_t>();
                if (std::in_range<integer_type>(number))
                {
                    value = static_cast<integer_type>(number);
                    return true;
                }
            }
            return false;
        }
    }

    bool init_configs()
    {
        std::error_code error = {};
        std::filesystem::create_directories(config_directory, error);
        return !error;
    }

    std::vector<std::string> list_configs()
    {
        std::vector<std::string>                  names = {};
        std::error_code                           error = {};
        const std::filesystem::directory_iterator end   = {};
        for (std::filesystem::directory_iterator entry(config_directory, error); !error && entry != end; entry.increment(error))
        {
            std::error_code file_error = {};
            if (entry->path().extension() != L".json" || !entry->is_regular_file(file_error))
            {
                continue;
            }
            const std::u8string stem = entry->path().stem().u8string();
            std::string         name(stem.begin(), stem.end());
            if (valid_config_name(name))
            {
                names.push_back(std::move(name));
            }
        }
        return names;
    }

    bool save_config(std::string_view name, const config_values& values)
    {
        const std::filesystem::path path = config_path(name);
        if (path.empty())
        {
            return false;
        }
        nlohmann::json bindings = nlohmann::json::object();
        for (const auto& [key, value] : values.m_bindings)
        {
            const int key_code = static_cast<int>(value.m_key);
            const int mode     = static_cast<int>(value.m_mode);
            if (!valid_binding(key_code, mode))
            {
                return false;
            }
            bindings[key] = {
                { "key", key_code},
                {"mode",     mode}
            };
        }
        nlohmann::json colors = nlohmann::json::object();
        for (const auto& [key, value] : values.m_colors)
        {
            if (!valid_color_channel(value.x) || !valid_color_channel(value.y) || !valid_color_channel(value.z) || !valid_color_channel(value.w))
            {
                return false;
            }
            colors[key] = {value.x, value.y, value.z, value.w};
        }
        const nlohmann::json preset = {
            {  "checks",     values.m_checks},
            { "numbers",    values.m_numbers},
            {   "masks",      values.m_masks},
            {"bindings", std::move(bindings)},
            {  "colors",   std::move(colors)}
        };
        std::string contents = {};
        try
        {
            contents = preset.dump(4);
        }
        catch (const nlohmann::json::type_error&)
        {
            return false;
        }
        if (!init_configs())
        {
            return false;
        }
        static std::mutex                 write_mutex = {};
        const std::lock_guard<std::mutex> lock(write_mutex);
        const std::filesystem::path       temporary = path.parent_path() / (L".preset-" + std::to_wstring(::GetCurrentProcessId()) + L".tmp");
        std::ofstream                     file(temporary, std::ios::binary);
        if (!file)
        {
            return false;
        }
        file << contents << '\n';
        file.close();
        if (file && ::MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
        {
            return true;
        }
        std::error_code error = {};
        std::filesystem::remove(temporary, error);
        return false;
    }

    bool load_config(std::string_view name, config_values& values)
    {
        const std::filesystem::path path  = config_path(name);
        std::error_code             error = {};
        if (path.empty() || !std::filesystem::is_regular_file(path, error))
        {
            return false;
        }
        std::ifstream file(path, std::ios::binary);
        if (!file)
        {
            return false;
        }
        const nlohmann::json preset = nlohmann::json::parse(file, nullptr, false);
        if (!preset.is_object() || file.bad())
        {
            return false;
        }
        for (const char* group : {"checks", "numbers", "masks", "bindings", "colors"})
        {
            if (!preset.contains(group) || !preset[group].is_object())
            {
                return false;
            }
        }
        config_values loaded = {};
        for (const auto& [key, value] : preset["checks"].items())
        {
            if (!value.is_boolean())
            {
                return false;
            }
            loaded.m_checks[key] = value.get<bool>();
        }
        for (const auto& [key, value] : preset["numbers"].items())
        {
            if (!read_integer(value, loaded.m_numbers[key]))
            {
                return false;
            }
        }
        for (const auto& [key, value] : preset["masks"].items())
        {
            if (!read_integer(value, loaded.m_masks[key]))
            {
                return false;
            }
        }
        for (const auto& [key, value] : preset["bindings"].items())
        {
            int key_code = 0;
            int mode     = 0;
            if (!value.contains("key") || !read_integer(value["key"], key_code) || !value.contains("mode") || !read_integer(value["mode"], mode))
            {
                return false;
            }
            if (!valid_binding(key_code, mode))
            {
                return false;
            }
            loaded.m_bindings[key] = {static_cast<ImGuiKey>(key_code), static_cast<bind_mode>(mode)};
        }
        for (const auto& [key, value] : preset["colors"].items())
        {
            std::array<float, 4> channels = {};
            if (!value.is_array() || value.size() != channels.size())
            {
                return false;
            }
            for (std::size_t index = 0; index < channels.size(); ++index)
            {
                if (!value[index].is_number())
                {
                    return false;
                }
                const double channel = value[index].get<double>();
                if (!valid_color_channel(channel))
                {
                    return false;
                }
                channels[index] = static_cast<float>(channel);
            }
            loaded.m_colors[key] = {channels[0], channels[1], channels[2], channels[3]};
        }
        values = std::move(loaded);
        return true;
    }

    bool delete_config(std::string_view name)
    {
        const std::filesystem::path path  = config_path(name);
        std::error_code             error = {};
        return !path.empty() && std::filesystem::is_regular_file(path, error) && std::filesystem::remove(path, error);
    }
}
