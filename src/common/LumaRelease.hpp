// SPDX-License-Identifier: MIT
#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QUrl>
#include <QVersionNumber>

namespace chatterino::luma {

inline const QString REPO = QStringLiteral("https://github.com/archie294/luma-chat");
inline const QUrl LATEST(QStringLiteral(
    "https://api.github.com/repos/archie294/luma-chat/releases/latest"));

enum class Package { Folder, Msi, Inno };
enum class Result { Invalid, Current, MissingAsset, Available };

struct Release {
    Result result{Result::Invalid};
    QString version;
    QString fileName;
    QUrl url;
    QByteArray sha256;
    qint64 size{};
};

inline bool isAssetRedirect(const QUrl &url)
{
    return url.isValid() && url.scheme() == "https" &&
           url.userInfo().isEmpty() && url.port() == -1 &&
           (url.host() == "release-assets.githubusercontent.com" ||
            url.host() == "objects.githubusercontent.com");
}

// Accept only stable Luma releases and the package for this installation.
// Construct the asset URL ourselves so release metadata cannot send us elsewhere.
inline Release parseRelease(const QJsonObject &json, const QString &current,
                            Package package)
{
    static const QRegularExpression versionPattern(
        R"(\A(?:0|[1-9][0-9]{0,4})\.(?:0|[1-9][0-9]{0,4})\.(?:0|[1-9][0-9]{0,4})\z)");
    static const QRegularExpression digestPattern(R"(\Asha256:[0-9a-f]{64}\z)");
    auto tag = json.value("tag_name").toString();
    auto version = tag.startsWith('v') ? tag.mid(1) : tag;
    if (json.value("draft").toBool(true) || json.value("prerelease").toBool(true) ||
        json.value("html_url").toString() != REPO + "/releases/tag/" + tag ||
        !versionPattern.match(version).hasMatch() ||
        !versionPattern.match(current).hasMatch())
    {
        return {};
    }

    Release release;
    release.version = version;
    if (QVersionNumber::fromString(version) <= QVersionNumber::fromString(current))
    {
        release.result = Result::Current;
        return release;
    }

    release.result = Result::MissingAsset;
    const QString suffix = package == Package::Msi    ? "-x64.msi"
                         : package == Package::Inno   ? "-Setup.exe"
                                                      : "-x64.zip";
    const auto file = QStringLiteral("Luma-Chat-%1%2").arg(version, suffix);
    const QString url = REPO + "/releases/download/" + tag + "/" + file;
    const auto assets = json.value("assets").toArray();
    for (const auto &candidate : assets)
    {
        const auto asset = candidate.toObject();
        if (asset.value("name").toString() != file)
        {
            continue;
        }
        const auto hash = asset.value("digest").toString();
        auto size = asset.value("size").toInteger();
        if (asset.value("state").toString() != "uploaded" ||
            asset.value("browser_download_url").toString() != url ||
            !digestPattern.match(hash).hasMatch() ||
            size <= 0 || size > 512LL * 1024 * 1024)
        {
            return release;
        }
        release.result = Result::Available;
        release.fileName = file;
        release.url = QUrl(url);
        release.sha256 = QByteArray::fromHex(hash.mid(7).toLatin1());
        release.size = size;
        break;
    }
    return release;
}

}  // namespace chatterino::luma
