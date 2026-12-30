// SPDX-License-Identifier: MIT

#include "common/LumaRelease.hpp"

#include "Test.hpp"

namespace {

using namespace chatterino::luma;

const QString releases = "https://github.com/archie294/luma-chat/releases/";
const QString digest = "sha256:" + QString("0123456789abcdef").repeated(4);

QJsonObject metadata(const QString &tag = "v1.10.0")
{
    return {{"draft", false},
            {"prerelease", false},
            {"tag_name", tag},
            {"html_url", releases + "tag/" + tag}};
}

QJsonObject asset(const QString &suffix)
{
    QString name = "Luma-Chat-1.10.0" + suffix;
    return {{"name", name},
            {"state", "uploaded"},
            {"size", 1234567},
            {"digest", digest},
            {"browser_download_url", releases + "download/v1.10.0/" + name}};
}

TEST(LumaRelease, SelectsMatchingPackageAndComparesVersionsNumerically)
{
    auto json = metadata();
    json["assets"] = QJsonArray{asset("-Setup.exe"), asset("-x64.zip"),
                                asset("-x64.msi")};
    for (auto [kind, suffix] :
         {std::pair{Package::Folder, "-x64.zip"},
          std::pair{Package::Msi, "-x64.msi"},
          std::pair{Package::Inno, "-Setup.exe"}})
    {
        auto parsed = parseRelease(json, "1.9.9", kind);
        ASSERT_EQ(parsed.result, Result::Available);
        EXPECT_EQ(parsed.version, "1.10.0");
        EXPECT_EQ(parsed.fileName, QString("Luma-Chat-1.10.0") + suffix);
        EXPECT_EQ(parsed.url.toString(),
                  releases + "download/v1.10.0/" + parsed.fileName);
        EXPECT_EQ(parsed.size, 1234567);
        EXPECT_EQ(parsed.sha256, QByteArray::fromHex(digest.mid(7).toLatin1()));
    }
}

TEST(LumaRelease, DoesNotDowngradeOrReinstall)
{
    for (const auto *tag : {"1.9.9", "v1.10.0", "1.10.0"})
    {
        EXPECT_EQ(parseRelease(metadata(tag), "1.10.0", Package::Folder).result,
                  Result::Current);
    }
}

TEST(LumaRelease, RejectsUnstableOrMalformedMetadata)
{
    for (const auto *tag : {"", "v2.0", "2.0.0-rc1", "v1.01.0", "1.2.3.4",
                            "2.0.0\n", "v2.0.0/path"})
    {
        EXPECT_EQ(parseRelease(metadata(tag), "1.1.0", Package::Inno).result,
                  Result::Invalid);
    }
    EXPECT_EQ(parseRelease(metadata(), "unknown", Package::Inno).result,
              Result::Invalid);
    auto json = metadata();
    json["html_url"] = "https://github.com/other/luma-chat/releases/tag/v1.10.0";
    EXPECT_EQ(parseRelease(json, "1.1.0", Package::Msi).result, Result::Invalid);
    for (const auto *flag : {"draft", "prerelease"})
    {
        json = metadata();
        json.remove(flag);
        EXPECT_EQ(parseRelease(json, "1.1.0", Package::Msi).result, Result::Invalid);
        json[flag] = "false";
        EXPECT_EQ(parseRelease(json, "1.1.0", Package::Msi).result, Result::Invalid);
        json[flag] = true;
        EXPECT_EQ(parseRelease(json, "1.1.0", Package::Msi).result, Result::Invalid);
    }
}

TEST(LumaRelease, RequiresExactAssetAndCompleteDigest)
{
    auto json = metadata();
    auto expectMissing = [&json](const QJsonObject &candidate) {
        json["assets"] = QJsonArray{candidate};
        EXPECT_EQ(parseRelease(json, "1.1.0", Package::Msi).result,
                  Result::MissingAsset);
    };
    expectMissing(asset("-Setup.exe"));
    auto msi = asset("-x64.msi");
    msi.remove("digest");
    expectMissing(msi);
    for (const auto &bad : {digest.left(70), digest.toUpper(), digest + "a",
                            digest.mid(7)})
    {
        msi["digest"] = bad;
        expectMissing(msi);
    }
    msi = asset("-x64.msi");
    msi["browser_download_url"] = "https://example.org/Luma-Chat-1.10.0-x64.msi";
    expectMissing(msi);
    msi = asset("-x64.msi");
    msi["state"] = "starter";
    expectMissing(msi);
    msi = asset("-x64.msi");
    for (const auto size : {0, -1, 512 * 1024 * 1024 + 1})
    {
        msi["size"] = size;
        expectMissing(msi);
    }
}

TEST(LumaRelease, AllowsOnlyGitHubAssetRedirectsOverHttps)
{
    EXPECT_TRUE(isAssetRedirect(QUrl("https://release-assets.githubusercontent.com/a?key=1")));
    EXPECT_TRUE(isAssetRedirect(QUrl("https://objects.githubusercontent.com/b")));
    for (const auto *url : {"http://release-assets.githubusercontent.com/a",
                            "https://objects.githubusercontent.com.evil.example/a",
                            "https://objects.githubusercontent.com:8080/a",
                            "https://user@objects.githubusercontent.com/a",
                            "https://github.com/other/repo/download",
                            "/download"})
    {
        EXPECT_FALSE(isAssetRedirect(QUrl(url)));
    }
}

}  // namespace
