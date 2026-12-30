// SPDX-FileCopyrightText: 2018 Contributors to Chatterino <https://chatterino.com>
//
// SPDX-License-Identifier: MIT

#include "widgets/settingspages/AboutPage.hpp"

#include "Application.hpp"
#include "common/Common.hpp"
#include "common/QLogging.hpp"
#include "common/Version.hpp"
#include "singletons/Paths.hpp"
#include "util/LayoutCreator.hpp"
#include "util/RemoveScrollAreaBackground.hpp"
#include "widgets/BasePopup.hpp"
#include "widgets/layout/FlowLayout.hpp"
#ifdef Q_OS_WIN
#    include "widgets/settingspages/LumaUpdateCard.hpp"
#endif

#include <QClipboard>
#include <QDesktopServices>
#include <QFile>
#include <QGridLayout>
#include <QIcon>
#include <QSysInfo>
#include <QTimer>
#include <QFormLayout>
#include <QGroupBox>
#include <QGuiApplication>
#include <QLabel>
#include <QStringBuilder>
#include <QTextEdit>
#include <QTextStream>
#include <QUrl>
#include <QVBoxLayout>

namespace chatterino {

namespace {

const QString REPOSITORY = QStringLiteral("https://github.com/archie294/luma-chat");
const QString UPSTREAM = QStringLiteral(
    "https://github.com/EEVA-inc/Moltorino/tree/5af39aa5d1b5ab92ba168a56fadd822ce9550537");

QWidget *makeOverview()
{
    auto *scroll = new QScrollArea;
    auto *page = new QWidget;
    scroll->setWidget(page);
    removeScrollAreaBackground(scroll, page);
    page->setObjectName("lumaOverview");
    page->setStyleSheet(R"(
        #lumaOverview QLabel { background:transparent; color:#e6e5f4; padding:0; }
        #lumaOverview #identity {
            background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #302544,stop:1 #1a1b28);
            border:1px solid #46385f; border-radius:14px; }
        #lumaOverview #name { font:600 23px "Segoe UI"; color:#f7f4ff; }
        #lumaOverview #release { background:#49356c; color:#e5d7ff;
            font:600 12px "Segoe UI"; padding:3px 9px; border-radius:7px; }
        #lumaOverview #muted { color:#b9b9d1; }
        #lumaOverview #section { font:600 16px "Segoe UI"; color:#c9afff; }
        #lumaOverview #panel { background:#191a24; border:1px solid #2d2e40;
            border-radius:11px; }
        #lumaOverview QPushButton { background:#28293b; color:#eeedf9;
            border:1px solid #404158; border-radius:7px; padding:6px 13px; }
        #lumaOverview QPushButton:hover { background:#393a52; }
        #lumaOverview QPushButton:focus { border-color:#bd9cff; }
        #lumaOverview QPushButton#source { background:#bda2ff; color:#1e1531;
            font-weight:600; border-color:#bda2ff; }
        #lumaOverview QPushButton#source:hover { background:#d0bcff; }
    )");

    const auto &version = Version::instance();
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 12, 8, 10);
    layout->setSpacing(10);
    auto *identity = new QFrame;
    identity->setObjectName("identity");
    auto *header = new QHBoxLayout(identity);
    header->setContentsMargins(18, 16, 18, 16);
    header->setSpacing(16);
    auto *logo = new QLabel;
    logo->setPixmap(QIcon(":/luma.svg").pixmap(QSize(76, 76), page->devicePixelRatioF()));
    logo->setAccessibleName(QObject::tr("Luma Chat logo"));
    header->addWidget(logo);
    auto *intro = new QVBoxLayout;
    intro->setSpacing(6);
    auto *titleRow = new QHBoxLayout;
    auto *title = new QLabel("Luma Chat");
    title->setObjectName("name");
    titleRow->addWidget(title);
    auto *release = new QLabel("v" + version.version());
    release->setObjectName("release");
    titleRow->addWidget(release, 0, Qt::AlignVCenter);
    titleRow->addStretch();
    intro->addLayout(titleRow);
    auto *tagline = new QLabel(QObject::tr("Native Windows chat for Twitch, YouTube, Kick and TikTok."));
    tagline->setWordWrap(true);
    intro->addWidget(tagline);
    auto *maintainer = new QLabel(QObject::tr("Maintained by archie294  ·  MIT license"));
    maintainer->setObjectName("muted");
    intro->addWidget(maintainer);
    header->addLayout(intro, 1);
    layout->addWidget(identity);

    auto *actions = new QHBoxLayout;
    auto addButton = [actions](const QString &label, const QUrl &url) {
        auto *button = new QPushButton(label);
        button->setCursor(Qt::PointingHandCursor);
        button->setToolTip(url.toDisplayString());
        QObject::connect(button, &QPushButton::clicked, button, [url] {
            QDesktopServices::openUrl(url);
        });
        actions->addWidget(button);
        return button;
    };
    addButton(QObject::tr("View on GitHub"), QUrl(REPOSITORY));
    addButton(QObject::tr("Report an issue"), QUrl(REPOSITORY + "/issues/new"));
    addButton(QObject::tr("Settings folder"),
              QUrl::fromLocalFile(getApp()->getPaths().settingsDirectory));
    actions->addStretch();
    layout->addLayout(actions);
#ifdef Q_OS_WIN
    layout->addWidget(new LumaUpdateCard(page));
#endif

    auto section = [layout](const QString &heading) {
        auto *label = new QLabel(heading);
        label->setObjectName("section");
        layout->addWidget(label);
        auto *frame = new QFrame;
        frame->setObjectName("panel");
        auto *box = new QVBoxLayout(frame);
        box->setContentsMargins(15, 12, 15, 12);
        box->setSpacing(7);
        layout->addWidget(frame);
        return box;
    };

    auto *notes = section(QObject::tr("What’s new in Luma Chat"));
    for (const auto &item : {
             QObject::tr("Check for new releases and update Luma right here in About."),
             QObject::tr("See download progress and install when you’re ready to close chat."),
             QObject::tr("Luma verifies each download against the SHA-256 digest on GitHub.")})
    {
        auto *line = new QLabel(QStringLiteral("•  ") + item);
        line->setWordWrap(true);
        notes->addWidget(line);
    }

    auto *details = section(QObject::tr("Build details"));
    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(20);
    grid->setVerticalSpacing(7);
    grid->setColumnStretch(1, 1);
    details->addLayout(grid);
    auto addDetail = [grid](int row, const QString &name, const QString &value) {
        auto *key = new QLabel(name);
        key->setObjectName("muted");
        grid->addWidget(key, row, 0, Qt::AlignTop);
        auto *label = new QLabel(value);
        label->setTextFormat(Qt::PlainText);
        label->setWordWrap(true);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        grid->addWidget(label, row, 1);
    };
    const auto arch = QSysInfo::buildCpuArchitecture();
    const auto system = QSysInfo::prettyProductName() + "  ·  " + arch;
    const auto runtime = version.buildTags().join(QStringLiteral("  ·  "));
    const auto revision = version.fullCommit().size() == 40
                              ? version.fullCommit().left(10)
                              : QObject::tr("Local build");
    addDetail(0, QObject::tr("System"), system);
    addDetail(1, QObject::tr("Build"), version.dateOfBuild() + "  ·  " + revision);
    addDetail(2, QObject::tr("Runtime"), runtime);
    addDetail(3, QObject::tr("Updates"), QObject::tr("GitHub Releases  ·  Stable"));
    if (!version.extraString().isEmpty())
        addDetail(4, QObject::tr("Additional info"), version.extraString());

    auto *copy = new QPushButton(QObject::tr("Copy build info"));
    copy->setCursor(Qt::PointingHandCursor);
    const auto diagnostic = QStringList{version.fullVersion(), system, runtime,
                                        version.dateOfBuild(), revision}.join('\n');
    QObject::connect(copy, &QPushButton::clicked, copy, [copy, diagnostic] {
        QGuiApplication::clipboard()->setText(diagnostic);
        copy->setText(QObject::tr("Copied"));
        QTimer::singleShot(1600, copy, [copy] {
            copy->setText(QObject::tr("Copy build info"));
        });
    });
    details->addWidget(copy, 0, Qt::AlignLeft);

    auto *credits = new QLabel(
        QStringLiteral("Independent fork of <a style='color:#c3a7ff' href='%1'>Moltorino 15.5.1</a> "
                       "and <a style='color:#c3a7ff' href='https://github.com/Chatterino/chatterino2'>Chatterino</a>.").arg(UPSTREAM));
    credits->setWordWrap(true);
    credits->setObjectName("muted");
    credits->setOpenExternalLinks(true);
    layout->addWidget(credits);
    layout->addStretch();
    return scroll;
}

}  // namespace

constexpr QStringView LINK_CHATTERINO_FEATURES =
    u"https://chatterino.com/#features";

AboutPage::AboutPage()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(20, 6, 6, 0);
    auto *tabs = new QTabWidget(this);
    tabs->setDocumentMode(true);
    outer->addWidget(tabs);
    tabs->addTab(makeOverview(), tr("Overview"));
    auto scroll = LayoutCreator<QScrollArea>(new QScrollArea);
    tabs->addTab(scroll.getElement(), tr("Credits and licenses"));
    auto widget = scroll.emplaceScrollAreaWidget();
    removeScrollAreaBackground(scroll.getElement(), widget.getElement());

    auto layout = widget.setLayoutType<QVBoxLayout>();
    {
        auto aboutChatterino = layout.emplace<QGroupBox>("Community resources");
        {
            auto l = aboutChatterino.emplace<QVBoxLayout>();

            l.emplace<QLabel>("Chatterino Wiki can be found <a href=\"" % LINK_CHATTERINO_WIKI % "\">here</a>")->setOpenExternalLinks(true);
            l.emplace<QLabel>("All about Chatterino's <a href=\"" % LINK_CHATTERINO_FEATURES % "\">features</a>")->setOpenExternalLinks(true);
            l.emplace<QLabel>("Join the official Chatterino <a href=\"" % LINK_CHATTERINO_DISCORD % "\">Discord</a>")->setOpenExternalLinks(true);
            l.emplace<QLabel>("Join the official 7TV <a href=\"" % LINK_SEVENTV_DISCORD % "\">Discord</a>")->setOpenExternalLinks(true);

        }

        auto licenses =
            layout.emplace<QGroupBox>("Open source licenses");
        {
            auto form = licenses.emplace<QFormLayout>();

            addLicense(form.getElement(), "Luma Chat (MIT)", REPOSITORY,
                       ":/luma-license.txt");
            addLicense(form.getElement(), "Qt Framework", "https://www.qt.io",
                       ":/licenses/qt_lgpl-3.0.txt");
            addLicense(form.getElement(), "Boost", "https://www.boost.org/",
                       ":/licenses/boost_boost.txt");
            addLicense(form.getElement(), "LibCommuni",
                       "https://github.com/communi/libcommuni",
                       ":/licenses/libcommuni_BSD3.txt");
            addLicense(form.getElement(), "OpenSSL", "https://www.openssl.org/",
                       ":/licenses/openssl.txt");
            addLicense(form.getElement(), "RapidJson", "https://rapidjson.org/",
                       ":/licenses/rapidjson.txt");
            addLicense(form.getElement(), "Pajlada/Settings",
                       "https://github.com/pajlada/settings",
                       ":/licenses/pajlada_settings.txt");
            addLicense(form.getElement(), "Pajlada/Signals",
                       "https://github.com/pajlada/signals",
                       ":/licenses/pajlada_signals.txt");
            addLicense(form.getElement(), "Pajlada/Serialize",
                       "https://github.com/pajlada/serialize",
                       ":/licenses/pajlada_serialize.txt");
#ifndef NO_QTKEYCHAIN
            addLicense(form.getElement(), "QtKeychain",
                       "https://github.com/frankosterfeld/qtkeychain",
                       ":/licenses/qtkeychain.txt");
#endif
            addLicense(form.getElement(), "lrucache",
                       "https://github.com/lamerman/cpp-lru-cache",
                       ":/licenses/lrucache.txt");
            addLicense(form.getElement(), "magic_enum",
                       "https://github.com/Neargye/magic_enum",
                       ":/licenses/magic_enum.txt");
            addLicense(form.getElement(), "semver",
                       "https://github.com/Neargye/semver",
                       ":/licenses/semver.txt");
            addLicense(form.getElement(), "miniaudio",
                       "https://github.com/mackron/miniaudio",
                       ":/licenses/miniaudio.txt");
#ifdef CHATTERINO_HAVE_PLUGINS
            addLicense(form.getElement(), "lua", "https://lua.org",
                       ":/licenses/lua.txt");
#endif
#ifdef CHATTERINO_WITH_CRASHPAD
            addLicense(form.getElement(), "sentry-crashpad",
                       "https://github.com/getsentry/crashpad",
                       ":/licenses/crashpad.txt");
#endif
            addLicense(form.getElement(), "Fluent icons",
                       "https://github.com/microsoft/fluentui-system-icons",
                       ":/licenses/fluenticons.txt");
            addLicense(form.getElement(), "Gabarito",
                       "https://github.com/google/fonts/tree/main/ofl/gabarito",
                       ":/fonts/Gabarito/OFL.txt");
            addLicense(form.getElement(), "Keychain",
                       "https://github.com/hrantzsch/keychain",
                       ":/licenses/keychain.txt");
            addLicense(form.getElement(), "KImageFormats",
                       "https://invent.kde.org/frameworks/kimageformats",
                       ":/licenses/kimageformats.txt");
#ifdef CHATTERINO_USING_NONSTD_EXPECTED
            addLicense(form.getElement(), "expected-lite",
                       "https://github.com/martinmoene/expected-lite",
                       ":/licenses/expected-lite.txt");
#endif
            addLicense(form.getElement(), "certify",
                       "https://github.com/djarek/certify",
                       ":/licenses/certify.txt");
#ifdef CHATTERINO_USING_HOWARD_HINNANTS_DATE
            addLicense(form.getElement(), "Howard Hinnant's date.h",
                       "https://github.com/HowardHinnant/date",
                       ":/licenses/howard-hinnant-date.txt");
#endif
            addLicense(form.getElement(), "{fmt}", "https://fmt.dev",
                       ":/licenses/fmtlib.txt");
            addLicense(form.getElement(), "Unicode",
                       "https://www.unicode.org/copyright.html",
                       ":/licenses/unicode.txt");
#ifdef CHATTERINO_WITH_SPELLCHECK
            addLicense(form.getElement(), "Hunspell",
                       "https://hunspell.github.io", ":/licenses/hunspell.txt");
            addLicense(form.getElement(), "English dictionary (SCOWL)",
                       "https://wordlist.aspell.net/",
                       ":/licenses/english-dictionary.txt");
#endif
#ifdef MOLTORINO_VELOPACK_ENABLED
            addLicense(form.getElement(), "Velopack", "https://velopack.io",
                       ":/licenses/velopack.txt");
#endif
        }

        auto attributions = layout.emplace<QGroupBox>("Emoji credits");
        {
            auto l = attributions.emplace<QVBoxLayout>();

            l.emplace<QLabel>("Twemoji emojis provided by <a href=\"https://github.com/twitter/twemoji\">Twitter's Twemoji</a>")->setOpenExternalLinks(true);
            l.emplace<QLabel>("Facebook emojis provided by <a href=\"https://facebook.com\">Facebook</a>")->setOpenExternalLinks(true);
            l.emplace<QLabel>("Apple emojis provided by <a href=\"https://apple.com\">Apple</a>")->setOpenExternalLinks(true);
            l.emplace<QLabel>("Google emojis provided by <a href=\"https://google.com\">Google</a>")->setOpenExternalLinks(true);
            l.emplace<QLabel>("Emoji datasource provided by <a href=\"https://www.iamcal.com/\">Cal Henderson</a> "
                              "(<a href=\"https://github.com/iamcal/emoji-data/blob/master/LICENSE\">show license</a>)")->setOpenExternalLinks(true);

        }

        auto contributors = layout.emplace<QGroupBox>("Upstream contributors");
        {
            auto l = contributors.emplace<FlowLayout>();

            QFile contributorsFile(":/contributors.txt");
            if (!contributorsFile.open(QFile::ReadOnly))
            {
                assert(false && "Resources not loaded");
                qCWarning(chatterinoWidget) << "Resources not loaded";
            }

            QTextStream stream(&contributorsFile);
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)

#else
            stream.setCodec("UTF-8");
#endif

            QString line;

            while (stream.readLineInto(&line))
            {
                if (line.isEmpty() || line.startsWith('#'))
                {
                    continue;
                }

                if (line.startsWith(u"@header"))
                {
                    if (l->count() != 0)
                    {
                        l->addLinebreak(20);
                    }
                    auto *label = new QLabel(QStringLiteral("<h1>%1</h1>")
                                                 .arg(line.mid(8).trimmed()));
                    l->addWidget(label);
                    l->addLinebreak(8);
                    continue;
                }

                QStringList contributorParts = line.split("|");

                if (contributorParts.size() != 3)
                {
                    qCWarning(chatterinoWidget)
                        << "Missing parts in line" << line;
                    continue;
                }

                QString username = contributorParts[0].trimmed();
                QString url = contributorParts[1].trimmed();
                QString avatarUrl = contributorParts[2].trimmed();

                auto *usernameLabel =
                    new QLabel("<a href=\"" + url + "\">" + username + "</a>");
                usernameLabel->setOpenExternalLinks(true);
                usernameLabel->setToolTip(url);

                auto contributorBox2 = l.emplace<QVBoxLayout>();

                const auto addAvatar = [&] {
                    auto *avatar = new QLabel();
                    QPixmap avatarPixmap;
                    if (avatarUrl.isEmpty())
                    {

                        avatarPixmap.load(":/avatars/anon.png");
                    }
                    else
                    {
                        avatarPixmap.load(avatarUrl);
                    }

                    avatar->setPixmap(avatarPixmap);
                    avatar->setFixedSize(64, 64);
                    avatar->setScaledContents(true);
                    contributorBox2->addWidget(avatar, 0, Qt::AlignCenter);
                };

                const auto addLabels = [&] {
                    auto *labelBox = new QVBoxLayout();
                    contributorBox2->addLayout(labelBox);

                    labelBox->addWidget(usernameLabel, 0, Qt::AlignCenter);
                };

                addAvatar();
                addLabels();
            }
        }
    }

    layout->addStretch(1);
}

void AboutPage::addLicense(QFormLayout *form, const QString &name,
                           const QString &website, const QString &licenseLink)
{
    auto *a = new QLabel("<a href=\"" + website + "\">" + name + "</a>");
    a->setOpenExternalLinks(true);
    auto *b = new QLabel("<a href=\"" + licenseLink + "\">show license</a>");
    QObject::connect(
        b, &QLabel::linkActivated, [parent = this, name, licenseLink] {
            auto *window = new BasePopup(
                {
                    BaseWindow::EnableCustomFrame,
                    BaseWindow::DisableLayoutSave,
                    BaseWindow::BoundsCheckOnShow,
                },
                parent);
            window->setWindowTitle("Luma Chat - License for " + name);
            window->setAttribute(Qt::WA_DeleteOnClose);
            auto *layout = new QVBoxLayout();
            auto *edit = new QTextEdit;

            QFile file(licenseLink);
            if (!file.open(QIODevice::ReadOnly))
            {
                assert(false && "License not found");
                qCWarning(chatterinoWidget)
                    << "License not found" << licenseLink;
            }
            edit->setPlainText(QString::fromUtf8(file.readAll()));
            edit->setReadOnly(true);

            layout->addWidget(edit);

            window->getLayoutContainer()->setLayout(layout);
            window->resize(620, 430);
            window->show();
        });

    form->addRow(a, b);
}

}
