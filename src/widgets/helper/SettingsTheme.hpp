#pragma once

#include <QColor>
#include <QString>

namespace chatterino {

struct SettingsTheme {
    QColor background;
    QColor surface;
    QColor raisedSurface;
    QColor text;
    QColor mutedText;
    QColor accent;
    QColor selectionSurface;
    QString interfaceFontFamily;
    int interfaceFontSize;
};

inline const SettingsTheme &settingsTheme()
{
    static const SettingsTheme value{
        .background = QColor(QStringLiteral("#0e0e15")),
        .surface = QColor(QStringLiteral("#191a24")),
        .raisedSurface = QColor(QStringLiteral("#292b3c")),
        .text = QColor(QStringLiteral("#f4f3ff")),
        .mutedText = QColor(QStringLiteral("#a5abc3")),
        .accent = QColor(QStringLiteral("#b79aff")),
        .selectionSurface = QColor(QStringLiteral("#392c55")),
        .interfaceFontFamily = QStringLiteral("Segoe UI"),
        .interfaceFontSize = 10,
    };
    return value;
}

}
