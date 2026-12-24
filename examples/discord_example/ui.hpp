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

#pragma once
#include <bamboo/bamboo.hpp>

#include <functional>
#include <string>
#include <string_view>
#include <vector>

using namespace bamboo;

// Discord, rebuilt with BamboUI primitives. The whole window is one flex row:
// server rail · channel list · chat · friends. The fake voice call is a real
// overlay in the top paint layer, not a second window.
namespace discord_example {

namespace dc {

inline constexpr Color kRail = rgb(0x1E1F22);
inline constexpr Color kPanel = rgb(0x2B2D31);
inline constexpr Color kPanelAlt = rgb(0x232428);
inline constexpr Color kChat = rgb(0x313338);
inline constexpr Color kInput = rgb(0x383A40);
inline constexpr Color kHover = rgb(0x35373C);
inline constexpr Color kActive = rgb(0x404249);
inline constexpr Color kBorder = rgb(0x3F4147);
inline constexpr Color kText = rgb(0xF2F3F5);
inline constexpr Color kTextSoft = rgb(0xDBDEE1);
inline constexpr Color kMuted = rgb(0x949BA4);
inline constexpr Color kChannel = rgb(0xB5BAC1);
inline constexpr Color kFaint = rgb(0x80848E);
inline constexpr Color kBlurple = rgb(0x5865F2);
inline constexpr Color kBlurpleHover = rgb(0x4752C4);
inline constexpr Color kGreen = rgb(0x23A55A);
inline constexpr Color kYellow = rgb(0xF0B232);
inline constexpr Color kRed = rgb(0xDA373C);
inline constexpr Color kRedHover = rgb(0xA1282D);
inline constexpr Color kOrange = rgb(0xF6AD55);
inline constexpr Color kPink = rgb(0xF687B3);
inline constexpr Color kPurple = rgb(0xB18CFA);
inline constexpr Color kBlue = rgb(0x5AA7F6);
inline constexpr Color kTone = rgb(0x4E5058);

} // namespace dc

// Monochrome Lucide-style SVGs, tinted per use. Keeping them inline means the
// example renders real icons without discovering an icon package at startup.
namespace ic {

inline constexpr const char* kHome =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><path d="m3 9 9-7 9 7v11a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2z"/><polyline points="9 22 9 12 15 12 15 22"/></svg>)";
inline constexpr const char* kPlus =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><path d="M5 12h14"/><path d="M12 5v14"/></svg>)";
inline constexpr const char* kCompass =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><circle cx="12" cy="12" r="10"/><polygon points="16.24 7.76 14.12 14.12 7.76 16.24 9.88 9.88 16.24 7.76"/></svg>)";
inline constexpr const char* kDownload =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4"/><polyline points="7 10 12 15 17 10"/><line x1="12" x2="12" y1="15" y2="3"/></svg>)";
inline constexpr const char* kSearch =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><circle cx="11" cy="11" r="8"/><line x1="21" x2="16.65" y1="21" y2="16.65"/></svg>)";
inline constexpr const char* kBell =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><path d="M6 8a6 6 0 0 1 12 0c0 7 3 9 3 9H3s3-2 3-9"/><path d="M10.3 21a1.94 1.94 0 0 0 3.4 0"/></svg>)";
inline constexpr const char* kPin =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><line x1="12" x2="12" y1="17" y2="22"/><path d="M5 17h14v-1.76a2 2 0 0 0-1.11-1.79l-1.78-.9A2 2 0 0 1 15 10.76V6h1a2 2 0 0 0 0-4H8a2 2 0 0 0 0 4h1v4.76a2 2 0 0 1-1.11 1.79l-1.78.9A2 2 0 0 0 5 15.24Z"/></svg>)";
inline constexpr const char* kUsers =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><path d="M16 21v-2a4 4 0 0 0-4-4H6a4 4 0 0 0-4 4v2"/><circle cx="9" cy="7" r="4"/><path d="M22 21v-2a4 4 0 0 0-3-3.87"/><path d="M16 3.13a4 4 0 0 1 0 7.75"/></svg>)";
inline constexpr const char* kInbox =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><polyline points="22 12 16 12 14 15 10 15 8 12 2 12"/><path d="M5.45 5.11 2 12v6a2 2 0 0 0 2 2h16a2 2 0 0 0 2-2v-6l-3.45-6.89A2 2 0 0 0 16.76 4H7.24a2 2 0 0 0-1.79 1.11z"/></svg>)";
inline constexpr const char* kHelp =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><circle cx="12" cy="12" r="10"/><path d="M9.09 9a3 3 0 0 1 5.83 1c0 2-3 3-3 3"/><line x1="12" x2="12.01" y1="17" y2="17"/></svg>)";
inline constexpr const char* kPhone =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><path d="M22 16.92v3a2 2 0 0 1-2.18 2 19.79 19.79 0 0 1-8.63-3.07 19.5 19.5 0 0 1-6-6 19.79 19.79 0 0 1-3.07-8.67A2 2 0 0 1 4.11 2h3a2 2 0 0 1 2 1.72 12.84 12.84 0 0 0 .7 2.81 2 2 0 0 1-.45 2.11L8.09 9.91a16 16 0 0 0 6 6l1.27-1.27a2 2 0 0 1 2.11-.45 12.84 12.84 0 0 0 2.81.7A2 2 0 0 1 22 16.92z"/></svg>)";
inline constexpr const char* kVideo =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><path d="m22 8-6 4 6 4V8Z"/><rect width="14" height="12" x="2" y="6" rx="2" ry="2"/></svg>)";
inline constexpr const char* kMonitor =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><rect width="20" height="14" x="2" y="3" rx="2"/><line x1="8" x2="16" y1="21" y2="21"/><line x1="12" x2="12" y1="17" y2="21"/></svg>)";
inline constexpr const char* kMic =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><path d="M12 2a3 3 0 0 0-3 3v7a3 3 0 0 0 6 0V5a3 3 0 0 0-3-3Z"/><path d="M19 10v2a7 7 0 0 1-14 0v-2"/><line x1="12" x2="12" y1="19" y2="22"/></svg>)";
inline constexpr const char* kHeadphones =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><path d="M3 14h3a2 2 0 0 1 2 2v3a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-7a9 9 0 0 1 18 0v7a2 2 0 0 1-2 2h-1a2 2 0 0 1-2-2v-3a2 2 0 0 1 2-2h3"/></svg>)";
inline constexpr const char* kSettings =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.65 1.65 0 0 0 .33 1.82l.06.06a2 2 0 1 1-2.83 2.83l-.06-.06a1.65 1.65 0 0 0-1.82-.33 1.65 1.65 0 0 0-1 1.51V21a2 2 0 1 1-4 0v-.09a1.65 1.65 0 0 0-1-1.51 1.65 1.65 0 0 0-1.82.33l-.06.06a2 2 0 1 1-2.83-2.83l.06-.06a1.65 1.65 0 0 0 .33-1.82 1.65 1.65 0 0 0-1.51-1H3a2 2 0 1 1 0-4h.09a1.65 1.65 0 0 0 1.51-1 1.65 1.65 0 0 0-.33-1.82l-.06-.06a2 2 0 1 1 2.83-2.83l.06.06a1.65 1.65 0 0 0 1.82.33h.09a1.65 1.65 0 0 0 1-1.51V3a2 2 0 1 1 4 0v.09a1.65 1.65 0 0 0 1 1.51 1.65 1.65 0 0 0 1.82-.33l.06-.06a2 2 0 1 1 2.83 2.83l-.06.06a1.65 1.65 0 0 0-.33 1.82v.09a1.65 1.65 0 0 0 1.51 1H21a2 2 0 1 1 0 4h-.09a1.65 1.65 0 0 0-1.51 1Z"/></svg>)";
inline constexpr const char* kMessage =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><path d="M21 15a2 2 0 0 1-2 2H7l-4 4V5a2 2 0 0 1 2-2h14a2 2 0 0 1 2 2z"/></svg>)";
inline constexpr const char* kGift =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><rect x="3" y="8" width="18" height="4" rx="1"/><path d="M12 8v13"/><path d="M19 12v7a2 2 0 0 1-2 2H7a2 2 0 0 1-2-2v-7"/><path d="M7.5 8a2.5 2.5 0 0 1 0-5A4.8 8 0 0 1 12 8a4.8 8 0 0 1 4.5-5 2.5 2.5 0 0 1 0 5"/></svg>)";
inline constexpr const char* kSmile =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><circle cx="12" cy="12" r="10"/><path d="M8 14s1.5 2 4 2 4-2 4-2"/><line x1="9" x2="9.01" y1="9" y2="9"/><line x1="15" x2="15.01" y1="9" y2="9"/></svg>)";
inline constexpr const char* kArrowUp =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><path d="M12 19V5"/><path d="m5 12 7-7 7 7"/></svg>)";
inline constexpr const char* kChevronDown =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><path d="m6 9 6 6 6-6"/></svg>)";
inline constexpr const char* kClose =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><path d="M18 6 6 18"/><path d="m6 6 12 12"/></svg>)";
inline constexpr const char* kVolume =
    R"(<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" fill="none" stroke="#fff" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" viewBox="0 0 24 24"><path d="M11 5 6 9H2v6h4l5 4V5Z"/><path d="M15.54 8.46a5 5 0 0 1 0 7.07"/><path d="M19.07 4.93a10 10 0 0 1 0 14.14"/></svg>)";

} // namespace ic

// ── host state keys ────────────────────────────────────────────────────────
inline constexpr const char* kServer = "discord_server";
inline constexpr const char* kChannel = "discord_channel";
inline constexpr const char* kFriend = "discord_friend";
inline constexpr const char* kCall = "discord_call";
inline constexpr const char* kCallPlace = "discord_call_place";
inline constexpr const char* kMuted = "discord_muted";
inline constexpr const char* kDeafened = "discord_deafened";
inline constexpr const char* kCamera = "discord_camera";
inline constexpr const char* kShare = "discord_share";
inline constexpr const char* kFriendsTab = "discord_friends_tab";
inline constexpr const char* kSent = "discord_sent";
inline constexpr const char* kComposeRound = "discord_compose_round";

// ── demo data ─────────────────────────────────────────────────────────────
struct ServerDef {
    const char* name;
    const char* initials;
    Color color;
    const char* topic;
    std::vector<const char*> channels;
    std::vector<const char*> voice;
};

struct FriendDef {
    const char* name;
    const char* initials;
    const char* handle;
    const char* activity;
    Color color;
    int status; // 0 online · 1 idle · 2 do not disturb · 3 offline
};

const std::vector<ServerDef>& servers();
const std::vector<FriendDef>& friends();

int selected_server(Ui& ui);
const ServerDef& current_server(Ui& ui);
std::string selected_channel(Ui& ui);
const FriendDef* find_friend(std::string_view name);
const FriendDef* selected_friend(Ui& ui);

// ── shared chrome ─────────────────────────────────────────────────────────
Element label(Ui& ui, std::string value, float size, Color color,
              const char* weight = "regular", bool markdown = false);

Element icon(const char* svg, float size, Color tint);

Color status_color(int status);

// Circle avatar with initials, a soft gradient and an optional status dot.
Element avatar(Ui& ui, std::string_view initials, Color color, float size,
                Color ring, int status = -1);

Element clickable(Element el, Color background, Color hover, float radius);

Element icon_button(const char* svg, float icon_size, float box, Color tint,
                    Color hover_background,
                    std::function<void()> on_click = {});

// ── views ─────────────────────────────────────────────────────────────────
Element server_rail(Ui& ui);
Element channel_sidebar(Ui& ui);
Element chat_area(Ui& ui);
Element friends_panel(Ui& ui);
Element call_overlay(Ui& ui);
Element build_discord(Ui& ui);

} // namespace discord_example
