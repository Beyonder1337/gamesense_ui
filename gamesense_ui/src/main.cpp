#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <string>

#include <d3d11.h>
#include <windows.h>

#include <ImAnim/im_anim.h>
#include <imgui/backends/imgui_impl_dx11.h>
#include <imgui/backends/imgui_impl_win32.h>
#include <imgui/imgui.h>

#include "demo/demo.h"
#include "ui/config.h"
#include "ui/menu.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND window, UINT message, WPARAM wparam, LPARAM lparam);

namespace
{

    ID3D11Device*           g_device              = nullptr;
    ID3D11DeviceContext*    g_device_context      = nullptr;
    IDXGISwapChain*         g_swap_chain          = nullptr;
    ID3D11RenderTargetView* g_render_target       = nullptr;
    bool                    g_swap_chain_occluded = false;
    UINT                    g_resize_width        = 0;
    UINT                    g_resize_height       = 0;
    bool                    create_render_target()
    {
        ID3D11Texture2D* back_buffer = nullptr;
        if (FAILED(g_swap_chain->GetBuffer(0, IID_PPV_ARGS(&back_buffer))))
        {
            return false;
        }
        const HRESULT result = g_device->CreateRenderTargetView(back_buffer, nullptr, &g_render_target);
        back_buffer->Release();
        return SUCCEEDED(result);
    }

    void cleanup_render_target()
    {
        if (g_render_target)
        {
            g_render_target->Release();
            g_render_target = nullptr;
        }
    }

    void cleanup_device()
    {
        cleanup_render_target();
        if (g_swap_chain)
        {
            g_swap_chain->Release();
        }
        if (g_device_context)
        {
            g_device_context->Release();
        }
        if (g_device)
        {
            g_device->Release();
        }
    }

    bool create_device(HWND window)
    {
        DXGI_SWAP_CHAIN_DESC description     = {};
        description.BufferCount              = 2;
        description.BufferDesc.Format        = DXGI_FORMAT_R8G8B8A8_UNORM;
        description.BufferDesc.RefreshRate   = {60, 1};
        description.Flags                    = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
        description.BufferUsage              = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        description.OutputWindow             = window;
        description.SampleDesc.Count         = 1;
        description.Windowed                 = TRUE;
        description.SwapEffect               = DXGI_SWAP_EFFECT_DISCARD;
        constexpr D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
        HRESULT                     result   = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, IM_ARRAYSIZE(levels), D3D11_SDK_VERSION, &description, &g_swap_chain, &g_device, nullptr, &g_device_context);
        if (result == DXGI_ERROR_UNSUPPORTED)
        {
            result = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, IM_ARRAYSIZE(levels), D3D11_SDK_VERSION, &description, &g_swap_chain, &g_device, nullptr, &g_device_context);
        }
        return SUCCEEDED(result) && create_render_target();
    }

    LRESULT WINAPI window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
    {
        if (ImGui_ImplWin32_WndProcHandler(window, message, wparam, lparam))
        {
            return true;
        }
        switch (message)
        {
            case WM_SIZE:
                if (wparam != SIZE_MINIMIZED)
                {
                    g_resize_width  = LOWORD(lparam);
                    g_resize_height = HIWORD(lparam);
                }
                return 0;
            case WM_SYSCOMMAND:
                if ((wparam & 0xfff0) == SC_KEYMENU)
                {
                    return 0;
                }
                break;
            case WM_DESTROY:
                ::PostQuitMessage(0);
                return 0;
        }
        return ::DefWindowProcW(window, message, wparam, lparam);
    }

    int run(HWND window, float scale)
    {
        std::wstring module_path(32768, L'\0');
        const DWORD  path_length = ::GetModuleFileNameW(nullptr, module_path.data(), static_cast<DWORD>(module_path.size()));
        if (path_length == 0 || path_length == module_path.size())
        {
            std::fputs("Could not locate the executable directory.\n", stderr);
            return 1;
        }
        module_path.resize(path_length);
        const std::filesystem::path font_directory = std::filesystem::path(module_path).parent_path() / L"assets/font";

        ui::init_configs();
        ::ShowWindow(window, SW_SHOWDEFAULT);
        ::UpdateWindow(window);
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io    = ImGui::GetIO();
        io.IniFilename = nullptr;
        ImGui::StyleColorsDark();
        const auto load_font = [&](const wchar_t* name)
        {
            const std::u8string path        = (font_directory / name).u8string();
            ImFontConfig        font_config = {};
            font_config.Flags               = ImFontFlags_NoLoadError;
            return io.Fonts->AddFontFromFileTTF(reinterpret_cast<const char*>(path.c_str()), 0, &font_config);
        };
        std::array<ImFont*, static_cast<std::size_t>(ui::font_weight::count)> fonts = {};
        fonts[static_cast<std::size_t>(ui::font_weight::regular)]                   = load_font(L"MapleMono-NF-CN-Regular.ttf");
        fonts[static_cast<std::size_t>(ui::font_weight::bold)]                      = load_font(L"MapleMono-NF-CN-Bold.ttf");
        fonts[static_cast<std::size_t>(ui::font_weight::light)]                     = load_font(L"MapleMono-NF-CN-Light.ttf");
        ImFont* icon_font                                                           = load_font(L"iconfont.ttf");
        if (!icon_font || std::ranges::find(fonts, nullptr) != fonts.end())
        {
            std::fputs("Could not load the menu fonts from assets/font.\n", stderr);
            ImGui::DestroyContext();
            return 1;
        }
        ImGui_ImplWin32_Init(window);
        ImGui_ImplDX11_Init(g_device, g_device_context);
        constexpr float clear_color[] = {0.045f, 0.05f, 0.055f, 1.0f};
        int             exit_code     = 0;
        bool            done          = false;
        while (!done)
        {
            MSG message = {};
            while (::PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
            {
                ::TranslateMessage(&message);
                ::DispatchMessageW(&message);
                if (message.message == WM_QUIT)
                {
                    done = true;
                }
            }
            if (done)
            {
                break;
            }
            if (g_swap_chain_occluded && g_swap_chain->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED)
            {
                ::Sleep(10);
                continue;
            }
            g_swap_chain_occluded = false;
            if (g_resize_width != 0 && g_resize_height != 0)
            {
                cleanup_render_target();
                const HRESULT resize = g_swap_chain->ResizeBuffers(0, g_resize_width, g_resize_height, DXGI_FORMAT_UNKNOWN, 0);
                g_resize_width       = 0;
                g_resize_height      = 0;
                if (FAILED(resize) || !create_render_target())
                {
                    exit_code = 1;
                    break;
                }
            }
            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame();
            iam_update_begin_frame();
            iam_clip_update(ImGui::GetIO().DeltaTime);
            demo::draw(fonts, scale, icon_font);
            ImGui::Render();
            g_device_context->OMSetRenderTargets(1, &g_render_target, nullptr);
            g_device_context->ClearRenderTargetView(g_render_target, clear_color);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            const HRESULT present = g_swap_chain->Present(1, 0);
            if (FAILED(present))
            {
                exit_code = 1;
                break;
            }
            g_swap_chain_occluded = present == DXGI_STATUS_OCCLUDED;
        }
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        return exit_code;
    }

}

int main()
{
    ImGui_ImplWin32_EnableDpiAwareness();
    const HMONITOR    monitor      = ::MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
    const float       scale        = ImGui_ImplWin32_GetDpiScaleForMonitor(monitor);
    const WNDCLASSEXW window_class = {sizeof(window_class), CS_CLASSDC, window_proc, 0, 0, ::GetModuleHandleW(nullptr), nullptr, nullptr, nullptr, nullptr, L"GameSense UI", nullptr};
    if (!::RegisterClassExW(&window_class))
    {
        return 1;
    }
    constexpr DWORD window_style = WS_OVERLAPPEDWINDOW;
    RECT            frame        = {};
    ::AdjustWindowRectExForDpi(&frame, window_style, FALSE, 0, static_cast<UINT>(96 * scale));
    MONITORINFO monitor_info = {};
    monitor_info.cbSize      = sizeof(monitor_info);
    monitor_info.rcWork      = {0, 0, ::GetSystemMetrics(SM_CXSCREEN), ::GetSystemMetrics(SM_CYSCREEN)};
    ::GetMonitorInfoW(monitor, &monitor_info);
    const RECT& work      = monitor_info.rcWork;
    const int   width     = std::min(static_cast<int>(1280 * scale), static_cast<int>(work.right - work.left - (frame.right - frame.left)));
    const int   height    = std::min(static_cast<int>(800 * scale), static_cast<int>(work.bottom - work.top - (frame.bottom - frame.top)));
    const int   x         = work.left + (work.right - work.left - width) / 2 + frame.left;
    const int   y         = work.top + (work.bottom - work.top - height) / 2 + frame.top;
    const HWND  window    = ::CreateWindowW(window_class.lpszClassName, L"GameSense UI - DirectX 11", window_style, x, y, width + frame.right - frame.left, height + frame.bottom - frame.top, nullptr, nullptr, window_class.hInstance, nullptr);
    const int   exit_code = window && create_device(window) ? run(window, scale) : 1;
    cleanup_device();
    if (window && ::IsWindow(window))
    {
        ::DestroyWindow(window);
    }
    ::UnregisterClassW(window_class.lpszClassName, window_class.hInstance);
    return exit_code;
}
