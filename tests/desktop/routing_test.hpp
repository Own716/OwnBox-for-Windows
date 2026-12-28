#pragma once
#include <QProxyStyle>
#include <QClipboard>
#include <QMessageBox>
#include <QRadioButton>
#include <QMenu>
#include <QDialogButtonBox>
#include <QListWidget>
#include <QStyleOptionButton>
#include <QElapsedTimer>
#include "include/database/RoutesRepo.h"

// Qt 6.8.2 QWindows11Style::drawPrimitive(PE_IndicatorRadioButton) reads styleObject
// unconditionally. Observe that input even on hosts that do not ship the Windows plugin.
struct RadioProbe final : QProxyStyle {
    mutable int draws=0, invalid=0;
    RadioProbe() : QProxyStyle("Fusion") {}
    void drawPrimitive(PrimitiveElement e,const QStyleOption *o,QPainter *p,const QWidget *w) const override {
        if (e==PE_IndicatorRadioButton) {
            ++draws;
            if (!o->styleObject || o->styleObject!=w) ++invalid;
        }
        QProxyStyle::drawPrimitive(e,o,p,w);
    }
};

static QDialog *openRouting(MainWindow *w) {
    auto *rail=w->findChild<QPushButton*>("route");
    require(rail && rail->isVisible(),"visible routing navigation");
    QElapsedTimer timer;
    timer.start();
    QTest::mouseClick(rail,Qt::LeftButton);
    QCoreApplication::processEvents();
    auto *popup=qobject_cast<QMenu*>(QApplication::activePopupWidget());
    auto *act=w->findChild<QAction*>("menu_routing_settings");
    require(popup && act && popup->actions().contains(act),"routing action in actual popup");
    popup->setActiveAction(act);
    QTest::keyClick(popup,Qt::Key_Return);
    QCoreApplication::processEvents();
    auto *dlg=w->findChild<QDialog*>("DialogManageRoutes");
    require(dlg && dlg->isVisible(),"open routing settings");
    fprintf(stderr,"routing_open_ms=%lld\n",static_cast<long long>(timer.elapsed()));
    return dlg;
}

static void closeRouting(MainWindow *w,QDialog *dlg,bool save) {
    if (save) {
        auto *box=dlg->findChild<QDialogButtonBox*>("buttonBox");
        require(box && box->button(QDialogButtonBox::Ok),"routing OK button");
        box->button(QDialogButtonBox::Ok)->click();
    } else dlg->close();
    QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
    require(!w->findChild<QDialog*>("DialogManageRoutes"),"release routing editor");
}

static void routingUiTest(MainWindow *w,const QString &output) {
    const int repeat=qBound(2,qEnvironmentVariableIntValue("ROUTE_REPEAT"),200);
    for(int n=0;n<repeat;++n){
        auto *dlg=openRouting(w);
        auto *list=dlg->findChild<QListWidget*>("route_profiles");
        auto *pages=dlg->findChild<QTabWidget*>("tabWidget");
        require(list && list->count()>0 && pages && pages->count()>1,"nonempty routes and tabs");
        require(list->currentItem() && list->currentItem()->checkState()==Qt::Checked,
                "active route is immediately editable");
        QTest::qWait(45);
        if(n==0)require(dlg->grab().save(output+"/routing.png"),"actual routing dialog screenshot");
        auto *probe=new RadioProbe();
        probe->setParent(dlg);
        for (auto *radio:list->viewport()->findChildren<QRadioButton*>()) radio->setStyle(probe);
        list->viewport()->repaint();
        const auto pixmap=list->grab();
        fprintf(stderr,"radio_draws=%d null_or_mismatched=%d\n",probe->draws,probe->invalid);
        require(!pixmap.isNull() && probe->draws>0 && probe->invalid==0,"non-null Windows 11 radio style object");
        for(int t=1;t<pages->count();++t) {
            pages->setCurrentIndex(t);
            QTest::qWait(10);
            if(n==0 && t==1) require(dlg->grab().save(output+"/dns.png"),"DNS tab screenshot");
        }
        pages->setCurrentIndex(0);
        closeRouting(w,dlg,n%2==1);
    }
}

#include "include/ui/setting/route/RouteQuickLists.h"

static void exerciseRoutes(MainWindow *w,const QString &output) {
    using MobileTest::pause;
    using namespace Configs;
    auto &repo=*dataManager->routesRepo;
    const auto ids=repo.GetAllRouteProfileIds();
    auto *dlg=openRouting(w);
    pause(1200);
    auto *list=dlg->findChild<QListWidget*>("route_profiles");
    require(list && list->count()==ids.size(),"route rows match persisted profiles");
    auto click=[&](const char *name) {
        auto *b=dlg->findChild<QPushButton*>(name);
        require(b && b->isEnabled(),QString("enabled route control ")+name);
        QTest::mouseClick(b,Qt::LeftButton);
        pause();
    };
    auto *active=list->currentItem();
    require(active && active->checkState()==Qt::Checked,"initial route selection");
    const int activeIndex=list->currentRow();
    click("clone_route");
    require(list->count()==ids.size()+1 && list->currentRow()==ids.size() &&
            list->item(activeIndex)->checkState()==Qt::Checked && list->currentItem()->checkState()==Qt::Unchecked,
            "clone opens on the copy without changing routing");
    click("delete_route");
    require(list->count()==ids.size() && list->currentRow()==activeIndex,
            "removing the copy restores the active selection");
    click("export_route");
    const auto link = QApplication::clipboard()->text();
    require(link.startsWith("ownbox://route/"), "route export uses OwnBox format");
    for (const auto &scheme : {QStringLiteral("ownbox"), QStringLiteral("throne")}) {
        QApplication::clipboard()->setText(scheme + link.mid(link.indexOf(':')));
        QTimer::singleShot(100, dlg, [] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            require(box && box->button(QMessageBox::Yes), "confirm route import");
            QTest::mouseClick(box->button(QMessageBox::Yes), Qt::LeftButton);
        });
        click("import_route");
        require(list->count() == ids.size() + 1 && list->currentRow() == ids.size(),
                scheme + " link imports the selected route");
        click("delete_route");
        require(list->count() == ids.size(), "discard temporary imported route");
    }
    QTimer::singleShot(MobileTest::filming()?550:80,dlg,[]{
        auto *menu=qobject_cast<QMenu*>(QApplication::activePopupWidget());
        require(menu && !menu->actions().isEmpty(),"new route menu");
        menu->setActiveAction(menu->actions().first());
        QTest::keyClick(menu,Qt::Key_Return);
    });
    click("new_route");
    int rid=-1;
    for (int step=0;step<3;++step) {
        if(step) {
            list->setCurrentRow(list->count()-1);
            click("edit_route");
        }
        auto *editor=qobject_cast<QDialog*>(QApplication::activeModalWidget());
        require(editor && editor!=dlg,"structured routing editor opened");
        auto *name=editor->findChild<QLineEdit*>("nameEdit");
        auto *tabs=editor->findChild<QTabWidget*>("tabWidget");
        require(name && tabs,"profile fields available");
        tabs->setCurrentIndex(0);
        name->setText(step?QStringLiteral("日常分流 · 已编辑"):QStringLiteral("日常分流"));
        pause(400);
        QuickListEditor *quick=nullptr;
        for (auto *e:editor->findChildren<QuickListEditor*>()) if(e->isVisible()) {quick=e;break;}
        require(quick!=nullptr,"visible quick list");
        auto *input=quick->findChild<QLineEdit*>();
        auto *view=quick->findChild<QListView*>();
        require(input && view && view->model(),"quick list input and model");
        if(step) {
            require(view->model()->rowCount()==1,"saved rule reopened");
            auto index=view->model()->index(0,0);
            auto point=view->visualRect(index).center();
            if (step==1) {
                QTest::mouseDClick(view->viewport(),Qt::LeftButton,{},point);
                pause(600);
                require(input->text().contains("example.org"),"double click loads old rule");
            } else {
                QTest::mouseClick(view->viewport(),Qt::LeftButton,{},point);
                QTest::keyClick(view,Qt::Key_Delete);
                pause(750);
                require(view->model()->rowCount()==0,"delete quick list entry");
            }
        }
        if (step<2) {
            input->setFocus();
            input->setText(step?"news.example.net":"example.org");
            QTest::keyClick(input,Qt::Key_Return);
            pause(600);
            require(view->model()->rowCount()==1,step?"edited rule visible":"new rule visible");
            require(editor->grab().save(output+(step?"/route-edited.png":"/route-created.png")),"capture actual rule editor");
            tabs->setCurrentIndex(1);
            pause(900);
            if (step==1) require(editor->grab().save(output+"/route-details.png"),"capture full rules tab");
        }
        auto *save=editor->findChild<QDialogButtonBox*>("buttonBox")->button(QDialogButtonBox::Save);
        require(save && save->isEnabled(),"validation permits saving");
        QTest::mouseClick(save,Qt::LeftButton);
        pause(500);
        require(list->count()==ids.size()+1,"route count after editor save");
        const auto fresh=repo.GetAllRouteProfileIds();
        require(list->currentRow()==list->count()-1,"focus remains on the saved route");
        if (step < 2) require(list->item(activeIndex)->checkState()==Qt::Checked,
                              "saving a route does not switch the active one");
        require(fresh.size()==ids.size()+1,"route saved immediately to SQLite");
        rid=fresh.last();
        auto item=repo.GetRouteProfile(rid);
        require(item && (step?item->name.contains("已编辑"):item->name=="日常分流"),"profile name roundtrip");
        QStringList domains;
        for (auto &r:item->Rules) domains<<r->domain<<r->domain_suffix;
        require(step==0 ? domains.contains("example.org") :
                step==1 ? domains.contains("news.example.net") && !domains.contains("example.org") : domains.isEmpty(),
                "persisted domain list after step "+QString::number(step));
        if(step==1) {
            list->setCurrentRow(list->count()-1);
            QTest::keyClick(list,Qt::Key_Space);
            pause(700);
            require(list->currentItem()->checkState()==Qt::Checked && list->item(0)->checkState()==Qt::Unchecked,"exclusive route selection");
            require(dlg->grab().save(output+"/route-selected.png"),"capture route switch");
            closeRouting(w,dlg,true);
            require(dataManager->settingsRepo->current_route_id==rid,"active route saved");
            dlg=openRouting(w);
            list=dlg->findChild<QListWidget*>("route_profiles");
            require(list->item(list->count()-1)->checkState()==Qt::Checked,"new route active after reopen");
            pause(650);
        }
    }
    list->setCurrentRow(list->count()-1);
    click("delete_route");
    closeRouting(w,dlg,false);
    require(repo.GetAllRouteProfileIds().contains(rid),"cancel preserves pending route deletion");
    dlg=openRouting(w);
    list=dlg->findChild<QListWidget*>("route_profiles");
    list->setCurrentRow(list->count()-1);
    click("delete_route");
    closeRouting(w,dlg,true);
    require(repo.GetAllRouteProfileIds()==ids && dataManager->settingsRepo->current_route_id==ids.first(),
            "active profile deletion restores original route");
    pause(800);
}
