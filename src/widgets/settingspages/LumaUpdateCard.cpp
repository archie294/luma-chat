// SPDX-License-Identifier: MIT
#include "widgets/settingspages/LumaUpdateCard.hpp"

#include "Application.hpp"
#include "common/LumaFolderUpdate.hpp"
#include "common/Version.hpp"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDesktopServices>
#include <QDir>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QNetworkReply>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QtConcurrent/QtConcurrentRun>
#include <QJsonDocument>

namespace chatterino {
namespace {

luma::Package packageForThisCopy()
{
    QSettings installed("HKEY_CURRENT_USER\\Software\\LumaChat\\Installer",
                        QSettings::NativeFormat);
    const QDir here(QCoreApplication::applicationDirPath());
    auto matches = [&](const QString &key) {
        const auto path = installed.value(key).toString();
        return !path.isEmpty() && QDir(path) == here;
    };
    if (matches("MsiDirectory"))
        return luma::Package::Msi;
    if (matches("InnoDirectory"))
        return luma::Package::Inno;
    return luma::Package::Folder;
}

QNetworkRequest githubRequest(const QUrl &url)
{
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", "Luma-Chat/" +
                             Version::instance().version().toUtf8());
    request.setRawHeader("Accept-Encoding", "identity");
    request.setTransferTimeout(30000);
    request.setMaximumRedirectsAllowed(3);
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute,
                         QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::UserVerifiedRedirectPolicy);
    return request;
}

bool verified(const QString &path, const luma::Release &expected)
{
    QFile data(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    return data.open(QIODevice::ReadOnly) && data.size() == expected.size &&
           hash.addData(&data) && hash.result() == expected.sha256;
}

}  // namespace

LumaUpdateCard::LumaUpdateCard(QWidget *parent)
    : QFrame(parent)
    , package_(packageForThisCopy())
{
    this->setObjectName("panel");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(15, 12, 15, 12);
    layout->setSpacing(9);
    auto *row = new QHBoxLayout;
    auto *labels = new QVBoxLayout;
    auto *headline = new QHBoxLayout;
    auto *title = new QLabel(tr("Updates"));
    title->setObjectName("section");
    headline->addWidget(title);
    auto *notes = new QLabel(QStringLiteral(
        "<a style='color:#c9b3f9' href='%1/releases/latest'>Release notes</a>")
                                 .arg(luma::REPO));
    notes->setOpenExternalLinks(true);
    headline->addWidget(notes);
    headline->addStretch();
    headline->setSpacing(12);
    labels->addLayout(headline);
    this->status_ = new QLabel;
    this->status_->setTextFormat(Qt::PlainText);
    this->status_->setObjectName("muted");
    this->status_->setWordWrap(true);
    labels->addWidget(this->status_);
    row->addLayout(labels, 1);
    this->action_ = new QPushButton;
    this->action_->setObjectName("source");
    this->action_->setCursor(Qt::PointingHandCursor);
    this->action_->setAutoDefault(false);
    this->action_->setToolTip(luma::REPO + "/releases");
    row->addWidget(this->action_, 0, Qt::AlignVCenter);
    layout->addLayout(row);
    this->progress_ = new QProgressBar;
    this->progress_->setTextVisible(false);
    this->progress_->setFixedHeight(5);
    this->progress_->setStyleSheet(
        "QProgressBar{border:none;background:#38354a;border-radius:2px;}"
        "QProgressBar::chunk{background:#bea1ff;border-radius:2px;}");
    layout->addWidget(this->progress_);
    this->showState(Step::Check, tr("Stable releases from archie294/luma-chat"),
                    tr("Check for updates"));
    connect(this->action_, &QPushButton::clicked, this, [this] {
        switch (this->step_)
        {
            case Step::Check:
                this->check();
                break;
            case Step::Download:
                this->download();
                break;
            case Step::Cancel:
                if (this->active_)
                    this->active_->abort();
                break;
            case Step::Install:
                this->install();
                break;
            case Step::Busy:
                break;
        }
    });
}

LumaUpdateCard::~LumaUpdateCard()
{
    if (this->active_)
    {
        this->active_->disconnect(this);
        this->active_->abort();
    }
}

void LumaUpdateCard::showState(Step step, const QString &message,
                               const QString &action)
{
    this->step_ = step;
    this->status_->setText(message);
    this->action_->setText(action);
    // Disabling a focused button moves keyboard focus and scrolls About.
    // Busy already ignores activations in the click handler.
    this->action_->setCursor(step == Step::Busy ? Qt::BusyCursor
                                                : Qt::PointingHandCursor);
    this->progress_->setVisible(step == Step::Cancel);
}

void LumaUpdateCard::fail(const QString &message)
{
    this->file_.close();
    this->staging_.reset();
    this->showState(Step::Check, message, tr("Try again"));
}

void LumaUpdateCard::check()
{
    this->showState(Step::Busy, tr("Looking for stable releases on GitHub…"),
                    tr("Checking…"));
    auto request = githubRequest(luma::LATEST);
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setRawHeader("Cache-Control", "no-cache");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::ManualRedirectPolicy);
    auto *reply = this->active_ = this->network_.get(request);
    connect(reply, &QNetworkReply::readyRead, this, [reply] {
        if (reply->bytesAvailable() > 2 * 1024 * 1024)
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        this->active_ = nullptr;
        reply->deleteLater();
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (code != 200 || reply->error() != QNetworkReply::NoError)
        {
            this->fail(code == 403 || code == 429
                ? tr("GitHub limited update checks. Please try again later.")
                : code == 404 ? tr("No public release is available on GitHub.")
                              : tr("Couldn’t reach GitHub. Check your connection."));
            return;
        }
        const auto json = QJsonDocument::fromJson(reply->readAll());
        this->release_ = luma::parseRelease(json.object(),
            Version::instance().version(), this->package_);
        const auto &rel = this->release_;
        switch (rel.result)
        {
            case luma::Result::Current:
                this->showState(Step::Check, tr("You’re up to date · v%1").arg(
                                   Version::instance().version()), tr("Check again"));
                return;
            case luma::Result::Available:
                this->showState(Step::Download, tr("v%1 is available · %2 MB")
                    .arg(rel.version).arg(rel.size / 1000000.0, 0, 'f', 1),
                    tr("Download update"));
                return;
            case luma::Result::MissingAsset:
                this->fail(tr("v%1 is available, but the matching verified download "
                              "is missing. See Release notes.").arg(rel.version));
                return;
            case luma::Result::Invalid:
                this->fail(tr("Couldn’t verify the release details on GitHub."));
                return;
        }
    });
}

void LumaUpdateCard::consume(QNetworkReply *reply)
{
    if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200)
    {
        reply->readAll();
        return;
    }
    const auto bytes = reply->readAll();
    if (this->file_.size() + bytes.size() > this->release_.size ||
        this->file_.write(bytes) != bytes.size())
    {
        this->writeFailed_ = true;
        reply->abort();
        return;
    }
    const int percent = static_cast<int>(100 * this->file_.size() /
                                         this->release_.size);
    if (percent != this->progress_->value())
    {
        this->progress_->setValue(percent);
        this->status_->setText(tr("Downloading v%1 · %2%")
                                   .arg(this->release_.version).arg(percent));
    }
}

void LumaUpdateCard::download()
{
    this->staging_ = std::make_shared<QTemporaryDir>(
        QDir::temp().filePath("LumaChat-XXXXXX"));
    if (!this->staging_->isValid())
    {
        this->fail(tr("Couldn’t create a temporary folder."));
        return;
    }
    this->file_.setFileName(this->staging_->filePath(this->release_.fileName));
    if (!this->file_.open(QIODevice::WriteOnly | QIODevice::NewOnly))
    {
        this->fail(tr("Couldn’t save the update to disk."));
        return;
    }
    this->writeFailed_ = false;
    this->progress_->setValue(0);
    this->showState(Step::Cancel, tr("Connecting to GitHub…"), tr("Cancel"));
    auto *reply = this->active_ = this->network_.get(githubRequest(this->release_.url));
    reply->setReadBufferSize(512 * 1024);
    connect(reply, &QNetworkReply::redirected, this, [reply](const QUrl &url) {
        if (luma::isAssetRedirect(url))
            reply->redirectAllowed();
        else
        {
            reply->setProperty("invalidRedirect", true);
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::readyRead, this, [this, reply] {
        this->consume(reply);
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        this->active_ = nullptr;
        reply->deleteLater();
        if (reply->bytesAvailable() && reply->error() == QNetworkReply::NoError)
            this->consume(reply);
        const bool saved = this->file_.flush() && !this->writeFailed_;
        this->file_.close();
        if (!saved || reply->property("invalidRedirect").toBool())
        {
            this->fail(tr("Download rejected. Check the package and free disk space."));
            return;
        }
        if (reply->error() == QNetworkReply::OperationCanceledError)
        {
            this->staging_.reset();
            this->showState(Step::Download, tr("Download cancelled."), tr("Download update"));
            return;
        }
        if (reply->error() != QNetworkReply::NoError ||
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200 ||
            this->file_.size() != this->release_.size)
        {
            this->fail(tr("The download didn’t finish. Your app is unchanged."));
            return;
        }
        this->showState(Step::Busy, tr("Verifying the download…"), tr("Verifying…"));
        auto *watcher = new QFutureWatcher<bool>(this);
        connect(watcher, &QFutureWatcher<bool>::finished, this, [this, watcher] {
            watcher->deleteLater();
            if (!watcher->result())
            {
                this->fail(tr("SHA-256 check failed. The download was discarded."));
                return;
            }
            this->showState(Step::Install, tr("v%1 is verified and ready to install.")
                .arg(this->release_.version), this->package_ == luma::Package::Folder
                    ? tr("Install and restart") : tr("Open installer"));
        });
        watcher->setFuture(QtConcurrent::run(verified, this->file_.fileName(), this->release_));
    });
}

void LumaUpdateCard::install()
{
    const bool folder = this->package_ == luma::Package::Folder;
    const auto question = folder
        ? tr("Luma Chat will close, update and reopen. Save any drafts before continuing.")
        : tr("Luma Chat will close and Windows setup will open. Save your drafts, "
             "then complete setup and reopen Luma Chat.");
    if (QMessageBox::question(this, tr("Install Luma Chat v%1?").arg(this->release_.version),
                              question, QMessageBox::Yes | QMessageBox::Cancel,
                              QMessageBox::Cancel) != QMessageBox::Yes)
        return;

    this->showState(Step::Busy, tr("Preparing the verified update…"), tr("Preparing…"));
    const QString path = this->file_.fileName();
    auto *watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher, folder, path] {
        watcher->deleteLater();
        if (!watcher->result().isEmpty())
        {
            this->fail(watcher->result());
            return;
        }
        if (!folder)
        {
            if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
            {
                this->fail(tr("Windows couldn’t open the installer. See Release notes."));
                return;
            }
            // Setup needs its temporary package after the running app exits.
            this->staging_->setAutoRemove(false);
        }
        requestApplicationQuit();
    });
    watcher->setFuture(QtConcurrent::run([path, expected = this->release_, folder,
                                         staging = this->staging_]() -> QString {
        // Check again after the user has had time to review the download.
        if (!verified(path, expected))
            return tr("The download changed. Please download the update again.");
        if (folder)
        {
            QString error;
            if (!startLumaFolderUpdate(path, expected.version, error))
                return error.isEmpty() ? tr("Couldn’t prepare the folder update.") : error;
        }
        else
        {
            // Keep Windows' normal Internet download checks for setup files.
            QFile zone(path + ":Zone.Identifier");
            if (zone.open(QIODevice::WriteOnly | QIODevice::Truncate))
                zone.write("[ZoneTransfer]\r\nZoneId=3\r\n");
        }
        return {};
    }));
}

}  // namespace chatterino
