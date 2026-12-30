// SPDX-License-Identifier: MIT
#pragma once

#include <QString>

namespace chatterino {

// The caller has already checked the release version, size and SHA-256. On
// success the caller must now close the original application normally.
bool startLumaFolderUpdate(const QString &archive, const QString &version,
                           QString &error);

#ifdef Q_OS_WIN
int applyLumaFolderUpdate();
void finishLumaFolderUpdate();
#endif

}  // namespace chatterino
