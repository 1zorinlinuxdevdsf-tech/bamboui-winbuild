// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

#include <bamboo/platform/desktop/Backend.hpp>

#include "backend_registry.hpp"

#if defined(_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shobjidl.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace bamboo::desktop {
namespace {

std::wstring widen_utf8(std::string_view text) {
    if (text.empty()) return {};
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0);
    if (size <= 0) return {};
    std::wstring out(std::size_t(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), int(text.size()), out.data(), size);
    return out;
}

HICON create_icon_from_bitmap(const IconBitmap& bitmap) {
    if (!bitmap.valid()) return nullptr;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = bitmap.width;
    info.bmiHeader.biHeight = bitmap.height; // bottom-up DIB
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HDC screen_dc = GetDC(nullptr);
    HBITMAP color = CreateDIBSection(screen_dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    ReleaseDC(nullptr, screen_dc);
    if (!color || !bits) {
        if (color) DeleteObject(color);
        return nullptr;
    }
    auto* dst = static_cast<std::uint8_t*>(bits);
    const std::size_t row_bytes = std::size_t(bitmap.width) * 4u;
    for (int y = 0; y < bitmap.height; ++y) {
        const std::uint8_t* src =
            bitmap.rgba.data() + std::size_t(bitmap.height - 1 - y) * row_bytes;
        std::uint8_t* out_row = dst + std::size_t(y) * row_bytes;
        for (int x = 0; x < bitmap.width; ++x) {
            const std::uint8_t* px = src + std::size_t(x) * 4u;
            out_row[x * 4 + 0] = px[2]; // B
            out_row[x * 4 + 1] = px[1]; // G
            out_row[x * 4 + 2] = px[0]; // R
            out_row[x * 4 + 3] = px[3]; // A
        }
    }
    HBITMAP mask = CreateBitmap(bitmap.width, bitmap.height, 1, 1, nullptr);
    ICONINFO icon_info{};
    icon_info.fIcon = TRUE;
    icon_info.hbmMask = mask;
    icon_info.hbmColor = color;
    HICON icon = CreateIconIndirect(&icon_info);
    if (mask) DeleteObject(mask);
    DeleteObject(color);
    return icon;
}

struct IcoView {
    int width = 0;
    int height = 0;
    std::uint32_t size = 0;
    std::uint32_t offset = 0;
};

std::uint32_t read_u32_le(const std::uint8_t* p) {
    return std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8) |
           (std::uint32_t(p[2]) << 16) | (std::uint32_t(p[3]) << 24);
}

std::vector<IcoView> parse_ico_entries(const std::vector<std::uint8_t>& ico) {
    std::vector<IcoView> entries;
    if (ico.size() < 6) return entries;
    if (ico[0] != 0 || ico[1] != 0 || ico[2] != 1 || ico[3] != 0) return entries;
    const std::uint16_t count = std::uint16_t(ico[4] | (ico[5] << 8));
    if (ico.size() < 6u + std::size_t(count) * 16u) return entries;
    for (std::uint16_t i = 0; i < count; ++i) {
        const std::uint8_t* e = ico.data() + 6 + std::size_t(i) * 16u;
        IcoView view;
        view.width = e[0] == 0 ? 256 : int(e[0]);
        view.height = e[1] == 0 ? 256 : int(e[1]);
        view.size = read_u32_le(e + 8);
        view.offset = read_u32_le(e + 12);
        if (view.offset <= ico.size() && view.size <= ico.size() - view.offset &&
            view.size > 0) {
            entries.push_back(view);
        }
    }
    return entries;
}

HICON create_icon_from_ico(const std::vector<std::uint8_t>& ico, int desired) {
    const auto entries = parse_ico_entries(ico);
    if (entries.empty()) return nullptr;
    const IcoView* best = nullptr;
    int best_delta = 1'000'000;
    for (const auto& entry : entries) {
        const int delta = std::abs(entry.width - desired);
        if (!best || delta < best_delta) {
            best = &entry;
            best_delta = delta;
        }
    }
    if (!best) return nullptr;
    return CreateIconFromResourceEx(
        const_cast<BYTE*>(ico.data() + best->offset), best->size, TRUE, 0x00030000u,
        best->width, best->height, LR_DEFAULTCOLOR);
}

std::mutex g_icon_mutex;
std::map<HWND, std::pair<HICON, HICON>> g_window_icons;

class Win32Backend final : public DesktopBackend {
public:
    std::string_view name() const override { return "win32"; }

    bool matches(const WindowHandle& window) const override {
        return window.win32_hwnd != nullptr;
    }

    BackendResult apply_identity(const AppIdentity& identity,
                                 const WindowHandle& window) const override {
        BackendResult result;
        result.backend = "win32";
        if (!matches(window)) {
            result.ok = false;
            result.supported = false;
            result.detail = "no Win32 HWND handle";
            return result;
        }
        const std::wstring app_id = widen_utf8(identity.app_id);
        const HRESULT hr = SetCurrentProcessExplicitAppUserModelID(app_id.c_str());
        result.ok = SUCCEEDED(hr);
        result.supported = true;
        result.detail = result.ok
                            ? "SetCurrentProcessExplicitAppUserModelID(" + identity.app_id + ")"
                            : "SetCurrentProcessExplicitAppUserModelID failed";
        return result;
    }

    BackendResult apply_icon(const AppIcon& icon,
                             const WindowHandle& window) const override {
        BackendResult result;
        result.backend = "win32";
        if (!matches(window)) {
            result.ok = false;
            result.supported = false;
            result.detail = "no Win32 HWND handle";
            return result;
        }
        HWND hwnd = static_cast<HWND>(window.win32_hwnd);
        HICON big = nullptr;
        HICON small_icon = nullptr;

        if (!icon.ico.empty()) {
            big = create_icon_from_ico(icon.ico, GetSystemMetrics(SM_CXICON));
            small_icon = create_icon_from_ico(icon.ico, GetSystemMetrics(SM_CXSMICON));
        }
        if (!big || !small_icon) {
            std::vector<const IconBitmap*> bitmaps;
            for (const auto& bitmap : icon.bitmaps) {
                if (bitmap.valid()) bitmaps.push_back(&bitmap);
            }
            std::sort(bitmaps.begin(), bitmaps.end(),
                      [](const IconBitmap* a, const IconBitmap* b) {
                          return a->width < b->width;
                      });
            if (!bitmaps.empty()) {
                HICON b = create_icon_from_bitmap(*bitmaps.back());
                HICON s = create_icon_from_bitmap(*bitmaps.front());
                if (!big) big = b;
                else if (b) DestroyIcon(b);
                if (!small_icon) small_icon = s;
                else if (s) DestroyIcon(s);
            }
        }
        if (!big && !small_icon) {
            result.ok = false;
            result.supported = true;
            result.detail = "no usable .ico payload or bitmaps";
            return result;
        }
        if (!big) big = small_icon;
        if (!small_icon) small_icon = big;
        SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(big));
        SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(small_icon));
        {
            std::lock_guard<std::mutex> lock(g_icon_mutex);
            auto it = g_window_icons.find(hwnd);
            if (it != g_window_icons.end()) {
                if (it->second.first && it->second.first != big) DestroyIcon(it->second.first);
                if (it->second.second && it->second.second != small_icon &&
                    it->second.second != it->second.first) {
                    DestroyIcon(it->second.second);
                }
            }
            g_window_icons[hwnd] = {big, small_icon};
        }
        result.ok = true;
        result.supported = true;
        result.detail = "WM_SETICON ICON_BIG/ICON_SMALL set";
        return result;
    }
};

} // namespace

void prepare_process_identity(const AppIdentity& identity) {
    if (identity.app_id.empty()) return;
    const std::wstring app_id = widen_utf8(identity.app_id);
    if (!app_id.empty()) SetCurrentProcessExplicitAppUserModelID(app_id.c_str());
}

void register_win32_backend() {
    detail::register_backend(std::make_unique<Win32Backend>());
}

} // namespace bamboo::desktop

#endif
