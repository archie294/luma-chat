#pragma once

#include <QColor>

namespace chatterino {

struct Message;

// The settings swatches and row indicators share the same palette.
struct LumaHighlightStyle {
    QRgb accent;
    QRgb tint;
    QRgb lightAccent;
};

inline constexpr LumaHighlightStyle LUMA_MOD{0xff43edb8, 0xff1bce9b, 0xff008663};
inline constexpr LumaHighlightStyle LUMA_LINK{0xffbc98ff, 0xff9c64ff, 0xff733fd3};
inline constexpr LumaHighlightStyle LUMA_BITS{0xffffcd56, 0xffffa628, 0xffb06000};

// Content predicates only. Display preferences never affect activity events or
// the existing highlight, notification, and moderation pipelines.
bool isLumaModeratorMessage(const Message &message);
bool isLumaLinkMessage(const Message &message);
bool isLumaBitsMessage(const Message &message);

}  // namespace chatterino
