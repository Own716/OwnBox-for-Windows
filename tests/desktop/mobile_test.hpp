#pragma once
#include "include/database/MobileBackup.h"
#include "include/database/RoutesRepo.h"
#include "include/configs/sub/GroupUpdater.hpp"
#include <QFileDialog>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPointer>
#include <QJsonDocument>
#include <QElapsedTimer>
#include <QUrl>
#include <atomic>

namespace MobileTest {
inline bool filming() { return qEnvironmentVariableIsSet("FILM"); }
inline void pause(int ms = 750) { QTest::qWait(filming() ? ms : 90); }

// Offscreen Qt gives each dialog its own window. Capture their actual rendered
// pixels in stacking order, on the same canvas as the desktop client.
class Capture {
    int frame = 0;
    QTimer timer;
public:
    Capture(MainWindow *w, QString dir) {
        if (!filming()) return;
        QDir().mkpath(dir + "/frames");
        QObject::connect(&timer, &QTimer::timeout, [this,w,dir] {
            auto canvas = w->grab();
            auto *modal = QApplication::activeModalWidget();
            auto *popup = QApplication::activePopupWidget();
            if (!modal) modal = qobject_cast<QDialog *>(QApplication::activeWindow());
            if (!modal) modal = w->findChild<QDialog*>("DialogManageRoutes");
            QPainter paint(&canvas);
            for (auto *widget : {modal,popup}) {
                if (!widget || !widget->isVisible() || widget==w) continue;
                auto pixels = widget->grab();
                if (pixels.width()>canvas.width() || pixels.height()>canvas.height())
                    pixels = pixels.scaled(canvas.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
                auto pt = (widget==popup) ? w->mapFromGlobal(widget->mapToGlobal(QPoint()))
                                         : QPoint((canvas.width()-pixels.width())/2,(canvas.height()-pixels.height())/2);
                pt.setX(qBound(0,pt.x(),canvas.width()-pixels.width()));
                pt.setY(qBound(0,pt.y(),canvas.height()-pixels.height()));
                paint.drawPixmap(pt,pixels);
            }
            paint.end();
            if (!canvas.save(dir+QString("/frames/%1.jpg").arg(++frame,5,10,QChar('0')),"jpg",96)) std::_Exit(3);
        });
        timer.start(100);
    }
    ~Capture() { timer.stop(); fprintf(stderr,"frames=%d\n",frame); }
};

static QByteArray bytes(const QString &path) {
    QFile f(path);
    require(f.open(QIODevice::ReadOnly),"open fixture " + QFileInfo(path).fileName());
    return f.readAll();
}

static void openImport(MainWindow *w, const QString &path, const QString &output, bool accept) {
    auto *add = w->findChild<QPushButton*>("deskAdd");
    require(add && add->isVisible(),"import navigation visible");
    QTest::mouseClick(add,Qt::LeftButton);
    pause(1000);
    auto *m = qobject_cast<QMenu*>(QApplication::activePopupWidget());
    auto *a = w->findChild<QAction*>("importOwnBoxAndroid");
    require(a && m && m->actions().contains(a),"mobile entry in desktop import popup");
    m->setActiveAction(a);
    pause(850);
    require(m->grab().save(output+"/import-menu.png"),"capture import menu");
    int stage = 0;
    QPointer<QDialog> selected;
    QTimer timer;
    timer.setInterval(55);
    QObject::connect(&timer,&QTimer::timeout,[&] {
        auto *d = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!d || d==selected) return;
        if (auto *f = qobject_cast<QFileDialog *>(d)) {
            selected = f;
            f->setDirectory(QFileInfo(path).absolutePath());
            QTimer::singleShot(140,f,[f,path] {
                auto *input=f->findChild<QLineEdit*>("fileNameEdit");
                require(input!=nullptr,"file picker edit field");
                input->setText(QFileInfo(path).fileName());
                fprintf(stderr,"picker: %s\n",qPrintable(f->selectedFiles().join(",")));
            });
            QTimer::singleShot(filming()?900:320,f,[d]{d->accept();});
            ++stage;
        } else if (d->objectName()=="mobilePreview") {
            selected = d;
            auto *view=d->findChild<QPlainTextEdit*>("mobileDetails");
            require(view && view->toPlainText().contains("1.1.1.1") && view->toPlainText().contains("随身线路")
                    && !view->toPlainText().contains("127.0.0.1:") && !view->toPlainText().contains("/subscription"),
                    "preview lists DNS and groups, hides subscription URLs");
            auto *button=d->findChild<QPushButton*>(accept?"mobileConfirm":"mobileCancel");
            require(button && button->isVisible(),"preview action visible");
            QTimer::singleShot(filming()?2100:120,d,[&,d,button] {
                require(d->grab().save(output+"/preview.png"),"capture import preview");
                button->click();
            });
            ++stage;
        } else if (auto *msg = qobject_cast<QMessageBox*>(d)) {
            selected = d;
            require(accept && msg->icon()==QMessageBox::Information,"valid backup confirmed: "+msg->text());
            ++stage;
            QTimer::singleShot(filming()?1250:100,d,[d] {d->accept();});
        }
    });
    QTimer::singleShot(12000,&timer,[&,w] {
        if(auto *a=QApplication::activeModalWidget()) {
            a->grab().save(output+"/timeout.png");
            fprintf(stderr,"unexpected modal %s %s\n",a->metaObject()->className(),qPrintable(a->windowTitle()));
        } else w->grab().save(output+"/timeout.png");
        require(false, "import did not finish");
    });
    timer.start();
    QTest::keyClick(m,Qt::Key_Return);
    timer.stop();
    require(stage==(accept?3:2),accept?"actual UI append completed":"actual UI cancel completed");
    pause();
}

static void run(MainWindow *w,const QString &output) {
    using namespace Configs;
    const QString dir=qEnvironmentVariable("MOBILE_FIXTURES");
    const auto json=bytes(dir+"/OwnBox_backup.json");
    const auto zip=bytes(dir+"/OwnBox_backup.zip");
    auto &db=dataManager->getDatabase();
    auto &groups=*dataManager->groupsRepo;
    auto &profiles=*dataManager->profilesRepo;
    auto &routes=*dataManager->routesRepo;
    if(qEnvironmentVariableIsSet("SCALE_TEST")) {
        MobileBackup large(true);
        auto input=bytes(dir+"/large.json");
        QElapsedTimer bench;
        bench.start();
        require(large.read(input),"preview 1000 profiles");
        const auto parseMs=bench.restart();
        require(large.commit(),"persist 1000 profiles");
        const auto writeMs=bench.restart();
        require(!large.commit() && !large.read(input),"same plan cannot be replayed");
        auto group=groups.GetGroup(groups.GetGroupsTabOrder().last());
        require(group && group->Profiles().size()==1000 && profiles.GetProfile(group->Profiles().last())->name=="Loopback-1000",
                "1000 persisted profiles with expected order and names");
        fprintf(stderr,"profiles=1000 parse_ms=%lld commit_ms=%lld bytes=%lld\n",
                (long long)parseMs,(long long)writeMs,(long long)input.size());
        return;
    }
    auto snapshot=[&] {
        auto s=db.queryThrow("SELECT group_last_id,profile_last_id,route_profile_last_id,"
              "(SELECT count(*) FROM groups),(SELECT count(*) FROM groups_order),(SELECT count(*) FROM profiles),"
              "(SELECT count(*) FROM route_profiles),(SELECT count(*) FROM route_rules) FROM entity_ids");
        require(s && s->executeStep(),"read persisted entity counts and ID sequence");
        QList<int> v;
        for(int i=0;i<8;++i)v<<s->getColumn(i).getInt();
        return v;
    };
    const auto before=snapshot();
    const auto global=RouteDns::Global();
    const auto active=dataManager->settingsRepo->current_route_id;
    const auto order=groups.GetGroupsTabOrder();
    const auto original=groups.GetGroup(order.first());
    const auto origProfiles=original->Profiles();
    const auto origName=original->name;
    const auto origUrl=original->url;
    MobileBackup first(true), second(true);
    QElapsedTimer clock;
    clock.start();
    require(first.read(json),"Android-compatible Kryo/Parcel JSON");
    fprintf(stderr,"parse_json_us=%lld\n%s\n%s\n",static_cast<long long>(clock.nsecsElapsed()/1000),qPrintable(first.summary()),qPrintable(first.details()));
    require(second.read(zip) && second.summary()==first.summary() && second.details()==first.details(),"Java deflate with data descriptor matches JSON");
    require(first.summary()=="2 个分组    9 个节点    1 个订阅    5 条规则","9 node variants, subscription, 4 rules and bypass LAN");
    auto root=QJsonDocument::fromJson(json).object();
    const auto encode=[](const QJsonObject &obj){return QJsonDocument(obj).toJson(QJsonDocument::Compact);};
    {
        auto legacy=root;
        legacy.insert("proxies",legacy.take("profiles"));
        MobileBackup old(true), conflict(true);
        require(old.read(encode(legacy)) && old.summary()==first.summary() && old.details()==first.details(),
                "legacy mobile node key has the same preview");
        legacy.insert("profiles",QJsonArray{});
        require(!conflict.read(encode(legacy)) && !conflict.commit() && snapshot()==before,
                "ambiguous mobile node arrays rejected without changes");
        auto upper=zip;
        upper.replace(".json",".JSON");
        MobileBackup capitalized(true);
        require(capitalized.read(upper) && capitalized.summary()==first.summary(),"case-insensitive JSON entry in ZIP");
    }
    {
        auto badZip=zip;
        badZip[badZip.size()/2]^=1;
        auto invalid=root;
        auto nodes=invalid["profiles"].toArray();
        nodes<<nodes.first().toString();
        invalid["profiles"]=nodes;
        const QByteArrayList badInputs{badZip,zip.left(zip.size()-1),json.left(json.size()/2),encode(invalid),
             R"({"version":1,"groups":[],"profiles":["/////"]})",R"({"version":2})",R"({"version":1,"settings":[false]})",
             R"({"version":1,"rules":[]})",R"({"version":1,"profiles":[]})",QByteArray(MobileBackup::MaxBytes+1,' ')};
        for (const auto &data:badInputs) {
            MobileBackup reject(true);
            require(!reject.read(data) && !reject.error().isEmpty() && !reject.commit(),"reject malformed, duplicate, unsupported or oversized file");
        }
        auto advanced=QJsonObject{{"version",1},{"rules",QJsonArray{
            QJsonObject{{"name","Local IP"},{"enabled",true},{"outbound",-1},{"ip","geoip:private,10.0.0.0/8"},
                        {"port","443,8000:8080"},{"source","192.168.0.0/16"},{"sourcePort","1234"},{"network","tcp"}},
            QJsonObject{{"name","Proxy domain"},{"enabled",true},{"outbound",0},
                        {"config",R"({"action":"route","domain_suffix":["test.invalid"],"invert":true})"}},
            QJsonObject{{"name","Rule set"},{"enabled",true},{"outbound",0},{"domains","geosite:cn"}}}}};
        MobileBackup extended(true);
        require(extended.read(encode(advanced)) && !extended.hasWarnings() && extended.summary().contains("3 条规则"),
                "private IP, CIDR, port ranges, source, network, structured domain condition, invert, geosite");
        MobileBackup dns(true), rules(true), onlyGroups(true);
        require(dns.read(encode({{"version",1},{"settings",root["settings"]}})) && dns.details().contains("1.1.1.1"),"settings-only backup");
        require(onlyGroups.read(encode({{"version",1},{"profiles",root["profiles"]},{"groups",root["groups"]}})),"groups-only backup");
        require(rules.read(encode({{"version",1},{"rules",root["rules"]}})) && rules.details().contains("目标节点"),"rules-only backup skips missing target");
        nodes=root["profiles"].toArray();
        nodes.append(QString::fromLatin1(bytes(dir+"/unsupported.txt").trimmed().mid(1).chopped(1)));
        auto extras=root["rules"].toArray();
        auto perApp=extras.first().toObject();
        perApp["packages"]=QJsonArray{"example.android"};
        extras.append(perApp);
        invalid["profiles"]=nodes;
        invalid["rules"]=extras;
        MobileBackup partial(true);
        require(partial.read(encode(invalid)) && partial.details().contains("安卓应用名单") &&
                  partial.details().contains("类型 900") && partial.details().contains("手动启用"),"unsupported node and per-app rule reported; incomplete route inactive");
    }
    require(snapshot()==before,"all previews are read-only");
    db.execThrow("CREATE TEMP TRIGGER mobile_rollback BEFORE INSERT ON route_rules BEGIN SELECT RAISE(ABORT,'fixture'); END");
    require(!first.commit() && !first.commit(),"injected failure while saving last section aborts once");
    db.execThrow("DROP TRIGGER mobile_rollback");
    require(snapshot()==before && groups.GetGroupsTabOrder()==order,"full rollback including group order, rules and ID sequences");
    if (!filming()) {
        openImport(w,dir+"/OwnBox_backup.json",output,false);
        require(snapshot()==before,"cancel writes nothing");
    }
    pause();
    openImport(w,dir+ (qEnvironmentVariableIsSet("JSON_CASE")?"/OwnBox_backup.json":"/OwnBox_backup.zip"),output,true);
    const auto now=snapshot();
    require(now[3]==before[3]+2 && now[4]==before[4]+2 && now[5]==before[5]+9 && now[6]==before[6]+1 && now[7]==before[7]+5,
            "database contains only appended data");
    const auto tabs=groups.GetGroupsTabOrder();
    require(tabs.mid(0,order.size())==order && tabs.size()==order.size()+2,"original group order unchanged");
    auto g=groups.GetGroup(tabs.at(order.size())), sub=groups.GetGroup(tabs.last());
    require(g && sub && g->name=="随身线路" && sub->name=="手机订阅" && sub->url.endsWith("/subscription") &&
            sub->skip_auto_update && sub->sub_options.remove_duplicates && sub->sub_options.user_agent=="OwnBox-fixture","subscription URL, options and group order roundtrip");
    auto rp=routes.GetRouteProfile(g->route_id);
    require(rp && rp->Rules.size()==5 && rp->dns && rp->customDns && rp->dns->remote_dns=="https://1.1.1.1/dns-query" &&
            rp->dns->direct_dns=="223.5.5.5" && rp->dns->fake_dns && rp->dns->remote_dns_disable_ipv6 && rp->dns->enable_dns_routing,
            "scoped DNS, FakeIP, IPv6 flags, rules attached");
    require(rp->Rules[0]->outboundID==directID && rp->Rules[1]->outboundID==blockID && rp->Rules[2]->outboundID==proxyID &&
            rp->Rules[3]->disabled && rp->Rules[3]->outboundID==g->Profiles().first() && rp->Rules[3]->outboundID==before[1]+1 &&
            rp->Rules[4]->ip_is_private,"correct rule order, policy, disabled state, rewritten node reference and LAN");
    require(active==dataManager->settingsRepo->current_route_id && global==RouteDns::Global(),"global DNS and current route unchanged");
    auto current=groups.GetGroup(order.first());
    require(current->name==origName && current->url==origUrl && current->Profiles()==origProfiles,"original group and node IDs unchanged");
    MobileBackup repeat(!qEnvironmentVariableIsSet("EN_CASE"));
    require(repeat.read(json) && repeat.details().contains("手机订阅 (2)") && repeat.details().contains(rp->name+" (2)"),"duplicate names disambiguated");
    QJsonArray outbounds;
    for (auto gid : {g->id,sub->id}) for (auto id:groups.GetGroup(gid)->Profiles()) {
        auto p=profiles.GetProfile(id);
        require(p && p->gid==gid && p->outbound && !p->outbound->invalid,"reload profile "+QString::number(id));
        auto o=p->outbound->ExportToJson();
        if (o["type"]=="anytls") require(p->outbound->name.contains("𠮷"),"supplementary characters preserved");
        outbounds<<o;
    }
    QFile out(output+"/test-nodes.json");
    require(out.open(QIODevice::WriteOnly) && out.write(QJsonDocument(outbounds).toJson())>0,"persist local test nodes for core integration");
    out.close();
    auto *bar=w->findChild<QTabBar*>("deskGroups");
    if(!bar) for(auto *b:w->findChildren<QTabBar*>())if(b->isVisible() && b->count()==tabs.size())bar=b;
    require(bar && bar->count()==tabs.size(),"desktop shows imported groups");
    bar->setCurrentIndex(int(order.size()));
    pause(1600);
    require(w->grab().save(output+"/imported.png"),"capture actual imported nodes");
    if (qEnvironmentVariableIsSet("UPDATE_TEST")) {
        std::atomic_bool done=false;
        Subscription::UpdateOutcome result;
        Subscription::updater()->RefreshWithOutcome(sub->id,Subscription::GroupUpdater::Surface::Log,
            [&](const auto &outcome){result=outcome; done.store(true);});
        require(QTest::qWaitFor([&]{return done.load();},15000),"subscription request returned");
        fprintf(stderr,"refresh added=%d updated=%d removed=%d error=%s\n",result.added,result.updated,result.removed,qPrintable(result.error));
        auto entries=groups.GetGroup(sub->id)->Profiles();
        require(result.ok() && entries.size()==2 && profiles.GetProfile(entries.first())->outbound->name.contains("Loopback"),"refresh imported subscription from loopback HTTP feed");
        bar->setCurrentIndex(int(order.size()+1));
        pause(1300);
        require(w->grab().save(output+"/updated.png"),"capture refreshed subscription");
    }
}
} // namespace MobileTest
