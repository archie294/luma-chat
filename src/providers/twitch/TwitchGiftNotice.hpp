// SPDX-License-Identifier: MIT
#pragma once

#include <QStringView>

namespace chatterino::activityfeed {

// The live feed and restored channel history must agree on which gift
// notices belong in the timeline. A community gift also sends one
// subgift per recipient, which is still useful in the chat itself.
enum class GiftNotice { None, Single, Bundle, Recipient };

inline GiftNotice giftNotice(QStringView kind, QStringView communityID)
{
    if (kind == u"submysterygift" || kind == u"anonsubmysterygift")
        return GiftNotice::Bundle;
    if (kind == u"subgift" || kind == u"anonsubgift")
        return communityID.isEmpty() || communityID == u"0"
                   ? GiftNotice::Single
                   : GiftNotice::Recipient;
    return GiftNotice::None;
}

inline bool isAnonymousGift(QStringView kind, QStringView userID)
{
    return userID == u"274598607" || kind == u"anonsubgift" ||
           kind == u"anonsubmysterygift";
}

}  // namespace chatterino::activityfeed
