// SPDX-License-Identifier: MIT
#include "widgets/LumaActivity.hpp"

#include "Application.hpp"
#include "messages/Message.hpp"
#include "providers/twitch/ActivityChannel.hpp"
#include "singletons/Settings.hpp"
#include "singletons/WindowManager.hpp"
#include "widgets/LumaEventOptions.hpp"
#include "widgets/Notebook.hpp"
#include "widgets/Window.hpp"
#include "widgets/splits/Split.hpp"

#include <pajlada/signals/scoped-connection.hpp>
#include <pajlada/signals/signalholder.hpp>
#include <QActionGroup>
#include <QBoxLayout>
#include <QComboBox>
#include <QHash>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSet>
#include <QStyledItemDelegate>
#include <QTextLayout>
#include <QTimer>
#include <QToolButton>
#include <algorithm>

namespace chatterino {

QPixmap lumaPulseIcon(bool active)
{
    QPixmap image(72, 72);
    image.fill(Qt::transparent);
    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(3, 3);
    p.setPen(Qt::NoPen);
    if (active)
    {
        p.setBrush(QColor("#352950"));
        p.drawRoundedRect(QRectF(0, 0, 24, 24), 6, 6);
    }
    p.setPen(QPen(QColor(active ? "#d3baff" : "#b5b6ca"), 1.65,
                  Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPolyline(QPolygonF{{3, 12}, {7, 12}, {10, 5}, {14, 19},
                             {17, 12}, {21, 12}});
    return image;
}

namespace {

using activityfeed::EventType;
constexpr int MaxEvents = 80;
constexpr int HistoryLength = 120;
enum Roles { Kind = Qt::UserRole, Room, When, Key, Actor, Summary, Symbol };
using Glyph = LumaEventIcon;

struct EventStyle {
    QString title;
    Glyph symbol;
};

EventStyle eventStyle(EventType type)
{
    switch (type)
    {
        case EventType::Follow: return {"Follow", Glyph::Heart};
        case EventType::Share: return {"Share", Glyph::Share};
        case EventType::Sub: return {"Subscription", Glyph::Star};
        case EventType::GiftSub: return {"Gift sub", Glyph::Gift};
        case EventType::Paid: return {"Support", Glyph::Gem};
        case EventType::Raid: return {"Raid", Glyph::Raid};
        case EventType::Redemption: return {"Reward", Glyph::Reward};
        case EventType::Milestone: return {"Milestone", Glyph::Milestone};
    }
    return {"Activity", Glyph::Notice};
}

QColor eventColor(Glyph icon)
{
    switch (icon)
    {
        case Glyph::Star: return QColor("#c2a4ff");
        case Glyph::Gift: return QColor("#ff9fc4");
        case Glyph::Gem: return QColor("#ffcd56");
        case Glyph::Raid: return QColor("#ffac73");
        case Glyph::Heart: return QColor("#ff89a7");
        case Glyph::Chat: return QColor("#78c9ff");
        case Glyph::Reward:
        case Glyph::Milestone: return QColor("#f4c969");
        default: return QColor("#99acf9");
    }
}

// Only summarize recognized Twitch notice wording. The original text stays
// available in the tooltip and to screen readers.
struct Preview {
    EventStyle style;
    QString actor;
    QString summary;
};

Preview previewFor(const Message &message, const QString &text, EventStyle style)
{
    auto actor = message.localizedName.isEmpty() ? message.displayName
                                                 : message.localizedName;
    if (actor.isEmpty())
        actor = message.loginName;
    auto action = text;
    const bool system = message.flags.has(MessageFlag::System);
    if (system && actor.isEmpty())
    {
        static const QRegularExpression prefix(
            R"(^(An anonymous user|[\p{L}\p{N}_-]+) (?=(?:is gifting|gifted|subscribed|resubscribed|cheered|raided|followed|earned|redeemed)\b))",
            QRegularExpression::CaseInsensitiveOption);
        actor = prefix.match(text).captured(1);
    }
    if (!actor.isEmpty() && (action.startsWith(actor + ": ", Qt::CaseInsensitive) ||
                            (system && action.startsWith(actor + " ", Qt::CaseInsensitive))))
    {
        action = action.mid(actor.size()).trimmed();
        if (action.startsWith(':'))
            action = action.mid(1).trimmed();
    }

    if (style.symbol == Glyph::Star && system &&
        (action.startsWith("gifted ", Qt::CaseInsensitive) ||
         action.startsWith("is gifting ", Qt::CaseInsensitive)))
        style = eventStyle(EventType::GiftSub);

    if (style.symbol == Glyph::Star && !actor.isEmpty())
    {
        static const QRegularExpression plan(R"(\b(Prime|Tier [123])\b)",
                                            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression duration(R"((\d+)\s+months?\b)");
        const auto tier = system ? plan.match(action).captured(1) : QString();
        const auto months = system ? duration.match(action).captured(1) : QString();
        action = QStringLiteral("Subscribed");
        if (!months.isEmpty())
            action = months + "-month sub";
        if (!tier.isEmpty())
            action += QStringLiteral(" · ") + tier;
    }
    else if (style.symbol == Glyph::Gift)
    {
        static const QRegularExpression count(R"((?:is gifting|gifted)\s+(\d+)\s+(?:Tier [123] )?subs?\b)",
                                             QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression to(R"(\bsub to ([\p{L}\p{N}_-]+))",
                                          QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression duration(R"(\b(\d+)\s+months?\s+of\b)",
                                                QRegularExpression::CaseInsensitiveOption);
        const auto gifts = count.match(action).captured(1);
        const auto recipient = to.match(action).captured(1);
        const auto months = duration.match(action).captured(1);
        if (!gifts.isEmpty())
            action = gifts == "1" ? QString("Gifted a sub") : "Gifted " + gifts + " subs";
        else if (!recipient.isEmpty())
            action = months.isEmpty() ? "Gifted a sub to " + recipient
                                      : "Gifted " + months + " months to " + recipient;
        else
            action = action.section('!', 0, 0);
    }
    else if (style.symbol == Glyph::Gem)
    {
        if (message.bits != 0)
            action = QString("Cheered %1 %2").arg(message.bits).arg(message.bits == 1 ? "bit" : "bits");
        else if (action.startsWith("cheered ", Qt::CaseInsensitive))
            action = action.section(':', 0, 0);
        else if (!system)
            action = style.title + QStringLiteral(" · ") + action;
    }
    else if (style.symbol == Glyph::Chat || style.symbol == Glyph::Notice)
    {
        action = style.title + QStringLiteral(" · ") + action;
    }
    if (action.isEmpty())
        action = style.title;
    else if (system)
        action[0] = action.at(0).toUpper();
    return {std::move(style), actor, action};
}

// A single painted timeline, with no widget or image download per event.
void drawEventIcon(QPainter &p, Glyph icon, QPointF center, qreal diameter)
{
    p.save();
    p.translate(center);
    p.scale(diameter / 28, diameter / 28);
    const auto color = eventColor(icon);
    auto tint = color;
    tint.setAlpha(33);
    p.setPen(Qt::NoPen);
    p.setBrush(tint);
    p.drawEllipse(QPointF(), 14, 14);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(color, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    QPainterPath path;
    switch (icon)
    {
        case Glyph::Star:
            p.drawPolygon(QPolygonF{{0,-7},{2.2,-2.4},{7,-1.7},{3.5,1.7},
                {4.3,6.6},{0,4.2},{-4.3,6.6},{-3.5,1.7},{-7,-1.7},{-2.2,-2.4}});
            break;
        case Glyph::Gift:
            p.drawRoundedRect(QRectF(-7,-2.5,14,3.5),1,1);
            p.drawRoundedRect(QRectF(-5.7,1,11.4,5.8),1,1);
            p.drawLine(QPointF(0,-2.5), QPointF(0,6.8));
            path.moveTo(0,-2.5);
            path.cubicTo(-7,-2.5,-4,-11,0,-2.5);
            path.cubicTo(7,-2.5,4,-11,0,-2.5);
            break;
        case Glyph::Gem:
        case Glyph::Reward:
            p.drawPolygon(QPolygonF{{-7,-1.8},{-4,-5.6},{4,-5.6},{7,-1.8},{0,6.6}});
            p.drawLine(QPointF(-7,-1.8),QPointF(7,-1.8));
            p.drawPolyline(QPolygonF{{-2.5,-1.8},{0,6},{2.5,-1.8}});
            break;
        case Glyph::Raid:
            p.drawPolygon(QPolygonF{{1,-7},{-6,1},{-1,1},{-2,7},{6,-1},{1,-1}});
            break;
        case Glyph::Heart:
            path.moveTo(0,6);
            path.cubicTo(-14,-3,-4,-10,0,-4);
            path.cubicTo(4,-10,14,-3,0,6);
            break;
        case Glyph::Chat:
            path.moveTo(-6,6);
            path.lineTo(-6,-3);
            path.quadTo(-6,-6,-3,-6);
            path.lineTo(4,-6);
            path.quadTo(7,-6,7,-3);
            path.lineTo(7,1);
            path.quadTo(7,4,4,4);
            path.lineTo(-2,4);
            path.closeSubpath();
            p.drawLine(-2,-1,3,-1);
            break;
        case Glyph::Milestone:
            p.drawEllipse(QPointF(0,-2),4.6,4.6);
            p.drawPolyline(QPolygonF{{-3,2},{-4,7},{0,5},{4,7},{3,2}});
            break;
        case Glyph::Share:
            p.drawPolyline(QPolygonF{{-5,5},{5,-5},{-3,-5}});
            p.drawLine(5,-5,5,3);
            break;
        case Glyph::Notice:
            p.drawPolygon(QPolygonF{{-6,-2.5},{-2,-2.5},{6,-6},{6,5},{-2,2},{-6,2}});
            p.drawLine(-4,2,-2,6);
            break;
    }
    if (!path.isEmpty())
        p.drawPath(path);
    p.restore();
}


class ActivityRow final : public QStyledItemDelegate
{
public:
    explicit ActivityRow(QListWidget *view)
        : QStyledItemDelegate(view)
        , view_(view)
    {
    }

    QSize sizeHint(const QStyleOptionViewItem &, const QModelIndex &index) const override
    {
        const int w = this->view_->viewport()->width();
        return {w, 51 + 16 * static_cast<int>(summaryLines(index, w).size())};
    }

    void paint(QPainter *p, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->translate(option.rect.topLeft());
        const auto w = option.rect.width();
        const auto h = option.rect.height();
        const bool hover = option.state.testFlag(QStyle::State_MouseOver);
        const bool focus = option.state.testFlag(QStyle::State_HasFocus);
        if (hover || focus)
        {
            p->setPen(focus ? QPen(QColor("#756299")) : QPen(Qt::NoPen));
            p->setBrush(QColor("#222335"));
            p->drawRoundedRect(QRectF(0.5, 1.5, w - 2, h - 3), 8, 8);
        }

        const auto symbol = static_cast<Glyph>(index.data(Symbol).toInt());
        const int x = w < 170 ? 14 : 18;
        const int diameter = w < 170 ? 22 : 27;
        p->setPen(QPen(QColor("#34354b"), 1));
        if (this->hasNeighbour(index.row(), -1))
            p->drawLine(QPointF(x + 0.5, 0), QPointF(x + 0.5, 20 - diameter / 2));
        if (this->hasNeighbour(index.row(), 1))
            p->drawLine(QPointF(x + 0.5, 26 + diameter / 2), QPointF(x + 0.5, h));
        drawEventIcon(*p, symbol, QPointF(x + 0.5, 23), diameter);

        const int left = contentLeft(w);
        const int width = w - left - 6;
        auto name = index.data(Actor).toString();
        if (name.isEmpty())
            name = index.data(Kind).toString();
        p->setFont(rowFont(13, QFont::DemiBold));
        p->setPen(QColor("#f1f0fc"));
        p->drawText(QRect(left, 6, width, 19), Qt::AlignVCenter | Qt::AlignLeft,
                    p->fontMetrics().elidedText(name, Qt::ElideRight, width));

        p->setFont(rowFont(12));
        p->setPen(eventColor(symbol));
        int y = 25;
        for (const auto &line : summaryLines(index, w))
        {
            p->drawText(QRect(left, y, width, 16), Qt::AlignVCenter | Qt::AlignLeft, line);
            y += 16;
        }

        p->setFont(rowFont(11));
        p->setPen(QColor("#a0a5bf"));
        const auto when = index.data(When).toDateTime().toLocalTime();
        const auto time = when.toString(when.date() == QDate::currentDate()
                                            ? "HH:mm"
                                            : "d MMM");
        const auto room = "#" + index.data(Room).toString();
        const auto metrics = p->fontMetrics();
        const QRect foot(left, y + 2, width, 16);
        p->drawText(foot, Qt::AlignVCenter | Qt::AlignLeft,
                    metrics.elidedText(room, Qt::ElideRight,
                                       width - metrics.horizontalAdvance(time) - 6));
        p->drawText(foot, Qt::AlignVCenter | Qt::AlignRight, time);
        p->restore();
    }

private:
    static QFont rowFont(int size, QFont::Weight weight = QFont::Normal)
    {
        QFont font("Segoe UI");
        font.setPixelSize(size);
        font.setWeight(weight);
        return font;
    }

    static int contentLeft(int w)
    {
        return w < 170 ? 32 : 40;
    }

    static QStringList summaryLines(const QModelIndex &index, int w)
    {
        const auto text = index.data(Summary).toString();
        const auto width = std::max(1, w - contentLeft(w) - 6);
        const auto font = rowFont(12);
        const QFontMetrics metrics(font);
        if (metrics.horizontalAdvance(text) <= width)
            return {text};

        QTextLayout layout(text, font);
        QTextOption option;
        option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        layout.setTextOption(option);
        layout.beginLayout();
        auto line = layout.createLine();
        line.setLineWidth(width);
        layout.endLayout();
        const int end = line.textLength();
        if (end >= text.size())
            return {text};
        return {text.left(end).trimmed(),
                metrics.elidedText(text.mid(end).trimmed(), Qt::ElideRight, width)};
    }

    bool hasNeighbour(int row, int direction) const
    {
        for (int i = row + direction; i >= 0 && i < this->view_->count(); i += direction)
        {
            if (!this->view_->isRowHidden(i))
                return true;
        }
        return false;
    }

    QListWidget *view_;
};

class ActivityList final : public QListWidget
{
public:
    using QListWidget::QListWidget;

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QListWidget::resizeEvent(event);
        // Qt can reuse old heights in a vertical list when only the width
        // changes. Re-wrap our variable-height summaries at the new width.
        if (event->size().width() != event->oldSize().width())
            this->scheduleDelayedItemsLayout();
    }
};

class ChannelSelector final : public QComboBox
{
public:
    explicit ChannelSelector(QWidget *parent)
        : QComboBox(parent)
    {
        this->setFixedHeight(31);
        this->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        this->setAttribute(Qt::WA_Hover);
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setBrush(QColor(this->underMouse() ? "#26263a" : "#1d1e2c"));
        p.setPen(QColor(this->hasFocus() ? "#9876ce" : "#303147"));
        p.drawRoundedRect(QRectF(this->rect()).adjusted(0.5, 0.5, -0.5, -0.5), 7, 7);
        p.setPen(QPen(QColor("#bca3f9"), 1.4, Qt::SolidLine, Qt::RoundCap,
                      Qt::RoundJoin));
        p.drawPolygon(QPolygonF{{10, 13}, {16, 10}, {22, 13}, {16, 16}});
        p.drawPolyline(QPolygonF{{10, 16.5}, {16, 19.5}, {22, 16.5}});
        p.drawPolyline(QPolygonF{{10, 20}, {16, 23}, {22, 20}});

        QFont font("Segoe UI");
        font.setPixelSize(12);
        font.setWeight(QFont::Medium);
        p.setFont(font);
        p.setPen(QColor("#dcdcee"));
        const auto textRect = this->rect().adjusted(30, 0, -25, 0);
        p.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter,
                   p.fontMetrics().elidedText(this->currentText(), Qt::ElideRight,
                                              textRect.width()));
        p.translate(this->width() - 15, 16);
        p.setPen(QPen(QColor("#b1b3ca"), 1.5, Qt::SolidLine, Qt::RoundCap,
                      Qt::RoundJoin));
        p.drawPolyline(QPolygonF{{-4, -2}, {0, 2}, {4, -2}});
    }
};

QIcon filterIcon()
{
    QPixmap icon(48, 48);
    icon.fill(Qt::transparent);
    QPainter p(&icon);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(3, 3);
    p.setPen(QPen(QColor("#c6bfdd"), 1.4, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(2, 5, 4, 5);
    p.drawLine(8, 5, 14, 5);
    p.drawEllipse(QPointF(6, 5), 1.8, 1.8);
    p.drawLine(2, 11, 8, 11);
    p.drawLine(12, 11, 14, 11);
    p.drawEllipse(QPointF(10, 11), 1.8, 1.8);
    return QIcon(icon);
}

class ActivityPanel final : public QFrame
{
public:
    explicit ActivityPanel(QWidget *parent)
        : QFrame(parent)
    {
        this->setObjectName("LumaActivity");
        this->setStyleSheet(R"(
            #LumaActivity { background: #14151e; border: 1px solid #2d2f42;
                            border-radius: 11px; }
            #LumaActivity QLabel { color: #f4f3ff; font: 13px "Segoe UI";
                                   background: transparent; border: none; }
            #LumaActivity #Heading { font-weight: 600; font-size: 15px; padding-left: 5px; }
            #LumaActivity #Hint { color: #a6a9c3; font-size: 12px; }
            #LumaActivity QToolButton { color: #b6b8cc; border: 0; border-radius: 6px;
                                        font: 19px "Segoe UI"; background: transparent; }
            #LumaActivity QToolButton:hover, #LumaActivity QToolButton:focus,
            #LumaActivity QToolButton:pressed { color: white; background: #302943; }
            #LumaActivity QToolButton::menu-indicator { image: none; width: 0; }
            #LumaActivity #SelectedType { background: #33284d; color: #dcc8ff;
                padding: 3px 7px; font: 11px "Segoe UI"; border-radius: 6px; }
            #LumaActivity #SelectedType:hover { background: #493568; }
            #LumaActivity QMenu, #LumaActivity QComboBox QAbstractItemView {
                background: #202130; color: #e2e1f6; font: 12px "Segoe UI";
                border: 1px solid #3b3c54; padding: 4px; outline: none;
                selection-background-color: #40325d; selection-color: #ffffff; }
            #LumaActivity QMenu::item { padding: 6px 15px 6px 25px; border-radius: 4px; }
            #LumaActivity QMenu::item:selected { background: #40325d; }
            #LumaActivity QMenu::separator { height: 1px; background: #3b3c54; margin: 4px; }
            #LumaActivity QComboBox QAbstractItemView::item { padding: 5px; }
            #LumaActivity QListWidget { border: 0; background: transparent; outline: none; }
            #LumaActivity QScrollBar:vertical { background: transparent; width: 5px; }
            #LumaActivity QScrollBar::handle:vertical { background: #49495f;
                min-height: 20px; border-radius: 2px; }
            #LumaActivity QScrollBar::add-line:vertical,
            #LumaActivity QScrollBar::sub-line:vertical { height: 0; }
            #LumaActivity QScrollBar::add-page:vertical,
            #LumaActivity QScrollBar::sub-page:vertical { background: transparent; }
        )");
        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(8, 8, 8, 7);
        layout->setSpacing(6);
        this->activeType_ = new QToolButton(this);
        this->activeType_->setObjectName("SelectedType");
        this->activeType_->setToolTip(tr("Show all event types"));
        this->activeType_->setAccessibleName(this->activeType_->toolTip());
        this->activeType_->setCursor(Qt::PointingHandCursor);
        this->activeType_->hide();
        auto *line = new QHBoxLayout;
        line->setSpacing(3);
        auto *title = new QLabel(tr("Activity"), this);
        title->setObjectName("Heading");
        line->addWidget(title, 1);
        line->addWidget(this->makeEventFilter());
        auto *close = new QToolButton(this);
        close->setText(QStringLiteral("×"));
        close->setAccessibleName(tr("Hide activity feed"));
        close->setToolTip(close->accessibleName());
        close->setFixedSize(26, 26);
        close->setCursor(Qt::PointingHandCursor);
        QObject::connect(close, &QToolButton::clicked, this, [] {
            getSettings()->lumaActivityFeed.setValue(false);
        });
        line->addWidget(close);
        layout->addLayout(line);

        this->filter_ = new ChannelSelector(this);
        this->filter_->setAccessibleName(tr("Filter activity by channel"));
        this->filter_->setCursor(Qt::PointingHandCursor);
        this->filter_->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        this->filter_->addItem(tr("All channels"), QString());
        layout->addWidget(this->filter_);
        layout->addWidget(this->activeType_, 0, Qt::AlignLeft);
        this->list_ = new ActivityList(this);
        this->list_->setAccessibleName(tr("Recent activity"));
        this->list_->setItemDelegate(new ActivityRow(this->list_));
        this->list_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        this->list_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        this->list_->setMouseTracking(true);
        this->list_->setCursor(Qt::PointingHandCursor);
        this->list_->setSelectionMode(QAbstractItemView::NoSelection);
        layout->addWidget(this->list_, 1);
        this->empty_ = new QWidget(this);
        auto *empty = new QVBoxLayout(this->empty_);
        empty->setContentsMargins(6, 5, 6, 20);
        empty->addStretch();
        auto *pulse = new QLabel(this->empty_);
        pulse->setPixmap(lumaPulseIcon(true).scaled(42, 42, Qt::KeepAspectRatio,
                                                   Qt::SmoothTransformation));
        empty->addWidget(pulse, 0, Qt::AlignHCenter);
        this->emptyTitle_ = new QLabel(this->empty_);
        this->emptyTitle_->setWordWrap(true);
        this->emptyTitle_->setAlignment(Qt::AlignCenter);
        empty->addWidget(this->emptyTitle_);
        this->emptyHint_ = new QLabel(this->empty_);
        this->emptyHint_->setObjectName("Hint");
        this->emptyHint_->setAlignment(Qt::AlignCenter);
        this->emptyHint_->setWordWrap(true);
        empty->addWidget(this->emptyHint_);
        empty->addStretch(2);
        layout->addWidget(this->empty_, 1);
        QObject::connect(this->filter_, &QComboBox::currentIndexChanged, this,
                         [this] { this->filterItems(); });
        QObject::connect(this->list_, &QListWidget::itemClicked, this,
                         &ActivityPanel::visitChannel);
        QObject::connect(this->list_, &QListWidget::itemActivated, this,
                         &ActivityPanel::visitChannel);
        this->filterItems();

        // Let WindowManager finish restoring all saved tabs before attaching.
        this->hide();
        QTimer::singleShot(0, this, [this, parent] {
            parent->installEventFilter(this);
            getSettings()->lumaActivityFeed.connect(
                [this](bool, auto) { this->adapt(); }, this->settings_);
        });
    }

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::Resize && watched == this->parentWidget())
        {
            this->adapt();
        }
        return QFrame::eventFilter(watched, event);
    }

private:
    QToolButton *makeEventFilter()
    {
        auto *button = new QToolButton(this);
        button->setAccessibleName(tr("Filter by event type"));
        button->setToolTip(button->accessibleName());
        button->setIcon(filterIcon());
        button->setIconSize(QSize(16, 16));
        button->setFixedSize(26, 26);
        button->setPopupMode(QToolButton::InstantPopup);
        button->setCursor(Qt::PointingHandCursor);
        auto *menu = new QMenu(button);
        auto *group = new QActionGroup(menu);
        button->setMenu(menu);

        auto add = [this, menu, group](const QString &title, int type) {
            auto *action = menu->addAction(title);
            action->setCheckable(true);
            group->addAction(action);
            action->setChecked(type < 0);
            QObject::connect(action, &QAction::triggered, this, [this, type, title] {
                this->eventType_ = type;
                this->activeType_->setText(title + QStringLiteral("   ×"));
                this->activeType_->setVisible(type >= 0);
                this->filterItems();
                this->list_->scrollToTop();
            });
            return action;
        };
        auto *all = add(tr("All events"), -1);
        QObject::connect(this->activeType_, &QToolButton::clicked, all, &QAction::trigger);
        menu->addSeparator();
        for (const auto &option : LUMA_EVENTS)
        {
            const int type = static_cast<int>(option.icon);
            auto *action = add(tr(option.label), type);
            auto &setting = getSettings()->*option.setting;
            setting.connect([this, action, type, all](bool enabled) {
                action->setVisible(enabled);
                if (enabled)
                    this->hiddenTypes_.remove(type);
                else
                    this->hiddenTypes_.insert(type);
                if (!enabled && this->eventType_ == type)
                    all->trigger();
                // The initial settings callbacks run before the list exists.
                else if (this->list_)
                    this->filterItems();
            }, this->settings_);
        }
        return button;
    }

    void adapt()
    {
        // Reserve the channel column before dividing the remaining space.
        const int width = this->parentWidget()->width();
        const bool enabled = getSettings()->lumaActivityFeed;
        const bool show = enabled && width >= 520;
        this->setFixedWidth(std::clamp((width - 150) * 31 / 100, 158, 292));
        this->setVisible(show);
        if (!enabled)
        {
            this->sources_.clear();
            this->connections_.clear();
            this->feed_.reset();
            return;
        }
        if (!show || this->feed_)
        {
            return;
        }
        activityfeed::Config config;
        config.allOpen = true;
        config.disabled.clear();
        this->feed_ = activityfeed::Feed::create(std::move(config));
        this->connections_.emplace_back(this->feed_->messageAppended.connect(
            [this](const MessagePtr &message, auto) {
                this->receiveEvent(message);
            }));
        this->connections_.emplace_back(this->feed_->messageReplaced.connect(
            [this](size_t, const MessagePtr &before, const MessagePtr &after) {
                this->remove(before);
                this->receiveEvent(after);
            }));
        this->connections_.emplace_back(this->feed_->sourcesChanged.connect(
            [this] { this->syncSources(); }));
        this->syncSources();
    }

    void receiveEvent(const MessagePtr &message)
    {
        auto type = this->feed_->eventType(message);
        auto channel = this->feed_->sourceFor(*message);
        if (type && channel)
        {
            this->append(message, channel->getName(), eventStyle(*type));
        }
    }

    void syncSources()
    {
        this->sources_.clear();
        const auto selected = this->filter_->currentData().toString();
        QSignalBlocker block(this->filter_);
        this->filter_->clear();
        this->filter_->addItem(tr("All channels"), QString());
        for (const auto &source : this->feed_->sources())
        {
            const auto room = source->getName();
            if (this->filter_->findData(room) < 0)
            {
                this->filter_->addItem("#" + room, room);
            }
            auto history = [this, room](const auto &items) {
                for (const auto &item : items)
                {
                    this->receiveChat(item, room, true);
                }
            };
            history(source->getMessageSnapshot(HistoryLength));
            this->sources_.emplace_back(source->messagesAddedAtStart.connect(history));
            this->sources_.emplace_back(source->filledInMessages.connect(history));
            this->sources_.emplace_back(source->messageAppended.connect(
                [this, room](const MessagePtr &item, auto) {
                    this->receiveChat(item, room, false);
                }));
            this->sources_.emplace_back(source->messageReplaced.connect(
                [this, room](size_t, const MessagePtr &before, const MessagePtr &after) {
                    // A chat-side cosmetic refresh can refer to the same IRC ID
                    // as a live event. The feed owns that row and refreshes it.
                    if (!after->flags.has(MessageFlag::Disabled) &&
                        this->liveNotices_[room].contains(messageKey(before)))
                        return;
                    if (this->remove(before))
                    {
                        this->receiveChat(after, room, true);
                    }
                }));
        }
        this->filter_->setCurrentIndex(std::max(0, this->filter_->findData(selected)));
        this->liveNotices_.removeIf([this](auto it) {
            return this->filter_->findData(it.key()) < 0;
        });
        for (int i = this->list_->count() - 1; i >= 0; --i)
        {
            if (this->filter_->findData(this->list_->item(i)->data(Room)) < 0)
            {
                delete this->list_->takeItem(i);
            }
        }
        this->filterItems();
    }

    void receiveChat(const MessagePtr &message, const QString &room, bool history)
    {
        const auto flags = message->flags;
        // Twitch sends one gift notice for every recipient in a bundle.
        // Only its summary belongs on the timeline, including after reopen.
        if (flags.has(MessageFlag::GiftSubRecipient))
            return;
        if (flags.has(MessageFlag::Announcement))
        {
            this->append(message, room, {"Announcement", Glyph::Notice});
        }
        else if (flags.has(MessageFlag::GiftSub) ||
                 flags.has(MessageFlag::Subscription) ||
                 flags.has(MessageFlag::CheerMessage) ||
                 flags.has(MessageFlag::RedeemedChannelPointReward) ||
                 flags.has(MessageFlag::WatchStreak))
        {
            // Never attribute shared-chat payments to the mirrored channel.
            if (flags.has(MessageFlag::SharedMessage))
                return;
            // The live feed handles these notices, including those without
            // IRC IDs. A first chat can also be a cheer or a subscription.
            auto &seen = this->liveNotices_[room];
            const auto key = messageKey(message);
            if (!history)
            {
                seen.append(key);
                if (seen.size() > HistoryLength)
                    seen.removeFirst();
                return;
            }
            if (seen.contains(key))
                return;
            if (flags.has(MessageFlag::GiftSub))
                this->append(message, room, eventStyle(EventType::GiftSub));
            else if (flags.has(MessageFlag::Subscription))
                this->append(message, room, eventStyle(EventType::Sub));
            else if (flags.has(MessageFlag::CheerMessage))
                this->append(message, room, {"Cheer", Glyph::Gem});
            else if (flags.has(MessageFlag::RedeemedChannelPointReward))
                this->append(message, room, eventStyle(EventType::Redemption));
            else if (flags.has(MessageFlag::WatchStreak))
                this->append(message, room, eventStyle(EventType::Milestone));
        }
        else if (flags.has(MessageFlag::FirstMessage))
        {
            this->append(message, room, {"First chat", Glyph::Chat});
        }
    }

    static QString messageKey(const MessagePtr &message)
    {
        if (!message->id.isEmpty())
        {
            return message->channelName + "/" + message->id;
        }
        return message->channelName + "/" + message->parseTime.toString("HH:mm:ss.zzz") +
               "/" + message->messageText.left(180);
    }

    bool remove(const MessagePtr &message)
    {
        const auto key = messageKey(message);
        for (int i = 0; i < this->list_->count(); ++i)
        {
            if (this->list_->item(i)->data(Key).toString() == key)
            {
                delete this->list_->takeItem(i);
                this->filterItems();
                return true;
            }
        }
        return false;
    }

    void append(const MessagePtr &message, const QString &room, const EventStyle &style)
    {
        if (message->flags.has(MessageFlag::Disabled) || room.isEmpty())
        {
            return;
        }
        auto text = message->messageText.simplified();
        if (text.isEmpty())
        {
            text = message->searchText.simplified();
        }
        if (text.isEmpty())
        {
            return;
        }
        auto name = message->localizedName.isEmpty() ? message->displayName
                                                     : message->localizedName;
        if (name.isEmpty())
            name = message->loginName;
        if (!name.isEmpty() && !text.startsWith(name, Qt::CaseInsensitive) &&
            !message->flags.has(MessageFlag::System))
        {
            text.prepend(name + ": ");
        }
        auto when = message->serverReceivedTime;
        if (!when.isValid())
        {
            when = QDateTime::currentDateTime();
            if (message->parseTime.isValid())
            {
                when.setTime(message->parseTime);
                if (when > QDateTime::currentDateTime().addSecs(90))
                    when = when.addDays(-1);
            }
        }
        const auto key = messageKey(message);
        int pos = 0;
        for (int i = 0; i < this->list_->count(); ++i)
        {
            const auto *row = this->list_->item(i);
            if (row->data(Key).toString() == key && row->data(Room).toString() == room)
                return;
            if (row->data(When).toDateTime() > when)
                ++pos;
        }
        if (pos >= MaxEvents)
            return;
        const auto preview = previewFor(*message, text, style);
        auto *row = new QListWidgetItem(text);
        row->setData(Key, key);
        row->setData(Room, room);
        row->setData(When, when);
        row->setData(Kind, preview.style.title);
        row->setData(Symbol, static_cast<int>(preview.style.symbol));
        row->setData(Actor, preview.actor);
        row->setData(Summary, preview.summary);
        row->setData(Qt::AccessibleTextRole,
                     preview.style.title + ", " + room + ", " + text);
        row->setToolTip("<qt>" + text.toHtmlEscaped() + "<br><br>" +
                        when.toLocalTime().toString("ddd d MMM, HH:mm") +
                        QStringLiteral(" · Go to #") +
                        room.toHtmlEscaped() + "</qt>");
        const bool atTop = this->list_->verticalScrollBar()->value() == 0;
        this->list_->insertItem(pos, row);
        if (this->list_->count() > MaxEvents)
            delete this->list_->takeItem(MaxEvents);
        this->filterItems();
        if (atTop)
            this->list_->scrollToTop();
    }

    void filterItems()
    {
        const auto room = this->filter_->currentData().toString();
        int shown = 0;
        for (int i = 0; i < this->list_->count(); ++i)
        {
            auto *row = this->list_->item(i);
            const int type = row->data(Symbol).toInt();
            const bool visible = !this->hiddenTypes_.contains(type) &&
                                 (room.isEmpty() || row->data(Room).toString() == room) &&
                                 (this->eventType_ < 0 || type == this->eventType_);
            row->setHidden(!visible);
            shown += visible;
        }
        this->list_->setVisible(shown > 0);
        if (shown == 0)
        {
            const bool filtered = this->eventType_ >= 0 || !room.isEmpty();
            this->emptyTitle_->setText(filtered ? tr("No matching events")
                                                : tr("Waiting for activity"));
            this->emptyHint_->setText(
                filtered ? tr("Try another filter or wait for new activity.")
                         : tr("Recent events from your open channels will appear here."));
            if (this->hiddenTypes_.size() == std::size(LUMA_EVENTS))
            {
                this->emptyTitle_->setText(tr("All events are hidden"));
                this->emptyHint_->setText(tr("Choose activity events in Settings → Essentials."));
            }
            else if (this->eventType_ == static_cast<int>(Glyph::Heart))
            {
                this->emptyHint_->setText(tr("Twitch follows require an authorized broadcaster or moderator account."));
            }
        }
        this->empty_->setVisible(shown == 0);
    }

    void visitChannel(QListWidgetItem *row)
    {
        const auto room = row->data(Room).toString();
        Split *match = nullptr;
        for (auto *window : getApp()->getWindows()->windows())
        {
            window->getNotebook().forEachSplit([&](Split *split) {
                auto channel = split->getChannel();
                if (match || !channel)
                    return;
                if (channel->getName() == room)
                    match = split;
                else if (auto *multi = dynamic_cast<MultiChannel *>(channel.get()))
                {
                    for (const auto &child : multi->channels())
                        if (child.channel->getName() == room)
                            match = split;
                }
            });
            if (match)
            {
                getApp()->getWindows()->select(match);
                return;
            }
        }
    }

    QToolButton *activeType_ = nullptr;
    int eventType_ = -1;
    QSet<int> hiddenTypes_;
    QLabel *emptyTitle_ = nullptr;
    QLabel *emptyHint_ = nullptr;
    QHash<QString, QStringList> liveNotices_;
    QComboBox *filter_ = nullptr;
    QListWidget *list_ = nullptr;
    QWidget *empty_ = nullptr;
    std::shared_ptr<activityfeed::Feed> feed_;
    std::vector<pajlada::Signals::ScopedConnection> connections_;
    std::vector<pajlada::Signals::ScopedConnection> sources_;
    pajlada::Signals::SignalHolder settings_;
};

}  // namespace

void addLumaActivity(QWidget *container, QHBoxLayout *layout)
{
    layout->addWidget(new ActivityPanel(container));
}

}  // namespace chatterino
