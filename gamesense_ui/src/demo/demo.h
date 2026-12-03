#pragma once

#include <array>
#include <cstddef>

#include <imgui/imgui.h>

#include "ui/menu.h"

namespace demo
{
    void draw(const std::array<ImFont*, static_cast<std::size_t>(ui::font_weight::count)>& fonts, float dpi_scale, ImFont* icon_font = nullptr);
}
