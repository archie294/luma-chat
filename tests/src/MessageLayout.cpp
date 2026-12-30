// SPDX-FileCopyrightText: 2024 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "messages/layouts/MessageLayout.hpp"

#include "Application.hpp"
#include "controllers/accounts/AccountController.hpp"
#include "messages/layouts/MessageLayoutContext.hpp"
#include "messages/layouts/MessageLayoutElement.hpp"
#include "messages/LumaHighlights.hpp"
#include "messages/Message.hpp"
#include "messages/MessageBuilder.hpp"
#include "messages/MessageElement.hpp"
#include "mocks/BaseApplication.hpp"
#include "providers/twitch/TwitchBadge.hpp"
#include "singletons/Fonts.hpp"
#include "singletons/Settings.hpp"
#include "singletons/Theme.hpp"
#include "singletons/WindowManager.hpp"
#include "Test.hpp"

#include <QDebug>
#include <QString>

#include <memory>

using namespace chatterino;

namespace {

class MockApplication : public mock::BaseApplication
{
public:
    MockApplication()
        : windowManager(this->args, this->paths_, this->settings, this->theme,
                        this->fonts)
    {
    }

    WindowManager *getWindows() override
    {
        return &this->windowManager;
    }

    AccountController *getAccounts() override
    {
        return &this->accounts;
    }

    AccountController accounts;
    WindowManager windowManager;
};

constexpr int WIDTH = 300;

class MessageLayoutTest
{
public:
    // "aaaaaaaa bbbbbbbb cccccccc"
    MessageLayoutTest(const QString &text)
    {
        MessageBuilder builder;
        builder.append(
            std::make_unique<TextElement>(text, MessageElementFlag::Text));
        this->layout = std::make_unique<MessageLayout>(builder.release());
        MessageColors colors;
        this->layout->layout(
            {
                .messageColors = colors,
                .flags = MessageElementFlag::Text,
                .width = WIDTH,
                .scale = 1,
                .imageScale = 1,
                .selectedChannel = nullptr,
                .message = *this->layout->getMessage(),
            },
            false);
    }

    MockApplication mockApplication;
    std::unique_ptr<MessageLayout> layout;
};

}  // namespace

TEST(LumaHighlights, ModeratorsAndSharedChat)
{
    Message message;
    message.loginName = "example";
    message.twitchBadges.emplace_back("vip", "1");
    EXPECT_FALSE(isLumaModeratorMessage(message));

    message.twitchBadges.emplace_back("moderator", "1");
    EXPECT_TRUE(isLumaModeratorMessage(message));
    message.twitchBadges.clear();
    message.sharedChatSourceBadges =
        std::make_unique<const std::vector<TwitchBadge>>(
            std::vector<TwitchBadge>{{"lead_moderator", "1"}});
    EXPECT_TRUE(isLumaModeratorMessage(message));
    message.flags.set(MessageFlag::ModerationAction);
    EXPECT_FALSE(isLumaModeratorMessage(message));
}

TEST(LumaHighlights, LinksOnlyInTheSendersMessage)
{
    using Flag = MessageElementFlag;
    Message message;
    message.loginName = "example";
    auto append = [&](MessageElementFlags flags, Link::Type type) {
        auto el = std::make_unique<TextElement>("example.com", flags);
        el->setLink({type, "https://example.com"});
        message.elements.push_back(std::move(el));
    };

    append(Flag::Text, Link::UserInfo);
    append({Flag::Text, Flag::RepliedMessage}, Link::Url);
    append({Flag::Text, Flag::BadgeChannelAuthority}, Link::Url);
    append({Flag::Text, Flag::Username}, Link::Url);
    EXPECT_FALSE(isLumaLinkMessage(message));
    append(Flag::Text, Link::Url);
    EXPECT_TRUE(isLumaLinkMessage(message));
    message.flags.set(MessageFlag::System);
    EXPECT_FALSE(isLumaLinkMessage(message));
}

TEST(LumaHighlights, BitsRequireContributionMetadata)
{
    Message message;
    message.messageText = "Cheer100";
    message.twitchBadges.emplace_back("bits", "100");
    EXPECT_FALSE(isLumaBitsMessage(message));
    message.flags.set(MessageFlag::CheerMessage);
    EXPECT_FALSE(isLumaBitsMessage(message));
    message.bits = 100;
    EXPECT_TRUE(isLumaBitsMessage(message));  // Anonymous cheer
    message.loginName = "example";
    EXPECT_TRUE(isLumaBitsMessage(message));
    message.flags.set(MessageFlag::Disabled);
    EXPECT_FALSE(isLumaBitsMessage(message));
    message.flags.set(MessageFlag::Disabled, false);
    message.flags.set(MessageFlag::System);
    EXPECT_FALSE(isLumaBitsMessage(message));
}

TEST(LumaHighlights, DistinguishesBitsRewardsFromChannelPoints)
{
    Message message;
    message.loginName = "example";
    message.reward = std::make_shared<ChannelPointReward>(QJsonObject{
        {"reward", QJsonObject{{"pricing_type", "BITS"}, {"bits_cost", 25}}}});
    EXPECT_TRUE(isLumaBitsMessage(message));
    message.reward->cost = 0;
    EXPECT_FALSE(isLumaBitsMessage(message));
    message.reward->cost = 25;
    message.reward->isBits = false;
    EXPECT_FALSE(isLumaBitsMessage(message));
}

TEST(TextElement, BasicCase)
{
    auto test = MessageLayoutTest("abc");

    // Simulate we are clicking on the first word
    auto point = QPoint(WIDTH / 20, test.layout->getHeight() / 2);

    const auto *hoveredElement = test.layout->getElementAt(point);
    ASSERT_NE(hoveredElement, nullptr);

    const auto [wordStart, wordEnd] =
        test.layout->getWordBounds(hoveredElement, point);

    EXPECT_EQ(wordStart, 0);
    EXPECT_EQ(wordEnd, 3);
}
