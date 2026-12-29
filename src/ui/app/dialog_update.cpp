#include "include/ui/app/GuiStartup.h"
#include "include/ui/app/OwnBoxRelease.h"
#include "include/global/HTTPRequestHelper.hpp"
#include "include/global/Utils.hpp"
#include <QApplication>
#include <QCryptographicHash>
#include <QFileInfo>
#include <QJsonDocument>
#include <QMessageBox>
#include <QPointer>
#include <QProcess>
#include <QProgressDialog>
#include <QTemporaryFile>
#include "include/ui/app/dialog_update.h"

#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QLabel>
#include <QPushButton>
#include <QScreen>
#include <QTextBrowser>
#include <QVBoxLayout>

#include "NkrVersion.h"

DialogUpdate::DialogUpdate(const QString &version, bool preRelease, const QString &notes, const QUrl &releaseUrl,
                           bool canUpdate, const QString &notice, QWidget *parent) : QDialog(parent) {
    setWindowTitle(preRelease ? tr("Update (Pre-release)") : tr("Update"));

    auto *heading = new QLabel(tr("OwnBox %1 is available, you are using %2.").arg(version, QStringLiteral(NKR_VERSION)), this);
    heading->setTextFormat(Qt::PlainText);
    heading->setWordWrap(true);

    auto *notesView = new QTextBrowser(this);
    notesView->setOpenLinks(false);
    connect(notesView, &QTextBrowser::anchorClicked, this, [](const QUrl &url) {
        if (url.scheme() == QLatin1String("https") || url.scheme() == QLatin1String("http")) QDesktopServices::openUrl(url);
    });
    if (notes.isEmpty()) {
        notesView->setPlainText(tr("Release notes are unavailable."));
    } else {
        notesView->setMarkdown(notes);
    }

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(heading);
    layout->addWidget(notesView, 1);
    if (!notice.isEmpty()) {
        auto *noticeLabel = new QLabel(notice, this);
        noticeLabel->setTextFormat(Qt::PlainText);
        noticeLabel->setWordWrap(true);
        layout->addWidget(noticeLabel);
    }

    auto *buttons = new QDialogButtonBox(this);
    if (canUpdate) buttons->addButton(tr("Update", "button"), QDialogButtonBox::AcceptRole);
    auto *openInBrowser = buttons->addButton(tr("Open in browser"), QDialogButtonBox::ActionRole);
    buttons->addButton(tr("Close"), QDialogButtonBox::RejectRole);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        emit updateRequested();
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(openInBrowser, &QPushButton::clicked, this, [this, releaseUrl] {
        QDesktopServices::openUrl(releaseUrl);
        accept();
    });
    layout->addWidget(buttons);

    QSize size(fontMetrics().averageCharWidth() * 80, fontMetrics().lineSpacing() * 28);
    if (const auto *screen = parent != nullptr ? parent->screen() : this->screen()) {
        size = size.boundedTo(screen->availableGeometry().size() * 0.8);
    }
    resize(size);
}

namespace {
    QString updateText(const char *en, const char *zh) {
        return QString::fromUtf8(GuiStartup::TranslationLocale().startsWith("zh") ? zh : en);
    }

    QPointer<QProgressDialog> updateProgress(QWidget *parent, const QString &message, const std::stop_source &cancel) {
        auto *dlg = new QProgressDialog(message, updateText("Cancel", "取消"), 0, 0, parent);
        dlg->setWindowTitle(QStringLiteral("OwnBox"));
        dlg->setWindowModality(Qt::WindowModal);
        dlg->setMinimumDuration(0);
        QObject::connect(dlg, &QProgressDialog::canceled, dlg, [cancel, dlg] {
            cancel.request_stop();
            dlg->deleteLater();
        });
        QObject::connect(dlg, &QObject::destroyed, [cancel] { cancel.request_stop(); });
        dlg->show();
        return dlg;
    }

    void downloadRelease(QWidget *parent, const OwnBoxRelease::Release &release, const std::function<void()> &quit) {
        const std::stop_source cancel;
        const auto progress = updateProgress(parent, updateText("Downloading and verifying the update…", "正在下载并校验更新包…"), cancel);
        const QString dir = QCoreApplication::applicationDirPath();
        runOnNewThread([=] {
            HttpGetOptions options;
            options.strictTls = true;
            options.maxBytes = release.bytes;
            options.cancel = cancel.get_token();
            const auto response = NetworkRequestHelper::HttpGet(release.download, options);
            if (cancel.stop_requested()) return;
            QString name;
            if (response.status == 200 && response.error.isEmpty() && response.data.size() == release.bytes &&
                QCryptographicHash::hash(response.data, QCryptographicHash::Sha256).toHex() == release.sha256) {
                QTemporaryFile archive(dir + "/OwnBox-update-XXXXXX.zip");
                if (archive.open() && archive.write(response.data) == release.bytes && archive.flush()) {
                    archive.setAutoRemove(false);
                    name = archive.fileName();
                    archive.close();
                }
            }
            runOnUiThread([=] {
                if (progress && !cancel.stop_requested() && !progress->wasCanceled()) {
                    progress->hide();
                    progress->deleteLater();
                    const QString helper = dir + "/updater.old";
                    if (!name.isEmpty() && (!QFile::exists(helper) || QFile::remove(helper)) &&
                        QFile::copy(dir + "/updater.exe", helper) &&
                        QProcess::startDetached(helper, {QFileInfo(name).fileName(), QString::fromLatin1(release.sha256),
                                                        QString::number(QCoreApplication::applicationPid())}, dir)) {
                        quit();
                        return;
                    }
                    QMessageBox::warning(parent, "OwnBox", updateText(
                        "Download, verification or update launch failed. Your installation is unchanged.",
                        "下载、校验或启动更新失败。已保留当前安装，请检查网络和目录写入权限。"));
                }
                if (!name.isEmpty()) QFile::remove(name);
            });
        });
    }
}

void DialogUpdate::check(QWidget *parent, bool previews, const std::function<void()> &quitForUpdate) {
    const std::stop_source cancel;
    const auto progress = updateProgress(parent, updateText("Checking for updates…", "正在检查更新…"), cancel);
    runOnNewThread([=] {
        HttpGetOptions options;
        options.strictTls = true;
        options.maxBytes = 4 * 1024 * 1024;
        options.cancel = cancel.get_token();
        const auto response = NetworkRequestHelper::HttpGet(
            "https://api.github.com/repos/Own716/OwnBox-for-Windows/releases?per_page=50", options);
        if (cancel.stop_requested()) return;
        const auto feed = QJsonDocument::fromJson(response.data);
        const bool ok = response.status == 200 && response.error.isEmpty() && feed.isArray();
        const auto release = OwnBoxRelease::newest(feed.array(), previews);
        runOnUiThread([=] {
            if (!progress || cancel.stop_requested() || progress->wasCanceled()) return;
            progress->hide();
            progress->deleteLater();
            if (!ok) {
                QMessageBox::warning(parent, "OwnBox", updateText("Could not check for updates. Try again later.",
                                                                "无法获取版本列表，请检查网络后重试。"));
                return;
            }
            if (release.version <= QVersionNumber::fromString(QStringLiteral(NKR_VERSION))) {
                QMessageBox::information(parent, "OwnBox", previews ?
                    updateText("No newer version is available.", "当前已是最新版本。") :
                    updateText("No newer stable version. Enable preview updates in Settings to include previews.",
                               "暂无更新的正式版。可在「偏好设置 → 常规」中开启预览版更新。"));
                return;
            }
            const auto dir = QCoreApplication::applicationDirPath();
            bool install = false;
#if defined(Q_OS_WIN) && defined(Q_PROCESSOR_X86_64)
            install = !release.download.isEmpty() && QFileInfo(dir + "/updater.exe").isFile() && QFileInfo(dir).isWritable();
#endif
            const auto notice = install ?
                updateText("Updating will close and restart OwnBox. Back up your settings first.",
                           "更新将关闭并重新启动 OwnBox。请先备份配置。") :
                updateText("Open the release page to download this update manually.", "请打开发行页面手动下载本次更新。");
            auto *dialog = new DialogUpdate(release.version.toString(), release.preview, release.notes,
                                            QUrl(release.page), install, notice, parent);
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            connect(dialog, &DialogUpdate::updateRequested, parent, [=] { downloadRelease(parent, release, quitForUpdate); });
            dialog->open();
        });
    });
}
