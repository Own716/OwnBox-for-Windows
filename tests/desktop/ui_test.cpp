#include "include/ui/app/OwnBoxRelease.h"
#include "include/ui/setting/dialog_compound_test.h"
#include "include/ui/profile/dialog_edit_profile.h"
#include "include/global/HTTPRequestHelper.hpp"
#include <QDialogButtonBox>
#include <QScrollArea>
#include <QApplication>
#include <QHeaderView>
#include <QMenu>
#include "include/global/CountryHelper.hpp"
#include <QScrollBar>
#include "include/engine/connection/ConnectionManager.h"
#include "include/engine/connection/EngineState.h"
#include "NkrVersion.h"
#include <QTemporaryDir>
#include <QTabBar>
#include <QToolButton>
#include <QListView>
#include <QTabWidget>
#include <QTest>
#include <QPainter>
#include <QDialog>
#include <QAction>
#include <QPushButton>
#include <QTimer>
#include <QProgressBar>
#include <QLabel>
#include <QLineEdit>
#include "include/ui/utils/ProfilesTableModel.h"
#include <QScreen>
#include <cstdio>
#include <cstdlib>
#include "include/ui/mainwindow.h"
#include "include/ui/app/GuiStartup.h"
#include "include/engine/app/Bootstrap.h"
#include "include/engine/EngineHost.h"
#include "include/engine/services/ProfileService.h"
#include "include/database/GroupsRepo.h"
#include "include/database/ProfilesRepo.h"
#include "include/ui/setting/ThemeManager.hpp"
#include "include/api/RPC.h"

static void require(bool ok, const QString &note) {
    fprintf(stderr, "%s  %s\n",ok ? "PASS" : "FAIL",qPrintable(note));
    if (!ok) std::_Exit(2);
}

#include "mobile_test.hpp"
#include "routing_test.hpp"
#include "parity_test.hpp"

static void fixture() {
    using namespace Configs;
    auto &gr = dataManager->groupsRepo;
    auto &pr = dataManager->profilesRepo;
    auto first = gr->GetGroup(gr->GetGroupsTabOrder().first());
    dataManager->settingsRepo->current_group = first->id;
    if (qEnvironmentVariableIsSet("EMPTY_CASE")) return;
    const QStringList groups{"亚太专线","全球优选","备用线路","本地配置"};
    const QStringList names{"香港 01 · 中环","新加坡 01 · 滨海湾","日本 01 · 东京","中国台湾 01 · 台北","韩国 01 · 首尔","日本 02 · 大阪","香港 02 · 九龙","德国 01 · 法兰克福","美国 01 · 洛杉矶","英国 01 · 伦敦","加拿大 01 · 温哥华","澳大利亚 01 · 悉尼"};
    const QStringList cc{"HK","SG","JP","TW","KR","JP","HK","DE","US","GB","CA","AU"};
    const QStringList protocols{"vless","trojan","hysteria","shadowsocks","vless","tuic","trojan","hysteria","vless","tuic","trojan","shadowsocks"};
    const int ms[]={28,47,62,39,76,69,33,185,148,211,163,127};
    const int totals[]={200,500,100,0}, used[]={73,136,12,0}, sizes[]={7,12,5,2};
    for(int k=0;k<4;k++){
        auto g=k==0? first : gr->NewGroup();
        g->name=groups[k];
        g->visible_columns=0x7f;
        if(k<3){
            g->url=QString("https://group%1.example.invalid/demo").arg(k);
            g->sub_last_update=QDateTime::currentSecsSinceEpoch()-3600*(k+1);
            auto &info=g->sub_info;
            info.valid=info.has_quota=true;
            info.total=qint64(totals[k])<<30;
            info.download=qint64(used[k])<<30;
            info.upload=qint64(k+1)*1450*1024*1024;
            info.expire=QDateTime(QDate(2027,k+2,18-k), QTime(12,0)).toSecsSinceEpoch();
        }
        if(k) require(gr->AddGroup(g), "create group "+g->name);
        else require(gr->Save(g), "rename original group");
        QList<std::shared_ptr<Profile>> rows;
        for(int j=0;j<sizes[k];j++) {
            int i=(j+(k==1?7:k*2))%12;
            auto row=pr->NewProfile(protocols[i]);
            row->outbound->name=row->name=names[i];
            row->outbound->server=QString("%1%2.example.net").arg(cc[i].toLower()).arg(j+1,2,10,QLatin1Char('0'));
            row->outbound->server_port=443;
            row->SetLatency(ms[i]+k*4);
            row->ip_out=QString("192.0.2.%1").arg(10+i*5+k);
            row->test_country=cc[i];
            row->dl_speed=QString::number((988-i*35+k*17)/10.0,'f',1)+" Mbps";
            row->traffic_downlink=(1980+150*i+120*k)*1024LL*1024;
            row->traffic_uplink=(78+17*i)*1024LL*1024;
            rows+=row;
        }
        require(pr->AddProfileBatch(rows,g->id),"insert "+QString::number(rows.count())+" sample profiles");
    }
    if (qEnvironmentVariableIsSet("GROUP_TEST")) {
        for (int i=1; i<=20; ++i) {
            auto group = gr->NewGroup();
            group->name = QString("分组导航测试 %1").arg(i);
            require(gr->AddGroup(group), "create overflow group");
        }
    }
}

static void exerciseMoves() {
    using namespace Configs;
    auto &groups = dataManager->groupsRepo;
    auto &profiles = dataManager->profilesRepo;
    const auto ids = groups->GetGroupsTabOrder();
    require(ids.size() >= 3, "move fixture has three groups");
    const auto members = [&](int gid) { return groups->GetGroup(gid)->profiles; };
    const int a = ids[0], b = ids[1], c = ids[2];
    const auto originalA = members(a), originalB = members(b), originalC = members(c);
    const int x = originalA.first(), y = originalB.first();
    int moved = 0;
    for (int i = 0; i < 50; ++i) {
        require(!Engine::ProfileService::MoveToGroup({x}, b, &moved) && moved == 1 &&
                !members(a).contains(x) && members(b).count(x) == 1 && profiles->GetProfile(x)->gid == b,
                "single move updates both lists and profile");
        require(!Engine::ProfileService::MoveToGroup({x}, a, &moved) && moved == 1 &&
                members(a).count(x) == 1 && !members(b).contains(x) && profiles->GetProfile(x)->gid == a,
                "reverse move restores source membership");
    }
    require(!Engine::ProfileService::MoveToGroup({x, y, x, originalC.first()}, c, &moved) && moved == 2 &&
            members(c).size() == originalC.size()+2 && members(c).count(x) == 1 && members(c).count(y) == 1 &&
            !members(a).contains(x) && !members(b).contains(y) && profiles->GetProfile(x)->gid == c &&
            profiles->GetProfile(y)->gid == c, "batch move from two sources deduplicates without losing profiles");
    const auto after = members(c);
    require(!Engine::ProfileService::MoveToGroup({x, y}, c, &moved) && moved == 0 && members(c) == after,
            "moving to the same group is a no-op");
    require(Engine::ProfileService::MoveToGroup({x}, -999, &moved).has_value() && !moved && members(c) == after,
            "invalid target preserves source");
}

int main(int argc,char**argv){
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication a(argc,argv);
    QApplication::setQuitOnLastWindowClosed(false);
    {
        using namespace OwnBoxRelease;
        const auto name = QStringLiteral("OwnBox-1.0.10-Windows-x64-preview.zip");
        QJsonObject file{{"name", name}, {"browser_download_url", repo + "/download/v1.0.10/" + name},
                         {"size", 100}, {"digest", "sha256:" + QString(64, 'a')}};
        QJsonObject next{{"tag_name", "v1.0.10"}, {"prerelease", true}, {"draft", false}, {"assets", QJsonArray{file}}};
        QJsonObject stable{{"tag_name", "v1.0.9"}, {"prerelease", false}, {"draft", false}};
        QJsonObject draft = stable;
        draft["tag_name"] = "v3.0.0";
        draft["draft"] = true;
        const QJsonArray feed{draft, next, stable};
        require(newest(feed, false).version == QVersionNumber(1, 0, 9), "stable channel excludes preview and draft");
        require(newest(feed, true).sha256.size() == 64, "newest preview with matching package and digest");
        file["browser_download_url"] = "https://example.invalid/" + name;
        next["assets"] = QJsonArray{file};
        require(newest({next}, true).download.isEmpty(), "foreign package cannot be installed");
        file["browser_download_url"] = repo + "/download/v1.0.10/" + name;
        file["digest"] = "";
        next["assets"] = QJsonArray{file};
        require(newest({next}, true).download.isEmpty(), "reject metadata without digest");
    }
    const QString output = QDir::current().absoluteFilePath(qEnvironmentVariable("CAPTURE_DIR","captures"));
    QDir().mkpath(output);
    QTemporaryDir tmp;
    require(tmp.isValid(),"temporary database directory");
    Engine::Bootstrap::SetSoftwareNames();
    GuiStartup::LoadEmojiFont();
    QStringList args={"OwnBox","-appdata",tmp.path()};
    auto dir=Engine::Bootstrap::ResolveDataDir(args,QDir::current());
    Configs::SetBasePath(dir.wd.absolutePath());
    const QString legacy = qEnvironmentVariable("LEGACY_DB");
    if (!legacy.isEmpty())
        require(QDir().mkpath(dir.configDir) && QFile::copy(legacy, QDir(dir.configDir).filePath("ownbox.db")), "copy legacy DB");
    Engine::Bootstrap::OpenDataDir(dir,args);
    Engine::Bootstrap::PrepareRuntime();
    LogThread=new QThread;LogThread->start();
    auto &s=Configs::dataManager->settingsRepo;
    s->language=qEnvironmentVariableIsSet("EN_CASE") ? 1 : 2;
    s->disable_tray=true;
    s->theme=qEnvironmentVariable("QA_THEME","Fusion");
    s->font="Noto Sans CJK SC";s->font_size=10;
    s->show_config_security=false;
    GuiStartup::SetupIconTheme();GuiStartup::LoadTranslator();
    API::defaultClient=new API::Client();
    auto *engine=Engine::EngineHost::create(); // UI tests do not launch a core, proxy, tray or local server.
    if (!legacy.isEmpty()) {
        using namespace Configs;
        auto &groups = *dataManager->groupsRepo;
        const auto g = groups.GetGroup(71);
        const auto node = dataManager->profilesRepo->GetProfile(701);
        const auto route = dataManager->routesRepo->GetRouteProfile(81);
        require(g && g->name == "原有订阅" && g->profiles == QList<int>{701} && g->url == "https://example.invalid/original" && s->current_group == 71, "legacy group, URL and active group");
        require(node && node->outbound && node->outbound->server == "192.0.2.1" && node->outbound->server_port == 1080 && node->traffic_downlink == 1048576, "legacy node and traffic counters");
        require(route && route->name == "已有方案" && route->Rules.size() == 1 && route->Rules.first()->outboundID == 701 && route->Rules.first()->domain.contains("example.invalid"), "existing route still points to existing node");
        require(groups.GetGroupsTabOrder() == QList<int>{72,71} && groups.SetGroupsTabOrder({71,72}) && groups.GetGroupsTabOrder() == QList<int>{71,72}, "legacy group order and reorder");
        require(dataManager->routesRepo->Save(route) && dataManager->routesRepo->GetRouteProfile(81)->Rules.size() == 1, "re-save legacy route without loss");
        QDir::setCurrent(output);
        tmp.remove();
        std::_Exit(0);
    }
    fixture();
    auto *w=UI_InitMainWindow();
    w->resize(1200,800);
    w->show();w->activateWindow();w->refresh_status();w->UpdateDataView(true);
    auto *view=w->findChild<QTableView*>("profilesTableView");
    auto *tabs=w->findChild<QTabWidget*>("tabWidget");
    require(view && tabs,"native main window / profiles / tabs");
    if(view->model()->rowCount()) view->selectRow(0);
    QTest::qWait(550);
    auto shot=[&](const QString &name){
        QTest::qWait(180);
        QString path=output+"/"+name+".png";
        fprintf(stderr,"Frame %d x %d\n",w->width(),w->height());
        require(w->grab().save(path),name);
    };
    auto *quick=w->findChild<QTableView*>("deskTable");
    auto *bar=w->findChild<QTabBar*>("deskGroups");
    auto *name=w->findChild<QLabel*>("deskProfile");
    auto *stats=w->findChild<QTabWidget*>("stats_widget");
    require(quick && bar && name && stats,"OwnBox dashboard");
    require(w->windowTitle().contains("OwnBox"),"window title contains OwnBox");
    const auto version = QStringLiteral(NKR_VERSION);
    bool hasPreviewVersion = false;
    for (auto *label : w->findChildren<QLabel *>()) {
        if (label->isVisible() && label->text().startsWith("v" + version + "  ·  ")) {
            hasPreviewVersion = true;
            break;
        }
    }
    require(!version.isEmpty() && hasPreviewVersion, "sidebar preview version " + version);
    require(view->model()==quick->model() && view->selectionModel()==quick->selectionModel(),"one shared model and selection");
    if(qEnvironmentVariableIsSet("PARITY_TEST") || qEnvironmentVariableIsSet("ROUTE_TEST") || qEnvironmentVariableIsSet("MOBILE_TEST") || qEnvironmentVariableIsSet("CRUD_TEST") || qEnvironmentVariableIsSet("MOVE_TEST")) {
        {
            MobileTest::Capture capture(w,output);
            if (qEnvironmentVariableIsSet("PARITY_TEST")) exerciseDesktopUpdate(w,output);
            if (qEnvironmentVariableIsSet("UPDATE_TEST")) exerciseRemoteRoute(w,output);
            if (qEnvironmentVariableIsSet("ROUTE_TEST")) routingUiTest(w,output);
            if (qEnvironmentVariableIsSet("CRUD_TEST")) exerciseRoutes(w,output);
            if (qEnvironmentVariableIsSet("MOBILE_TEST")) MobileTest::run(w,output);
            if (qEnvironmentVariableIsSet("MOVE_TEST")) exerciseMoves();
        }
        QDir::setCurrent(output);
        tmp.remove();
        std::_Exit(0);
    }
    bool video=qEnvironmentVariableIsSet("VIDEO");
    QTimer record;
    QPointF cursor(865,320);
    int frame=0,halo=0;
    if(video){
        QDir().mkpath(output+"/frames");
        record.setTimerType(Qt::PreciseTimer);
        QObject::connect(&record,&QTimer::timeout,[&]{
            auto image=w->grab();
            QPainter p(&image);
            p.setRenderHint(QPainter::Antialiasing);
            p.translate(cursor);
            if(halo>0){
                p.setPen(QPen(QColor(37,112,240,halo*31),2.4));
                p.setBrush(QColor(77,150,252,halo*7));
                p.drawEllipse(QPointF(0,0),22-halo*2,22-halo*2);
                --halo;
            }
            p.setBrush(Qt::white);p.setPen(QPen(QColor(35,49,78),1.5));
            p.drawPolygon(QPolygonF{{0,0},{1,19},{6,14},{10,22},{14,20},{10,12},{17,12}});
            p.end();
            if(!image.save(output+QString("/frames/%1.jpg").arg(++frame,5,10,QLatin1Char('0')),"jpg",97))std::_Exit(3);
        });
        record.start(50);
    }
    auto hold=[&](int ms){QTest::qWait(video ? ms : 160);};
    auto click=[&](QWidget *target,QPoint pt=QPoint()){
        require(target && target->isVisible() && target->isEnabled(),"click visible "+(target ? target->objectName() : QString()));
        if(pt.isNull())pt=target->rect().center();
        if(video){
            const QPointF start=cursor, end=target->mapTo(w,pt);
            for(int k=1;k<=12;k++) {
                double t=k/12.;cursor=start+(end-start)*(t*t*(3-2*t));QTest::qWait(43);
            }
            QTest::mouseMove(target,pt);
            QTest::qWait(70);
            halo=7;
        }
        QTest::mousePress(target,Qt::LeftButton,Qt::NoModifier,pt);
        if(video)QTest::qWait(100);
        QTest::mouseRelease(target,Qt::LeftButton,Qt::NoModifier,pt);
        QTest::qWait(200);
    };
    auto button=[&](const QString &n){return w->findChild<QPushButton*>(n);};
    if (qEnvironmentVariableIsSet("GROUP_TEST")) {
        require(bar->count() == 24 && tabs->count() == 24, "all groups present on both pages");
        auto *jump = w->findChild<QAction*>("actionGo_to_Group");
        require(jump && jump->isEnabled() && jump->shortcut() == QKeySequence("Ctrl+G"), "go-to-group shortcut enabled");
        QTest::keyClick(w, Qt::Key_G, Qt::ControlModifier);
        QTest::qWait(160);
        auto *popup = QApplication::activePopupWidget();
        require(popup != nullptr, "Ctrl+G opens group finder from home");
        auto *query = popup->findChild<QLineEdit *>();
        auto *list = popup->findChild<QListView *>();
        require(query && list && list->model()->rowCount()==24, "group picker lists all groups");
        query->setText("全球优选");
        QTest::qWait(90);
        require(list->model()->rowCount()==1, "search groups by Chinese name");
        require(popup->grab().save(output+"/groups.png"), "capture group picker");
        QTest::keyClick(query, Qt::Key_Return);
        QTest::qWait(230);
        require(!QApplication::activePopupWidget() && tabs->currentIndex()==1 && bar->currentIndex()==1 &&
                quick->model()->rowCount()==12, "enter chooses filtered group on both pages");
        click(button("nodes"));
        auto *scroll = tabs->tabBar()->findChild<QToolButton*>("ScrollRightButton");
        require(scroll && scroll->isVisible() && scroll->isEnabled(), "group scroll arrow visible");
        const int beforeScroll = tabs->tabBar()->tabRect(0).x();
        click(scroll);
        QTest::qWait(400);
        require(tabs->tabBar()->tabRect(0).x() < beforeScroll, "scroll group strip forward");
        QTest::mouseClick(scroll, Qt::RightButton);
        QTest::qWait(130);
        popup = QApplication::activePopupWidget();
        require(popup && popup->findChild<QLineEdit*>(), "right-click scroll arrow opens group picker");
        QTest::keyClick(popup->findChild<QLineEdit*>(), Qt::Key_Escape);
        QTest::qWait(150);
        require(!QApplication::activePopupWidget() && tabs->currentIndex()==1, "escape leaves group unchanged");
        shot("overflow");
        QDir::setCurrent(output);
        tmp.remove();
        std::_Exit(0);
    }
    auto choose=[&](int row){
        auto idx=quick->model()->index(row,ProfilesTableModel::ColName);
        require(idx.isValid() && quick->viewport()->rect().intersects(quick->visualRect(idx)),"row visible");
        click(quick->viewport(),quick->visualRect(idx).center());
        require(view->selectionModel()->isRowSelected(row) && name->text().contains(idx.data().toString()),"selected row reflected on both pages");
    };
    if (qEnvironmentVariableIsSet("SELECTED_TEST_MENU")) {
        {
            Configs_network::HttpGetOptions options;
            std::stop_source cancel;
            options.cancel = cancel.get_token();
            cancel.request_stop();
            const auto reply = Configs_network::NetworkRequestHelper::HttpGet("http://127.0.0.1:1", options);
            require(reply.error == QObject::tr("Canceled"), "canceled update does not start a download");
        }
        {
            s->compound_test_services = true;
            s->compound_test_service_ids = QStringList{"stale"};
            DialogCompoundTest compound(w);
            auto *box = compound.findChild<QDialogButtonBox *>();
            require(box && !box->button(QDialogButtonBox::Ok)->isEnabled(), "cached ids cannot start an unloaded check");
            compound.accept();
            require(compound.result() != QDialog::Accepted, "enter cannot bypass the service check");
        }
        {
            DialogEditProfile editor("wireguard", s->current_group, w);
            editor.show();
            QTest::qWait(180);
            editor.resize(editor.width(), 450);
            QTest::qWait(80);
            auto *box = editor.findChild<QDialogButtonBox *>("buttonBox");
            auto *area = editor.findChild<QScrollArea *>();
            require(box && area && !area->isAncestorOf(box), "edit actions are outside the scrolling form");
            for (auto id : {QDialogButtonBox::Ok, QDialogButtonBox::Cancel}) {
                auto *b = box->button(id);
                require(b && b->isVisible() && editor.rect().contains(b->mapTo(&editor, b->rect().center())),
                        "editor actions stay visible in short windows");
            }
            editor.reject();
        }
        auto *single=button("deskTestSelected");
        auto *group=button("deskTest");
        require(single && group && single->isVisible() && group->isVisible(),"both test scopes available");
        quick->clearSelection();
        require(!single->isEnabled() && group->isEnabled(),"no accidental group test on empty selection");
        choose(2);
        auto *speed=w->findChild<QAction*>("actionSpeedtest_Selected");
        auto *batch=w->findChild<QAction*>("actionSpeedtest_Group");
        require(single->isEnabled() && speed && batch && speed->isEnabled(),"single test ready");
        for (auto *b : {single,group}) {
            click(b);
            auto *menu=qobject_cast<QMenu*>(QApplication::activePopupWidget());
            require(menu && menu->actions().contains(b==single ? speed : batch)
                    && !menu->actions().contains(b==single ? batch : speed),"selected and group actions are separate");
            QTest::keyClick(menu,Qt::Key_Escape);
        }
        require(quick->selectionModel()->isRowSelected(2),"closing the test menu preserves selection");
        const auto row=quick->model()->index(4,ProfilesTableModel::ColName);
        QTest::mouseClick(quick->viewport(),Qt::LeftButton,Qt::ControlModifier,quick->visualRect(row).center());
        require(quick->selectionModel()->selectedRows(0).size()==2 && single->isEnabled(),"multi-selection available");
        require(CountryCodeToFlag("ZZ")=="ZZ" && CountryCodeToFlag("J").isEmpty()
                && CountryCodeToFlag("🇯🇵").isEmpty(),"invalid region input does not produce broken symbols");
        SetCountryFlagFontAvailable(false);
        require(CountryCodeToFlag(" jp ")=="JP" && CountryCodeToFlag("HK")=="HK","readable country fallback");
        Configs::Profile sample;
        require(sample.DisplaySpeed().isEmpty(), "no speed before a test");
        sample.dl_speed = sample.ul_speed = QStringLiteral("N/A");
        require(sample.DisplaySpeed() == QObject::tr("Speed test failed"), "failed test has no misleading arrows");
        sample.dl_speed = QStringLiteral("8 Mbps");
        sample.ul_speed.clear();
        require(sample.DisplaySpeed() == QStringLiteral("↓8 Mbps"), "download-only speed retained");
        QDir::setCurrent(output);
        tmp.remove();
        std::_Exit(0);
    }
    if (const auto action=qEnvironmentVariable("NODE_ACTION_TEST"); !action.isEmpty()) {
        auto *manager=engine->connection();
        const auto idAt=[quick](int row) {
            return quick->model()->index(row,0).data(ProfilesTableModel::ProfileIdRole).toInt();
        };
        const bool switching=action=="switch" || action=="details";
        if (switching) {
            manager->state()->setRunning(Configs::dataManager->profilesRepo->GetProfile(idAt(0)),false);
            w->refresh_status();
        }
        if (action=="sorted") {
            const int before=idAt(2);
            auto *header=quick->horizontalHeader();
            const int col=ProfilesTableModel::ColLatency;
            click(header->viewport(),QPoint(header->sectionViewportPosition(col)+20,header->height()/2));
            // Sorting runs on the group's worker and applies on the UI thread.
            require(QTest::qWaitFor([&] {
                return header->sortIndicatorSection()==col && idAt(2)!=before;
            }, 3000), "latency sort changes row order");
        }
        const int target=idAt(2);
        auto *table=quick;
        if (action=="details") {
            click(button("nodes"));
            table=view;
        }
        const auto index=table->model()->index(2,ProfilesTableModel::ColName);
        click(table->viewport(),table->visualRect(index).center());
        require(name->text().contains(index.data().toString()),"card shows selected profile");
        require(button("deskDisconnect")->isVisible()==switching,"separate disconnect while switching");
        shot("selected");
        // End before starting the external core. Assert the actual ID dispatched by the engine.
        QObject::connect(manager,&Engine::ConnectionManager::startDispatching,w,[&](quint64,int id) {
            require(id==target,"dispatch selected profile "+QString::number(target)+" via "+action);
            QDir::setCurrent(output);
            tmp.remove();
            std::_Exit(0);
        },Qt::DirectConnection);
        if (action=="double") QTest::mouseDClick(table->viewport(),Qt::LeftButton,{},table->visualRect(index).center());
        else if (action=="enter") QTest::keyClick(table,Qt::Key_Return);
        else click(button("deskPower"));
        QTest::qWait(400);
        require(false,"start dispatch not received");
    }
    if(qEnvironmentVariableIsSet("COLUMN_TEST")) {
        w->resize(820,640);
        QTest::qWait(265);
        for(auto *table : {quick,static_cast<QTableView*>(view)}) {
            if(table==view)click(button("nodes"));
            auto *header=table->horizontalHeader();
            const int col=table==quick ? ProfilesTableModel::ColName : ProfilesTableModel::ColAddress;
            const int original=header->sectionSize(col);
            const QPoint handle(header->sectionViewportPosition(col)+original-1,header->height()-7);
            QTest::mouseMove(header->viewport(),handle);
            QTest::mousePress(header->viewport(),Qt::LeftButton,{},handle);
            QTest::mouseMove(header->viewport(),handle+QPoint(60,0),30);
            QTest::mouseRelease(header->viewport(),Qt::LeftButton,{},handle+QPoint(60,0));
            QTest::qWait(370);
            require(header->sectionSize(col)>original+45,"dragging the divider changes column width");
            require(table->horizontalScrollBar()->maximum()>0,"overflow remains reachable");
            for(int n=0;n<header->count();++n) {
                if(header->isSectionHidden(n))continue;
                require(header->sectionSize(n)>=80 && header->sectionViewportPosition(n)==table->columnViewportPosition(n),
                        "readable header aligned with cells "+QString::number(n));
            }
            shot(table==quick ? "resized" : "detailed");
            table->horizontalScrollBar()->setValue(table->horizontalScrollBar()->maximum());
            shot(table==quick ? "end" : "details-end");
        }
        QDir::setCurrent(output);
        tmp.remove();
        std::_Exit(0);
    }
    if(qEnvironmentVariableIsSet("EMPTY_CASE")) {
        require(!quick->model()->rowCount() && !quick->isVisible(),"empty database");
        require(!button("deskPower")->isEnabled(),"connect disabled until a profile is available");
        shot("empty");
        bool opened=false;
        QTimer::singleShot(250,w,[&] {
            auto *dlg=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            require(dlg && dlg->isVisible(),"subscription dialog opens from empty state");
            opened=dlg->grab().save(output+"/add-subscription.png");
            dlg->reject();
        });
        click(button("deskFirstAction"));
        require(opened && bar->count()==1 && !quick->model()->rowCount(),"cancel leaves database empty");
    } else {
        require(quick->model()->rowCount()==7 && bar->count()==4,"7 visible rows / 4 groups");
        shot("home");
        hold(1500);
        choose(2);
        hold(1150);
        click(button("subs"));
        require(w->findChildren<QFrame*>("subTile").size()==4 && w->findChildren<QProgressBar*>("quota").size()==3,"3 subscriptions and a local group");
        shot("subscriptions");
        hold(1800);
        auto entries=w->findChildren<QPushButton*>("subView");
        click(entries.at(1));
        require(bar->currentIndex()==1 && tabs->currentIndex()==1 && quick->model()->rowCount()==12,"subscription to profiles");
        hold(800);
        choose(1);
        hold(1000);
        click(bar,bar->tabRect(0).center());
        require(tabs->currentIndex()==0 && quick->model()->rowCount()==7,"group tabs stay in sync");
        choose(1);
        hold(700);
        click(button("nodes"));
        require(view->isVisible() && view->selectionModel()->isRowSelected(1),"native profiles preserve selection");
        shot("profiles");
        hold(1350);
        click(button("home"));
        click(button("deskFilter"));
        auto *filter=qobject_cast<QLineEdit*>(QApplication::focusWidget());
        if(!filter)filter=view->horizontalHeader()->findChildren<QLineEdit*>().value(2);
        require(filter && filter->isVisible(),"name filter opens");
        fprintf(stderr,"Filter %s\n",qPrintable(filter->accessibleName()));
        filter->setText("日本");
        QTest::qWait(480);
        require(quick->model()->rowCount()==2,"name filter propagated to dashboard");
        shot("filter");
        hold(1150);
        filter->clear();QTest::qWait(450);
        require(quick->model()->rowCount()==7,"clear filter");
        click(button("pulse"));
        require(!view->isVisible() && stats->isVisible(),"monitor pane");
        if(stats->count()>3) click(stats->tabBar(),stats->tabBar()->tabRect(3).center());
        shot("monitor");
        hold(1200);
        click(button("home"));
        choose(0);
        hold(560);
        click(button("deskTheme"));
        require(s->theme=="QDarkStyle","dark theme stored");
        shot("dark");hold(1850);
        click(button("subs"));
        shot("subscriptions-dark");hold(1250);
        click(button("home"));
        click(button("deskTheme"));
        require(s->theme=="Fusion","light theme restored");
        hold(1100);
        record.stop();
        fprintf(stderr,"%d frames\n",frame);
        auto *about=w->findChild<QAction*>("actionAbout");
        require(about && about->isEnabled(),"About action");
        QTimer::singleShot(250,w,[&] {
            for (auto *dialog : w->findChildren<QDialog*>()){
                if(!dialog->isVisible() || !dialog->windowTitle().contains("OwnBox"))continue;
                bool hasAboutVersion = false;
                for (auto *label : dialog->findChildren<QLabel *>())
                    if (label->isVisible() && label->text() == version) hasAboutVersion = true;
                require(hasAboutVersion, "about version " + version);
                require(dialog->grab().save(output+"/about.png"),"OwnBox about dialog");
                dialog->reject();
                return;
            }
            require(false,"OwnBox about title");
        });
        about->trigger();QTest::qWait(430);
        for(int i=0;i<2;i++){
            click(button("pulse"));require(stats->isVisible() && stats->height()>350,"monitor full height");
            click(button("nodes"));require(view->isVisible() && view->height()>350,"profiles full height");
        }
        click(button("home"));
        w->resize(800,600);QTest::qWait(280);
        shot("compact");
        require(quick->isVisible() && !button("home")->icon().isNull(),"compact rail and table");
        w->resize(1200,800);QTest::qWait(220);
        require(!button("home")->text().isEmpty(),"navigation labels restored");
    }
    QDir::setCurrent(output);
    tmp.remove();
    std::_Exit(0);
}
