// SPDX-License-Identifier: MIT

#pragma once

#include "singletons/Settings.hpp"
#include "singletons/Theme.hpp"
#include "widgets/helper/SettingsTheme.hpp"
#include "widgets/settingspages/GeneralPageView.hpp"
#include "widgets/settingspages/SettingsPage.hpp"

#include <QScrollArea>
#include <QSignalBlocker>

namespace chatterino {

// Keep the keyboard, focus and accessibility behaviour of a native checkbox.
class LumaSwitch final : public QCheckBox
{
public:
    LumaSwitch(const QString &label, BoolSetting &setting)
        : QCheckBox(label)
    {
        this->setCursor(Qt::PointingHandCursor);
        this->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        setting.connect([this](bool value) { this->setChecked(value); },
                        this->connections_);
        QObject::connect(this, &QCheckBox::clicked, this, [&setting](bool on) {
            setting.setValue(on);
        });
    }

    QSize sizeHint() const override
    {
        return {this->fontMetrics().horizontalAdvance(this->text()) + 56,
                std::max(32, this->fontMetrics().height() + 10)};
    }

protected:
    bool hitButton(const QPoint &point) const override
    {
        return this->rect().contains(point);
    }

    void paintEvent(QPaintEvent *) override
    {
        const auto &colors = settingsTheme();
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const auto area = this->rect();
        const QRectF track(area.width() - 39, (area.height() - 20) / 2, 36, 20);
        painter.setPen(this->underMouse() ? colors.accent : colors.text);
        painter.drawText(area.adjusted(0, 0, -46, 0),
                         Qt::AlignLeft | Qt::AlignVCenter, this->text());
        if (this->hasFocus())
        {
            painter.setPen(colors.accent);
            painter.drawRoundedRect(track.adjusted(-2, -2, 2, 2), 12, 12);
        }
        painter.setPen(Qt::NoPen);
        painter.setBrush(this->isChecked() ? colors.accent : QColor("#484a60"));
        painter.drawRoundedRect(track, 10, 10);
        painter.setBrush(this->isChecked() ? colors.background : colors.text);
        painter.drawEllipse(track.center() + QPointF(this->isChecked() ? 8 : -8, 0),
                            7.0, 7.0);
    }

private:
    pajlada::Signals::SignalHolder connections_;
};

class LumaEssentialsPage final : public SettingsPage
{
public:
    LumaEssentialsPage()
    {
        auto *outer = new QVBoxLayout(this);
        outer->setContentsMargins(22, 12, 6, 0);
        auto *scroll = new QScrollArea;
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->setWidgetResizable(true);
        outer->addWidget(scroll);
        auto *contents = new QWidget;
        scroll->setWidget(contents);
        auto *layout = new QVBoxLayout(contents);
        layout->setContentsMargins(0, 0, 10, 0);
        layout->setSpacing(8);
        auto &settings = *getSettings();
        auto *chat = this->section(layout, "Chat");
        this->addSwitch(chat, "Show activity feed", settings.lumaActivityFeed);
        this->addSwitch(chat, "Highlight messages from moderators",
                        settings.lumaHighlightMods, "mods mod");
        this->addSwitch(chat, "Highlight messages with links",
                        settings.lumaHighlightLinks, "URLs");
        this->addSwitch(chat, "Show timestamps", settings.showTimestamps);

        layout->addSpacing(4);
        auto *look = this->section(layout, "Appearance");
        auto *theme = this->addChoice(look, "Theme");
        auto *themes = getTheme();
        auto refreshThemes = [theme, themes] {
            const QSignalBlocker blocker(theme);
            theme->clear();
            for (const auto &[name, key] : themes->availableThemes())
            {
                theme->addItem(name, key);
            }
            theme->addItem("Follow desktop theme", "System");
            theme->setCurrentIndex(theme->findData(themes->themeName.getValue()));
        };
        themes->reloadAvailableThemes();
        refreshThemes();
        this->managedConnections_.managedConnect(themes->availableThemesChanged,
                                                 refreshThemes);
        themes->themeName.connect(
            [theme](const QString &key) {
                theme->setCurrentIndex(theme->findData(key));
            },
            this->managedConnections_);
        QObject::connect(theme, &QComboBox::activated, this, [themes, theme](int i) {
            themes->themeName.setValue(theme->itemData(i).toString());
        });

        auto *zoom = this->addChoice(look, "Zoom");
        for (int percent : {50, 60, 70, 80, 90, 100, 110, 120, 140, 160,
                            180, 200, 233, 266, 300, 350, 400})
        {
            zoom->addItem(QString::number(percent) + "%", percent);
        }
        settings.uiScale.connect(
            [zoom](float value) {
                const auto percent = qRound(value * 100);
                if (zoom->findData(percent) < 0)
                {
                    zoom->addItem(QString::number(percent) + "%", percent);
                }
                zoom->setCurrentIndex(zoom->findData(percent));
            },
            this->managedConnections_);
        QObject::connect(zoom, &QComboBox::activated, this, [zoom](int i) {
            getSettings()->setClampedUiScale(zoom->itemData(i).toInt() / 100.F);
        });
        this->addSwitch(look, "Animate emotes", settings.animateEmotes);
        this->addSwitch(look, "Pause animations when unfocused",
                        settings.animationsWhenFocused);
        layout->addStretch();
    }

    bool filterElements(const QString &query) override
    {
        const bool showAll = query.isEmpty() ||
                             QStringLiteral("Essentials").contains(query, Qt::CaseInsensitive);
        bool matched = false;
        for (const auto &group : this->groups_)
        {
            bool any = false;
            for (const auto &item : group.items)
            {
                const bool show = showAll || group.title->text().contains(query, Qt::CaseInsensitive) ||
                                  item.keywords.contains(query, Qt::CaseInsensitive);
                item.row->setVisible(show);
                any |= show;
            }
            group.title->setVisible(any);
            group.frame->setVisible(any);
            matched |= any;
        }
        return matched;
    }

private:
    struct Item {
        QWidget *row;
        QString keywords;
    };
    struct Section {
        QLabel *title;
        QFrame *frame;
        std::vector<Item> items;
    };
    std::vector<Section> groups_;

    QVBoxLayout *section(QVBoxLayout *layout, const QString &name)
    {
        auto *heading = new QLabel(name);
        heading->setStyleSheet("color:#c5afff; font-size:13pt; font-weight:600;");
        layout->addWidget(heading);
        auto *frame = new QFrame;
        frame->setObjectName("lumaSection");
        frame->setStyleSheet("QFrame#lumaSection { background:#191a24; border:1px solid #2d2e40; border-radius:12px; }"
                             "QFrame#lumaSection QLabel { background:transparent; }");
        layout->addWidget(frame);
        auto *rows = new QVBoxLayout(frame);
        rows->setContentsMargins(16, 8, 14, 8);
        rows->setSpacing(4);
        this->groups_.push_back({heading, frame, {}});
        return rows;
    }

    void addSwitch(QVBoxLayout *rows, const QString &label, BoolSetting &setting,
                   const QString &keywords = {})
    {
        auto *toggle = new LumaSwitch(label, setting);
        rows->addWidget(toggle);
        this->groups_.back().items.push_back({toggle, label + " " + keywords});
    }

    ComboBox *addChoice(QVBoxLayout *rows, const QString &label)
    {
        auto *row = new QWidget;
        auto *fields = new QHBoxLayout(row);
        fields->setContentsMargins(0, 3, 3, 3);
        auto *choice = new ComboBox;
        choice->setFocusPolicy(Qt::StrongFocus);
        choice->setFixedWidth(202);
        choice->setMinimumHeight(28);
        choice->setAccessibleName(label);
        fields->addWidget(new QLabel(label), 1);
        fields->addWidget(choice);
        rows->addWidget(row);
        this->groups_.back().items.push_back({row, label});
        return choice;
    }
};

}  // namespace chatterino
