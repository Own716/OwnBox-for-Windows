#pragma once
#include "include/configs/RuleSetMirror.h"
#include "include/configs/common/Protocols.h"
#include "include/configs/sub/RouteUpdater.hpp"
#include "include/engine/services/Dashboard.h"
#include "include/ui/setting/RouteItem.h"
#include "include/ui/setting/dialog_basic_settings.h"
#include "include/ui/setting/route/RouteRuleList.h"
#include "include/ui/utils/LatencyGrade.h"

#include <future>
#include <QSpinBox>

static void exerciseDesktopUpdate(MainWindow *window, const QString &output) {
    using namespace Configs;
    auto &settings = *dataManager->settingsRepo;
    const auto capture = [&](QDialog &dialog, const QString &name) {
        QTest::qWait(MobileTest::filming() ? 1350 : 160);
        require(dialog.grab().save(output + "/" + name + ".png"), name);
    };
    if (QFile::exists(":/dashboard/index.html")) {
        Engine::Dashboard::SeedApi();
        require(QFileInfo("sb-dashboard/index.html").size() > 0 && QFileInfo("sb-dashboard/ownbox.html").size() > 0 &&
                QDir("sb-dashboard/assets").entryList({"*.js"}, QDir::Files).size() > 0,
                "offline dashboard, launcher and assets extracted");
    }
    for (const auto &preset : {"Bypass_China", "Proxy_China_Blocked", "Bypass_Iran", "Bypass_Russia", "Proxy_Russia_Blocked"}) {
        QString reason, warning;
        bool legacy = false;
        const auto raw = bundled_route_profile(QString(routeProfilesUrl) + preset);
        const auto backup = RouteProfile::FromShareInput(raw, &reason, &warning, &legacy);
        require(backup && !backup->Rules.isEmpty() && reason.isEmpty(), QString("read embedded route ") + preset);
    }
    require(bundled_route_profile(QString(routeProfilesUrl) + "../schema/sing-box.json").isEmpty(),
            "ignore a path outside the presets");
    {
        DialogBasicSettings dialog(window);
        dialog.setModal(true);
        dialog.show();
        auto *hide = dialog.findChild<QCheckBox *>("start_minimal");
        auto *tray = dialog.findChild<QCheckBox *>("disable_tray");
        auto *stall = dialog.findChild<QCheckBox *>("url_test_check_stall");
        auto *look = dialog.findChild<QComboBox *>("profile_table_style");
        auto *tabs = dialog.findChild<QTabWidget *>("tabWidget");
        require(hide && tray && stall && look && tabs, "startup, test and table controls exist");
        require(tray->isChecked() && !hide->isEnabled(), "tray disabled blocks hidden startup");
        tray->click();
        require(hide->isEnabled(), "tray available restores startup toggle");
        tray->click();
        require(!hide->isEnabled(), "tray change applies immediately");
        require(look->count() >= 2, "classic and refined looks both retained");
        for (int i = 0; i < tabs->count(); ++i) {
            if (tabs->widget(i)->isAncestorOf(stall)) tabs->setCurrentIndex(i);
        }
        require(stall->isChecked() && stall->isVisible(), "stall check defaults on in testing");
        capture(dialog, "testing");
        stall->click();
        const QList<QPair<QString,int>> limits{
            {"log_file_total_mb", 32}, {"log_file_max_mb", 8}, {"log_file_count", 6},
            {"log_file_hours", 12}, {"log_file_keep_days", 7}};
        for (const auto &[key, value] : limits) {
            auto *spin = dialog.findChild<QSpinBox *>(key);
            require(spin != nullptr, key + " is present");
            for (int i = 0; i < tabs->count(); ++i) {
                if (tabs->widget(i)->isAncestorOf(spin)) tabs->setCurrentIndex(i);
            }
            spin->setValue(value);
            require(spin->value() == value, key + " accepts value");
        }
        capture(dialog, "logs");
        dialog.accept();
        require(dialog.result() == QDialog::Accepted, "basic settings accepted");
        SettingsRepo readback(dataManager->getDatabase());
        require(!readback.url_test_check_stall && readback.log_file_total_mb == 32 &&
                    readback.log_file_max_mb == 8 && readback.log_file_count == 6 &&
                    readback.log_file_hours == 12 && readback.log_file_keep_days == 7,
                "stall and file limits persisted together");
    }
    {
        DialogBasicSettings reopened(window);
        auto *stall = reopened.findChild<QCheckBox *>("url_test_check_stall");
        require(stall && !stall->isChecked(), "reopen reads saved toggle");
        stall->click();
        reopened.reject();
        require(!settings.url_test_check_stall, "cancel does not change saved toggle");
    }
    QStringList editors;
    if (MobileTest::filming()) {
        editors = {"sstp","netbird","sudoku","wireguard","tailscale","naive","autoselector"};
    } else {
        for (const auto &protocol : Protocols::All()) editors.append(protocol.Id());
    }
    for (const QString &type : editors) {
        auto profile = ProfilesRepo::NewProfile(type);
        require(profile && profile->outbound && profile->type == type, type + " profile factory");
        DialogEditProfile editor(type, settings.current_group, window);
        editor.setModal(true);
        editor.show();
        QTest::qWait(80);
        auto *box = editor.findChild<QDialogButtonBox *>("buttonBox");
        require(box && box->isVisible(), type + " editor buttons visible");
        capture(editor, type);
        editor.resize(editor.width(), 450);
        QTest::qWait(80);
        for (auto id : {QDialogButtonBox::Ok, QDialogButtonBox::Cancel}) {
            auto *b = box->button(id);
            require(b && b->isVisible() && editor.rect().contains(b->mapTo(&editor, b->rect().center())),
                    type + " button remains visible when shortened");
        }
        editor.reject();
    }
    auto failed = ProfilesRepo::NewProfile("socks");
    failed->SetLatency(kLatencyStalled);
    require(!failed->IsWorking() && !failed->DisplayLatency().isEmpty(), "stalled profile never treated as healthy");
    const bool savedProxy = settings.net_use_proxy;
    settings.net_use_proxy = true;
    auto route = std::make_shared<RouteProfile>();
    route->isRemote = true;
    route->remoteURL = QString(routeProfilesUrl) + "Bypass_China";
    QString warning;
    auto fetch = [&] {
        warning.clear();
        return std::async(std::launch::async, [&] { return RouteUpdate::UpdateProfile(route, &warning); }).get();
    };
    require(fetch().isEmpty() && !warning.isEmpty() && !route->Rules.isEmpty() && !route->remoteLastUpdate,
            "bundled profile loaded on first failure without faking success timestamp");
    const auto original = route->Rules;
    route->remoteLastUpdate = 123;
    require(!fetch().isEmpty() && original == route->Rules && route->remoteLastUpdate == 123,
            "preserve earlier remote rules");
    route->remoteLastUpdate = 0;
    route->remoteURL = "https://example.invalid/Bypass_China";
    require(!fetch().isEmpty() && original == route->Rules, "unrelated URLs never use a bundled preset");
    settings.net_use_proxy = savedProxy;
    for (const auto &name : {"China","Iran","Russia"}) {
        const auto data = bundled_route_profile(QString(routeProfilesUrl) + "Profile_" + name);
        QString error;
        bool link = false;
        const auto routes = RouteProfile::FromRemoteRoutesLink(data, &link, &error);
        require(link && !routes.isEmpty() && error.isEmpty(), QString("bundled remote links parse ") + name);
    }
    {
        auto *dialog = openRouting(window);
        auto *dns = dialog->findChild<QComboBox *>("dns_final_out");
        require(dns && dns->count() == 3 && dns->currentText() == "auto", "automatic DNS is available by default");
        dns->setCurrentText("direct");
        closeRouting(window, dialog, true);
        require(settings.dns_final_out == "direct", "explicit DNS choice applies");
        dialog = openRouting(window);
        dns = dialog->findChild<QComboBox *>("dns_final_out");
        require(dns && dns->currentText() == "direct", "explicit DNS choice survives reopen");
        dns->setCurrentText("auto");
        closeRouting(window, dialog, true);
        require(settings.dns_final_out == "auto", "automatic DNS restored");
    }
    {
        route->isRemote = false;
        route->remoteURL.clear();
        RouteItem editor(window, route);
        editor.setModal(true);
        editor.show();
        auto *tabs = editor.findChild<QTabWidget *>("tabWidget");
        auto *list = editor.findChild<RouteRuleList *>();
        require(list && tabs && list->selectionMode() == QAbstractItemView::ExtendedSelection,
                "route editor allows multiple selection");
        tabs->setCurrentWidget(editor.findChild<QWidget *>("rulesTab"));
        QTest::qWait(140);
        list->setFocus();
        const int before = list->model()->rowCount();
        require(before >= 3, "two or more rules and a final row");
        for (int i = 0; i < 2; ++i) {
            auto index = list->model()->index(i, 0);
            QTest::mouseClick(list->viewport(), Qt::LeftButton, i ? Qt::ControlModifier : Qt::NoModifier,
                              list->visualRect(index).center());
        }
        require(list->selectionModel()->selectedRows().size() == 2, "two routing rows selected");
        capture(editor, "routes-multiple");
        QTest::keyClick(list, Qt::Key_Delete);
        QTest::qWait(150);
        require(list->model()->rowCount() == before - 2, "delete two rules");
        QTest::keyClick(list, Qt::Key_Z, Qt::ControlModifier);
        QTest::qWait(150);
        require(list->model()->rowCount() == before, "undo restores two rules together");
        QTest::keySequence(list, QKeySequence(QKeySequence::Redo));
        QTest::qWait(150);
        require(list->model()->rowCount() == before - 2, "redo removes the same two rules");
        editor.hide();
    }
}

static void exerciseRemoteRoute(MainWindow *window, const QString &output) {
    using namespace Configs;
    auto &settings = *dataManager->settingsRepo;
    const bool proxy = settings.net_use_proxy;
    const bool stop = settings.kill_switch;
    settings.net_use_proxy = true;
    settings.kill_switch = true;
    require(!Configs_network::CanOfferDirectRouteFetch(), "locked network does not offer a direct download");
    settings.kill_switch = false;
    require(Configs_network::CanOfferDirectRouteFetch(), "offer manual download with no running node");
    auto route = std::make_shared<RouteProfile>();
    route->isRemote = true;
    route->remoteURL = "http://127.0.0.1:19287/profile";
    route->name = "本机路由测试";
    RouteItem dialog(window, route);
    dialog.show();
    auto *fetch = dialog.findChild<QPushButton *>("remoteFetchBtn");
    auto *preview = dialog.findChild<QPushButton *>("remotePreviewBtn");
    require(fetch && preview && fetch->isVisible() && preview->isVisible(), "both remote actions visible");
    const auto click = [&](QPushButton *button, bool confirm) {
        bool asked = false;
        QTimer::singleShot(90, &dialog, [&] {
            auto *prompt = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            require(prompt && prompt->defaultButton() == prompt->button(QMessageBox::Cancel), "cancel is default");
            auto *direct = prompt->findChild<QPushButton *>("remoteDirectOnce");
            require(direct != nullptr, "prompt contains one-time direct action");
            asked = true;
            if (confirm) direct->click();
            else prompt->button(QMessageBox::Cancel)->click();
        });
        button->click();
        require(asked, "no silent one-time direct access");
    };
    click(fetch, false);
    require(fetch->isEnabled() && !dialog.chain->remoteLastUpdate, "cancel keeps route and buttons");
    click(preview, true);
    QPointer<QDialog> result;
    require(QTest::qWaitFor([&] {
        for (auto *d : dialog.findChildren<QDialog *>(QString(), Qt::FindDirectChildrenOnly)) {
            if (d->isVisible() && d->findChild<QPlainTextEdit *>()) result = d;
        }
        return !result.isNull();
    }, 5000), "received local route preview");
    require(!dialog.chain->remoteLastUpdate && result->findChild<QPlainTextEdit *>()->isReadOnly(), "preview is read-only");
    MobileTest::pause();
    require(result->grab().save(output + "/remote-preview.png"), "capture remote preview");
    result->reject();
    QTest::qWait(80);
    QTimer closer;
    QObject::connect(&closer, &QTimer::timeout, &dialog, [&] {
        auto *message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (message && message->standardButtons() == QMessageBox::Ok) message->accept();
    });
    closer.start(140);
    auto *url = dialog.findChild<QLineEdit *>("remoteUrlEdit");
    auto *outbound = dialog.findChild<QComboBox *>("defaultCombo");
    require(url && outbound && outbound->count() >= 2, "editable remote URL and final outbound");
    const int original = outbound->currentIndex();
    const int changed = original == 0 ? 1 : 0;
    const auto waitForRejection = [&] {
        require(QTest::qWaitFor([&]{ return fetch->isEnabled(); }, 5000), "stale download completed");
        require(!dialog.chain->remoteLastUpdate, "discard stale response before replacing rules");
    };
    click(fetch, true);
    url->setText(route->remoteURL + "?other");
    waitForRejection();
    require(url->text().endsWith("?other"), "edited URL survives a late response");
    url->setText(route->remoteURL);
    click(fetch, true);
    outbound->setCurrentIndex(changed);
    waitForRejection();
    require(outbound->currentIndex() == changed, "edited outbound survives a late response");
    outbound->setCurrentIndex(original);
    click(fetch, true);
    require(QTest::qWaitFor([&]{ return fetch->isEnabled(); }, 5000), "remote fetch completed");
    require(dialog.chain->remoteLastUpdate > 0 && std::any_of(dialog.chain->Rules.cbegin(), dialog.chain->Rules.cend(), [](const auto &rule){ return rule->remote; }), "fetched route received remote rules");
    require(!route->remoteLastUpdate && settings.net_use_proxy, "editor isolated and proxy preference unchanged");
    auto *tabs = dialog.findChild<QTabWidget *>("tabWidget");
    auto *list = dialog.findChild<RouteRuleList *>();
    require(tabs && list, "rules page and list exist");
    const int tab = tabs->indexOf(dialog.findChild<QWidget *>("rulesTab"));
    require(tab >= 0, "rules tab available after download");
    QTest::mouseClick(tabs->tabBar(), Qt::LeftButton, Qt::NoModifier, tabs->tabBar()->tabRect(tab).center());
    MobileTest::pause(1250);
    require(list->isVisible() && list->model()->rowCount() >= 4, "three downloaded rules and final outbound visible");
    require(dialog.grab().save(output + "/remote-fetched.png"), "capture fetched route");
    dialog.hide();
    settings.net_use_proxy = proxy;
    settings.kill_switch = stop;
}
