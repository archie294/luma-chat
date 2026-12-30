// SPDX-License-Identifier: MIT
#include "providers/twitch/TwitchGiftNotice.hpp"

#include "Test.hpp"

namespace {

using namespace chatterino::activityfeed;

TEST(TwitchGiftNotice, DistinguishesGiftNoticesFromOtherActivity)
{
    for (const auto *kind : {u"sub", u"resub", u"raid", u"bitsbadgetier",
                             u"sharedchatnotice", u""})
        EXPECT_EQ(giftNotice(kind, {}), GiftNotice::None);

    for (const auto *kind : {u"subgift", u"anonsubgift"})
    {
        EXPECT_EQ(giftNotice(kind, {}), GiftNotice::Single);
        EXPECT_EQ(giftNotice(kind, u"0"), GiftNotice::Single);
        EXPECT_EQ(giftNotice(kind, u"4645652708379472175"), GiftNotice::Recipient);
    }
    for (const auto *kind : {u"submysterygift", u"anonsubmysterygift"})
    {
        EXPECT_EQ(giftNotice(kind, {}), GiftNotice::Bundle);
        EXPECT_EQ(giftNotice(kind, u"4645652708379472175"), GiftNotice::Bundle);
    }
}

TEST(TwitchGiftNotice, RecognizesAnonymousGiftsByNoticeOrSender)
{
    EXPECT_TRUE(isAnonymousGift(u"anonsubgift", {}));
    EXPECT_TRUE(isAnonymousGift(u"anonsubmysterygift", {}));
    EXPECT_TRUE(isAnonymousGift(u"subgift", u"274598607"));
    EXPECT_TRUE(isAnonymousGift(u"submysterygift", u"274598607"));
    EXPECT_FALSE(isAnonymousGift(u"subgift", u"42"));
    EXPECT_FALSE(isAnonymousGift(u"submysterygift", u"42"));
}

}  // namespace
