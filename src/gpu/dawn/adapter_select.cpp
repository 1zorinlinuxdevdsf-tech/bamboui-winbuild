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

#include "adapter_select.hpp"

#include <bamboo/core/log.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cwchar>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#endif

namespace bamboo::gpu {

namespace {

bool request_with_options(wgpu::Instance& instance, const wgpu::RequestAdapterOptions& options,
                          wgpu::Adapter& out, std::string& error) {
    bool done = false;
    auto future = instance.RequestAdapter(
        &options, wgpu::CallbackMode::WaitAnyOnly,
        [&](wgpu::RequestAdapterStatus status, wgpu::Adapter adapter, wgpu::StringView message) {
            if (status == wgpu::RequestAdapterStatus::Success) {
                out = std::move(adapter);
            } else {
                error = "code " + std::to_string(static_cast<int>(status));
                const std::string_view text = message;
                if (!text.empty()) {
                    error += ": ";
                    error.append(text.data(), text.size());
                }
            }
            done = true;
        });
    instance.WaitAny(future, UINT64_MAX);
    return done && bool(out);
}

#if defined(_WIN32)

using Microsoft::WRL::ComPtr;

constexpr uint32_t kWarpVendorId = 0x1414;
constexpr uint32_t kWarpDeviceId = 0x008c;

struct DxgiAdapter {
    ComPtr<IDXGIAdapter1> adapter;
    DXGI_ADAPTER_DESC1 desc{};
    bool hardware = false;
};

struct DxgiInventory {
    ComPtr<IDXGIFactory1> factory;
    std::vector<DxgiAdapter> adapters;
};

enum class RequestedPower { Auto, High, Low };

struct AdapterSelection {
    const DxgiAdapter* entry = nullptr;
    RequestedPower power = RequestedPower::Auto;
    std::string reason;
    bool pinned = false;
};

char ascii_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

bool contains_ignore_case(std::string_view haystack, std::string_view needle) {
    if (needle.empty()) return true;
    if (needle.size() > haystack.size()) return false;
    for (size_t i = 0; i + needle.size() <= haystack.size(); ++i) {
        bool match = true;
        for (size_t j = 0; j < needle.size(); ++j) {
            if (ascii_lower(haystack[i + j]) != ascii_lower(needle[j])) {
                match = false;
                break;
            }
        }
        if (match) return true;
    }
    return false;
}

bool equals_ignore_case(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (ascii_lower(a[i]) != ascii_lower(b[i])) return false;
    }
    return true;
}

std::string wide_to_utf8(const wchar_t* text, size_t max_chars) {
    size_t len = 0;
    while (len < max_chars && text[len] != L'\0') ++len;
    if (len == 0) return {};
    const int needed = ::WideCharToMultiByte(CP_UTF8, 0, text, static_cast<int>(len), nullptr, 0,
                                            nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, text, static_cast<int>(len), out.data(), needed, nullptr,
                          nullptr);
    return out;
}

std::string adapter_description(const DXGI_ADAPTER_DESC1& desc) {
    return wide_to_utf8(desc.Description, 128);
}

// Windows display adapters report PnP ids such as
// "PCI\VEN_1002&DEV_1638&SUBSYS_..." in DISPLAY_DEVICEW::DeviceID.
bool parse_display_pci_ids(const wchar_t* id, uint32_t& vendor, uint32_t& device) {
    auto starts_with = [](const wchar_t* text, const wchar_t* prefix) {
        while (*prefix) {
            if (*text == L'\0') return false;
            wchar_t a = *text++;
            wchar_t b = *prefix++;
            if (a >= L'a' && a <= L'z') a = static_cast<wchar_t>(a - L'a' + L'A');
            if (b >= L'a' && b <= L'z') b = static_cast<wchar_t>(b - L'a' + L'A');
            if (a != b) return false;
        }
        return true;
    };
    if (!starts_with(id, L"PCI\\VEN_")) return false;
    wchar_t* end = nullptr;
    const unsigned long ven = std::wcstoul(id + 8, &end, 16);
    if (end == id + 8 || !starts_with(end, L"&DEV_")) return false;
    const wchar_t* dev_start = end + 5;
    const unsigned long dev = std::wcstoul(dev_start, &end, 16);
    if (end == dev_start) return false;
    vendor = static_cast<uint32_t>(ven);
    device = static_cast<uint32_t>(dev);
    return vendor != 0 || device != 0;
}

// PCI vendor/device ids of the GPUs driving attached displays, primary
// display first, mirroring the Linux display-GPU ICD match.
std::vector<std::pair<uint32_t, uint32_t>> display_devices() {
    std::vector<std::pair<uint32_t, uint32_t>> ids;
    for (DWORD index = 0;; ++index) {
        DISPLAY_DEVICEW device{};
        device.cb = sizeof(device);
        if (!::EnumDisplayDevicesW(nullptr, index, &device, 0)) break;
        if ((device.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP) == 0) continue;
        uint32_t vendor = 0;
        uint32_t device_id = 0;
        if (!parse_display_pci_ids(device.DeviceID, vendor, device_id)) continue;
        const auto pair = std::make_pair(vendor, device_id);
        if ((device.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE) != 0) {
            ids.erase(std::remove(ids.begin(), ids.end(), pair), ids.end());
            ids.insert(ids.begin(), pair);
        } else if (std::find(ids.begin(), ids.end(), pair) == ids.end()) {
            ids.push_back(pair);
        }
    }
    return ids;
}

DxgiInventory enumerate_dxgi_adapters() {
    DxgiInventory inventory;
    if (FAILED(::CreateDXGIFactory1(__uuidof(IDXGIFactory1),
                                    reinterpret_cast<void**>(inventory.factory.GetAddressOf())))) {
        return inventory;
    }
    for (UINT index = 0;; ++index) {
        ComPtr<IDXGIAdapter1> adapter;
        const HRESULT hr = inventory.factory->EnumAdapters1(index, adapter.GetAddressOf());
        if (hr == DXGI_ERROR_NOT_FOUND || FAILED(hr)) break;
        DXGI_ADAPTER_DESC1 desc{};
        if (FAILED(adapter->GetDesc1(&desc))) continue;
        const bool software_flag = (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0;
        const bool warp_ids = desc.VendorId == kWarpVendorId && desc.DeviceId == kWarpDeviceId;
        DxgiAdapter entry;
        entry.adapter = std::move(adapter);
        entry.desc = desc;
        entry.hardware = !software_flag && !warp_ids;
        inventory.adapters.push_back(std::move(entry));
    }
    return inventory;
}

std::vector<const DxgiAdapter*> hardware_by_preference(const DxgiInventory& inventory,
                                                       DXGI_GPU_PREFERENCE preference) {
    std::vector<const DxgiAdapter*> ordered;
    auto add_if_new = [&ordered](const DxgiAdapter* entry) {
        if (std::find(ordered.begin(), ordered.end(), entry) == ordered.end()) {
            ordered.push_back(entry);
        }
    };
    ComPtr<IDXGIFactory6> factory6;
    if (SUCCEEDED(inventory.factory->QueryInterface(
            __uuidof(IDXGIFactory6), reinterpret_cast<void**>(factory6.GetAddressOf())))) {
        for (UINT index = 0;; ++index) {
            ComPtr<IDXGIAdapter1> adapter;
            const HRESULT hr = factory6->EnumAdapterByGpuPreference(
                index, preference, __uuidof(IDXGIAdapter1),
                reinterpret_cast<void**>(adapter.GetAddressOf()));
            if (hr == DXGI_ERROR_NOT_FOUND || FAILED(hr)) break;
            DXGI_ADAPTER_DESC1 desc{};
            if (FAILED(adapter->GetDesc1(&desc))) continue;
            for (const DxgiAdapter& entry : inventory.adapters) {
                if (entry.desc.AdapterLuid.LowPart == desc.AdapterLuid.LowPart &&
                    entry.desc.AdapterLuid.HighPart == desc.AdapterLuid.HighPart) {
                    if (entry.hardware) add_if_new(&entry);
                    break;
                }
            }
        }
    }
    // Keep every hardware adapter reachable even if a factory did not order it.
    for (const DxgiAdapter& entry : inventory.adapters) {
        if (entry.hardware) add_if_new(&entry);
    }
    return ordered;
}

const char* env_nonempty(const char* primary, const char* alias) {
    if (const char* value = std::getenv(primary); value && *value) return value;
    if (const char* value = std::getenv(alias); value && *value) return value;
    return nullptr;
}

RequestedPower requested_power() {
    const char* raw = env_nonempty("BAMBOO_GPU_POWER", "WGPU_POWER_PREF");
    if (!raw) return RequestedPower::Auto;
    const std::string_view value(raw);
    if (equals_ignore_case(value, "high") || equals_ignore_case(value, "high-performance") ||
        equals_ignore_case(value, "highperformance") || equals_ignore_case(value, "performance")) {
        return RequestedPower::High;
    }
    if (equals_ignore_case(value, "low") || equals_ignore_case(value, "low-power") ||
        equals_ignore_case(value, "lowpower")) {
        return RequestedPower::Low;
    }
    if (equals_ignore_case(value, "none") || equals_ignore_case(value, "auto") ||
        equals_ignore_case(value, "default")) {
        return RequestedPower::Auto;
    }
    BAMBOO_WARN("WebGPU: ignoring unknown GPU power preference '%s'", raw);
    return RequestedPower::Auto;
}

bool select_adapter(const DxgiInventory& inventory, AdapterSelection& out) {
    if (inventory.adapters.empty()) return false;

    const RequestedPower power = requested_power();
    out.power = power;
    if (const char* wanted = env_nonempty("BAMBOO_GPU_ADAPTER", "WGPU_ADAPTER_NAME")) {
        for (const DxgiAdapter& entry : inventory.adapters) {
            if (contains_ignore_case(adapter_description(entry.desc), wanted)) {
                out.entry = &entry;
                out.reason = "pinned adapter";
                out.pinned = true;
                return true;
            }
        }
        out.reason = std::string("no DXGI adapter matches the pinned adapter name '") + wanted + "'";
        return false;
    }

    if (power == RequestedPower::High || power == RequestedPower::Low) {
        const DXGI_GPU_PREFERENCE pref = power == RequestedPower::High
                                             ? DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE
                                             : DXGI_GPU_PREFERENCE_MINIMUM_POWER;
        const auto ordered = hardware_by_preference(inventory, pref);
        if (!ordered.empty()) {
            out.entry = ordered.front();
            out.reason = "power preference";
            return true;
        }
    } else {
        for (const auto& ids : display_devices()) {
            for (const DxgiAdapter& entry : inventory.adapters) {
                if (entry.hardware && entry.desc.VendorId == ids.first &&
                    entry.desc.DeviceId == ids.second) {
                    out.entry = &entry;
                    out.reason = "primary display GPU";
                    return true;
                }
            }
        }
        const auto ordered = hardware_by_preference(inventory, DXGI_GPU_PREFERENCE_MINIMUM_POWER);
        if (!ordered.empty()) {
            out.entry = ordered.front();
            out.reason = "hardware adapter";
            return true;
        }
    }

    for (const DxgiAdapter& entry : inventory.adapters) {
        if (!entry.hardware) {
            out.entry = &entry;
            out.reason = "software fallback (WARP)";
            return true;
        }
    }
    return false;
}

bool request_adapter_by_luid(wgpu::Instance& instance, const DxgiAdapter& entry,
                             wgpu::PowerPreference power_preference, wgpu::Adapter& out,
                             std::string& error) {
    // Dawn's D3D12 extension RequestAdapterOptionsLUID: a chained struct with
    // the same layout as dawn::native::d3d::RequestAdapterOptionsLUID. Asking
    // by LUID makes Dawn probe only this adapter instead of creating a physical
    // device object (and loading its UMD) for every DXGI adapter.
    struct RequestAdapterOptionsLUID {
        WGPUChainedStruct chain;
        LUID adapter_luid;
    };
    RequestAdapterOptionsLUID luid{};
    luid.chain.sType = WGPUSType_RequestAdapterOptionsLUID;
    luid.adapter_luid = entry.desc.AdapterLuid;

    wgpu::RequestAdapterOptions options{};
    options.nextInChain = reinterpret_cast<const wgpu::ChainedStruct*>(&luid.chain);
    options.backendType = wgpu::BackendType::D3D12;
    options.powerPreference = power_preference;
    options.forceFallbackAdapter = false;
    return request_with_options(instance, options, out, error);
}

bool request_default_adapter(wgpu::Instance& instance, wgpu::Adapter& out, std::string& error) {
    wgpu::RequestAdapterOptions options{};
    options.backendType = wgpu::BackendType::D3D12;
    options.powerPreference = wgpu::PowerPreference::HighPerformance;
    return request_with_options(instance, options, out, error);
}

#endif // defined(_WIN32)

} // namespace

bool request_best_adapter(wgpu::Instance& instance, wgpu::Adapter& out, bool quiet,
                          const char* log_tag, std::string* chosen) {
#if defined(_WIN32)
    const DxgiInventory inventory = enumerate_dxgi_adapters();
    if (!inventory.adapters.empty()) {
        AdapterSelection selection;
        if (!select_adapter(inventory, selection)) {
            if (!quiet) {
                BAMBOO_ERROR("%s: %s", log_tag, selection.reason.c_str());
            }
            if (chosen) *chosen = selection.reason;
            return false;
        }
        const std::string description = adapter_description(selection.entry->desc);
        wgpu::PowerPreference power_preference = wgpu::PowerPreference::Undefined;
        switch (selection.power) {
            case RequestedPower::High: power_preference = wgpu::PowerPreference::HighPerformance; break;
            case RequestedPower::Low: power_preference = wgpu::PowerPreference::LowPower; break;
            case RequestedPower::Auto: break;
        }
        std::string error;
        if (request_adapter_by_luid(instance, *selection.entry, power_preference, out, error)) {
            if (chosen) *chosen = description + " [" + selection.reason + "]";
            BAMBOO_INFO("%s: adapter %s (DXGI LUID %08lx:%08lx, %s)", log_tag,
                        description.c_str(),
                        static_cast<unsigned long>(selection.entry->desc.AdapterLuid.LowPart),
                        static_cast<unsigned long>(selection.entry->desc.AdapterLuid.HighPart),
                        selection.reason.c_str());
            return true;
        }
        if (selection.pinned) {
            if (!quiet) {
                BAMBOO_ERROR("%s: adapter '%s' could not be requested: %s", log_tag,
                             description.c_str(), error.c_str());
            }
            if (chosen) *chosen = description + " [request failed]";
            return false;
        }
        BAMBOO_WARN("%s: LUID request for %s failed (%s), retrying default adapter request",
                    log_tag, description.c_str(), error.c_str());
    }

    std::string error;
    if (request_default_adapter(instance, out, error)) {
        if (chosen) *chosen = "default D3D12 adapter";
        return true;
    }
    if (!quiet) {
        BAMBOO_ERROR("%s: no adapter (%s)", log_tag, error.c_str());
    }
    if (chosen) *chosen = error;
    return false;
#else
    (void)chosen;
    wgpu::RequestAdapterOptions options{};
    options.powerPreference = wgpu::PowerPreference::HighPerformance;
    std::string error;
    if (request_with_options(instance, options, out, error)) return true;
    if (!quiet) {
        BAMBOO_ERROR("%s: no adapter (%s)", log_tag, error.c_str());
    }
    return false;
#endif
}

} // namespace bamboo::gpu
