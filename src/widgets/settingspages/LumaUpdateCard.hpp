// SPDX-License-Identifier: MIT
#pragma once

#include "common/LumaRelease.hpp"

#include <QFile>
#include <QFrame>
#include <QNetworkAccessManager>
#include <QTemporaryDir>

#include <memory>

class QLabel;
class QProgressBar;
class QPushButton;

namespace chatterino {

class LumaUpdateCard final : public QFrame
{
public:
    explicit LumaUpdateCard(QWidget *parent);
    ~LumaUpdateCard() override;

private:
    enum class Step { Check, Download, Cancel, Install, Busy };
    void showState(Step step, const QString &message, const QString &action);
    void fail(const QString &message);
    void check();
    void download();
    void consume(QNetworkReply *reply);
    void install();

    const luma::Package package_;
    luma::Release release_;
    Step step_{Step::Check};
    QLabel *status_;
    QPushButton *action_;
    QProgressBar *progress_;
    QNetworkAccessManager network_;
    QNetworkReply *active_{};
    std::shared_ptr<QTemporaryDir> staging_;
    QFile file_;
    bool writeFailed_{};
};

}  // namespace chatterino
