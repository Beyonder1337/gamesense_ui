#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <string_view>
#include <vector>

#include "ui/config.h"

namespace
{
    template <typename container_type, typename read_type>
    void measure_lookup(std::string_view name, container_type& values, read_type read_value)
    {
        std::vector<std::string> keys = {};
        for (const auto& [key, value] : values)
        {
            keys.push_back(key);
        }
        if (keys.empty())
        {
            std::cout << name << " (0 keys): skipped\n";
            return;
        }
        std::ranges::sort(keys);

        std::mt19937             random(42);
        std::vector<const char*> lookups = {};
        constexpr int            batches = 128;
        lookups.reserve(keys.size() * batches);
        for (int batch = 0; batch < batches; ++batch)
        {
            for (const std::string& key : keys)
            {
                lookups.push_back(key.c_str());
            }
        }
        std::ranges::shuffle(lookups, random);

        constexpr std::size_t      rounds         = 9;
        constexpr int              repeats        = 256;
        constexpr int              warmup_repeats = 8;
        std::array<double, rounds> timings        = {};
        const auto                 run            = [&](int iterations)
        {
            std::int64_t sum = 0;
            for (int iteration = 0; iteration < iterations; ++iteration)
            {
                for (const char* key : lookups)
                {
                    sum += read_value(values[key]);
                }
            }
            return sum;
        };

        std::int64_t checksum = run(warmup_repeats);
        for (double& timing : timings)
        {
            const std::chrono::steady_clock::time_point start        = std::chrono::steady_clock::now();
            checksum                                                += run(repeats);
            const std::chrono::duration<double, std::nano> duration  = std::chrono::steady_clock::now() - start;
            timing                                                   = duration.count() / (lookups.size() * repeats);
        }
        std::ranges::sort(timings);
        std::cout << name << " (" << keys.size() << " keys): " << timings[rounds / 2] << " ns/lookup [" << timings.front() << ", " << timings.back() << "] (checksum " << checksum << ")\n";
    }
}

int main()
{
    ui::config_values values   = {};
    ui::config_values reloaded = {};
    if (!ui::load_config("input", values) || !ui::save_config("roundtrip", values) || !ui::load_config("roundtrip", reloaded))
    {
        std::cerr << "Config round trip failed\n";
        return 1;
    }

    std::cout << std::fixed << std::setprecision(2);
    measure_lookup("checks", values.m_checks, [](bool value)
    { return static_cast<int>(value); });
    measure_lookup("numbers", values.m_numbers, [](int value)
    { return value; });
    measure_lookup("masks", values.m_masks, [](std::uint32_t value)
    { return value; });
    measure_lookup("bindings", values.m_bindings, [](const ui::binding& value)
    { return static_cast<int>(value.m_key) + static_cast<int>(value.m_mode); });
    measure_lookup("colors", values.m_colors, [](const ImVec4& value)
    { return static_cast<int>((value.x + value.y + value.z + value.w) * 255); });
}
