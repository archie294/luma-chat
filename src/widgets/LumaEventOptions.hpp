// SPDX-License-Identifier: MIT
#pragma once

#include "singletons/Settings.hpp"

namespace chatterino {

// One list drives both the persistent switches in Essentials and the
// temporary, single-category filter on the activity panel.
enum class LumaEventIcon { Star, Gift, Gem, Raid, Heart, Chat, Reward, Milestone, Notice, Share };

struct LumaEventOption {
    LumaEventIcon icon;
    const char *label;
    BoolSetting Settings::*setting;
    const char *keywords;
};

inline constexpr LumaEventOption LUMA_EVENTS[] = {
    {LumaEventIcon::Star, "Subscriptions", &Settings::lumaShowSubs, "subs resubs prime"},
    {LumaEventIcon::Gift, "Gift subs", &Settings::lumaShowGifts, "gifted anonymous bundles"},
    {LumaEventIcon::Gem, "Bits and support", &Settings::lumaShowCheers, "cheers paid"},
    {LumaEventIcon::Raid, "Raids", &Settings::lumaShowRaids, ""},
    {LumaEventIcon::Heart, "Follows", &Settings::lumaShowFollows, "followers"},
    {LumaEventIcon::Chat, "First chats", &Settings::lumaShowFirstChats, ""},
    {LumaEventIcon::Reward, "Rewards", &Settings::lumaShowRewards, "redemptions points"},
    {LumaEventIcon::Milestone, "Milestones", &Settings::lumaShowMilestones, "badges streaks"},
    {LumaEventIcon::Notice, "Announcements", &Settings::lumaShowAnnouncements, ""},
    {LumaEventIcon::Share, "Shares", &Settings::lumaShowShares, ""},
};

}  // namespace chatterino
