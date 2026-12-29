#pragma once

class QHBoxLayout;
class QPixmap;
class QWidget;

namespace chatterino {

QPixmap lumaPulseIcon(bool active);
void addLumaActivity(QWidget *container, QHBoxLayout *layout);

}  // namespace chatterino
