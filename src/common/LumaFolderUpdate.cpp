// SPDX-License-Identifier: MIT
#include "common/LumaFolderUpdate.hpp"

#ifdef Q_OS_WIN

#    include "common/Version.hpp"

#    include <QCoreApplication>
#    include <QCryptographicHash>
#    include <QDir>
#    include <QFile>
#    include <QFileInfo>
#    include <QProcess>
#    include <QRegularExpression>
#    include <QSaveFile>
#    include <QScopeGuard>
#    include <QTemporaryDir>
#    include <QtCore/private/qzipreader_p.h>
#    include <QtCore/qt_windows.h>
#    include <winver.h>

namespace chatterino {
namespace {

const QString EXE = QStringLiteral("Luma Chat.exe");
const QString STAGE = QStringLiteral(".luma-update-");
constexpr char CLEANUP[] = "LUMA_COMPLETED_UPDATE";

// Both copies use the manifest compiled into Luma. Archive names, command
// line arguments and user profile contents never choose destination paths.
QStringList payload()
{
    QFile file(":/luma-payload.txt");
    if (!file.open(QIODevice::ReadOnly))
    {
        return {};
    }
    QStringList names;
    while (!file.atEnd())
    {
        const auto name = QDir::fromNativeSeparators(
            QString::fromUtf8(file.readLine()).trimmed());
        if (!name.isEmpty() && !name.startsWith('#'))
        {
            names.append(name);
        }
    }
    // Use the original executable as the last file replaced.
    if (names.removeAll(EXE) != 1)
    {
        return {};
    }
    names.append(EXE);
    return names;
}

bool validStage(const QString &name)
{
    static const QRegularExpression pattern(R"(^\.luma-update-[a-zA-Z0-9]{6}$)");
    return pattern.match(name).hasMatch();
}

// Catch a wrong or mislabeled release before running its update handler.
// The SHA-256 check on the downloaded archive is still required.
bool matchesRelease(const QString &path, const QString &version)
{
    const auto native = QDir::toNativeSeparators(path).toStdWString();
    DWORD unused = 0;
    const DWORD size = GetFileVersionInfoSizeW(native.c_str(), &unused);
    if (size == 0 || size > 1024 * 1024)
    {
        return false;
    }
    QByteArray data(static_cast<qsizetype>(size), Qt::Uninitialized);
    if (!GetFileVersionInfoW(native.c_str(), 0, size, data.data()))
    {
        return false;
    }
    auto value = [&](const wchar_t *key) {
        void *raw = nullptr;
        UINT length = 0;
        if (!VerQueryValueW(data.constData(), key, &raw, &length) ||
            !raw || !length)
        {
            return QString{};
        }
        return QString::fromWCharArray(static_cast<const wchar_t *>(raw),
                                       length - 1);
    };
    return value(L"\\StringFileInfo\\040904b0\\ProductName") == "Luma Chat" &&
           value(L"\\StringFileInfo\\040904b0\\OriginalFilename") == EXE &&
           value(L"\\StringFileInfo\\040904b0\\ProductVersion") == version;
}

bool regularPath(const QString &path, bool directory)
{
    const auto attrs = GetFileAttributesW(QDir::toNativeSeparators(path).toStdWString().c_str());
    return attrs != INVALID_FILE_ATTRIBUTES &&
           (attrs & FILE_ATTRIBUTE_REPARSE_POINT) == 0 &&
           ((attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) == directory;
}

// Refuse junctions as well as symlinks at any level of a managed path.
bool complete(const QDir &dir, const QStringList &files)
{
    if (files.empty() || !regularPath(dir.path(), true))
    {
        return false;
    }
    for (const auto &file : files)
    {
        const auto path = dir.filePath(file);
        if (!regularPath(path, false))
        {
            return false;
        }
        auto slash = file.indexOf('/');
        while (slash != -1)
        {
            if (!regularPath(dir.filePath(file.left(slash)), true))
            {
                return false;
            }
            slash = file.indexOf('/', slash + 1);
        }
    }
    return true;
}

bool extract(const QString &archive, const QDir &stage, QStringList expected)
{
    QZipReader zip(archive);
    const auto entries = zip.fileInfoList();
    if (entries.size() != expected.size() || zip.status() != QZipReader::NoError)
    {
        return false;
    }
    qint64 total = 0;
    for (const auto &entry : entries)
    {
        if (!entry.isFile || entry.isSymLink || entry.isDir ||
            !expected.removeOne(entry.filePath) || entry.size <= 0 ||
            entry.size > 256 * 1024 * 1024 ||
            (total += entry.size) > 768 * 1024 * 1024)
        {
            return false;
        }
        const auto bytes = zip.fileData(entry.filePath);
        QFile out(stage.filePath(entry.filePath));
        if (bytes.size() != entry.size || zip.status() != QZipReader::NoError ||
            !QDir().mkpath(QFileInfo(out).absolutePath()) ||
            !out.open(QIODevice::NewOnly | QIODevice::WriteOnly) ||
            out.write(bytes) != entry.size || !out.flush())
        {
            return false;
        }
    }
    return expected.empty();
}

bool replaceFile(const QString &from, const QString &to)
{
    QFile source(from);
    QSaveFile target(to);
    if (!source.open(QIODevice::ReadOnly) || !target.open(QIODevice::WriteOnly))
    {
        return false;
    }
    while (!source.atEnd())
    {
        const auto chunk = source.read(1024 * 1024);
        if (chunk.isEmpty() || target.write(chunk) != chunk.size())
        {
            return false;
        }
    }
    return source.error() == QFileDevice::NoError && target.commit();
}

QByteArray digest(const QString &path)
{
    QFile file(path);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!file.open(QIODevice::ReadOnly) || !hash.addData(&file))
    {
        return {};
    }
    return hash.result();
}

bool install(const QDir &stage, const QDir &app, const QStringList &files,
             QTemporaryDir &backup, QStringList &changed)
{
    for (const auto &file : files)
    {
        const auto source = stage.filePath(file);
        const auto target = app.filePath(file);
        const auto saved = backup.filePath(file);
        const auto expected = digest(source);
        if (expected.isEmpty())
        {
            return false;
        }
        if (digest(target) == expected)
        {
            continue;
        }
        if (!QDir().mkpath(QFileInfo(saved).absolutePath()) ||
            !QFile::copy(target, saved) || !replaceFile(source, target))
        {
            return false;
        }
        changed.append(file);
        if (digest(target) != expected)
        {
            return false;
        }
    }
    return true;
}

std::wstring eventName(const QDir &stage)
{
    return ("Local\\LumaReady-" + stage.dirName()).toStdWString();
}

bool matchesRunningApp(HANDLE process, const QDir &app)
{
    std::wstring path(32768, L'\0');
    DWORD size = static_cast<DWORD>(path.size());
    return QueryFullProcessImageNameW(process, 0, path.data(), &size) &&
           QFileInfo(QString::fromWCharArray(path.data(), size)) ==
               QFileInfo(app.filePath(EXE));
}

}  // namespace

bool startLumaFolderUpdate(const QString &archive, const QString &version,
                           QString &error)
{
    const QDir app(QCoreApplication::applicationDirPath());
    const auto files = payload();
    if (!complete(app, files))
    {
        error = "The Luma folder has changed. Download the full release to update.";
        return false;
    }
    QTemporaryDir temp(app.filePath(STAGE + "XXXXXX"));
    const QDir stage(temp.path());
    if (!temp.isValid() || !extract(archive, stage, files) || !complete(stage, files))
    {
        error = "Could not unpack the update. Check available space and folder permissions.";
        return false;
    }
    if (!matchesRelease(stage.filePath(EXE), version))
    {
        error = "This package does not contain the expected Luma Chat version. "
                "Your current version is unchanged.";
        return false;
    }

    // Keep the original running until the staged build has verified its own
    // version and opened a handle to this exact process, avoiding PID reuse.
    const auto event = eventName(stage);
    HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, event.c_str());
    const bool existing = GetLastError() == ERROR_ALREADY_EXISTS;
    if (!ready)
    {
        error = "Windows could not prepare the update. Please try again.";
        return false;
    }
    const auto cleanup = qScopeGuard([ready] { CloseHandle(ready); });
    const QStringList args{"--apply-luma-update",
                           QString::number(QCoreApplication::applicationPid()), version};
    QProcess candidate;
    candidate.setProgram(stage.filePath(EXE));
    candidate.setArguments(args);
    candidate.setWorkingDirectory(stage.path());
    if (existing)
    {
        error = "An update is already in progress. Try again later.";
        return false;
    }
    if (!candidate.startDetached())
    {
        error = QStringLiteral("Windows could not start the update. %1 "
                               "Your current version is unchanged.")
                    .arg(candidate.errorString());
        return false;
    }
    if (WaitForSingleObject(ready, 15000) != WAIT_OBJECT_0)
    {
        error = "The new Luma build could not start. Your current version is unchanged.";
        return false;
    }
    temp.setAutoRemove(false);
    return true;
}

int applyLumaFolderUpdate()
{
    const auto args = QCoreApplication::arguments();
    const QDir stage(QCoreApplication::applicationDirPath());
    QDir app(stage);
    const auto files = payload();
    if (args.size() != 4 || args[3] != Version::instance().version() ||
        !validStage(stage.dirName()) || !app.cdUp() ||
        !complete(stage, files) || !complete(app, files))
    {
        return 1;
    }
    HANDLE parent = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION,
                                FALSE, args[2].toUInt());
    if (!parent)
    {
        return 1;
    }
    const auto close = qScopeGuard([parent] { CloseHandle(parent); });
    if (!matchesRunningApp(parent, app))
    {
        return 1;
    }
    HANDLE ready = OpenEventW(EVENT_MODIFY_STATE, FALSE, eventName(stage).c_str());
    if (!ready)
    {
        return 1;
    }
    const bool accepted = SetEvent(ready) != FALSE;
    CloseHandle(ready);
    if (!accepted || WaitForSingleObject(parent, 60000) != WAIT_OBJECT_0)
    {
        return 1;
    }

    QTemporaryDir backup(app.filePath(".luma-backup-XXXXXX"));
    QStringList changed;
    QProcess restart;
    restart.setProgram(app.filePath(EXE));
    restart.setWorkingDirectory(app.path());
    auto env = QProcessEnvironment::systemEnvironment();
    env.insert(CLEANUP, stage.dirName());
    restart.setProcessEnvironment(env);
    if (backup.isValid() && complete(app, files) && complete(stage, files) &&
        install(stage, app, files, backup, changed) && restart.startDetached())
    {
        return 0;
    }

    bool restored = true;
    for (auto it = changed.crbegin(); it != changed.crend(); ++it)
    {
        restored &= replaceFile(backup.filePath(*it), app.filePath(*it));
    }
    backup.setAutoRemove(restored);
    const QString message = restored
        ? QStringLiteral("Luma Chat could not update. Your previous version is unchanged.")
        : QStringLiteral("Luma Chat could not restore all files. Your backup is in %1.")
              .arg(QDir::toNativeSeparators(backup.path()));
    MessageBoxW(nullptr, message.toStdWString().c_str(), L"Luma Chat update", MB_OK | MB_ICONWARNING);
    if (restored && complete(app, files))
    {
        restart.startDetached();
    }
    return 1;
}

void finishLumaFolderUpdate()
{
    const auto name = qEnvironmentVariable(CLEANUP);
    if (name.isEmpty())
    {
        return;
    }
    qunsetenv(CLEANUP);
    if (!validStage(name))
    {
        return;
    }
    const QDir app(QCoreApplication::applicationDirPath());
    const QDir stage(app.filePath(name));
    const auto files = payload();
    if (!complete(stage, files))
    {
        return;
    }
    // Only remove managed files from this update's own staging folder. Never
    // recurse into unknown files or remove user directories alongside them.
    for (const auto &file : files)
    {
        QFile::remove(stage.filePath(file));
        const auto parent = QFileInfo(file).path();
        if (parent != ".")
        {
            stage.rmpath(parent);
        }
    }
    app.rmdir(name);
}

}  // namespace chatterino

#else
namespace chatterino {
bool startLumaFolderUpdate(const QString &, const QString &, QString &error)
{
    error = "Folder updates require Windows.";
    return false;
}
}  // namespace chatterino
#endif
