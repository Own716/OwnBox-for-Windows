#include "include/ui/setting/DesktopColors.h"
#include "include/ui/mainWindow/DesktopShell.h"
#include "include/ui/mainwindow.h"
#include "include/ui/app/GuiStartup.h"
#include "include/ui/setting/ThemeManager.hpp"
#include "include/ui/widget/DataView.hpp"
#include "include/ui/widget/StartStopButton.hpp"
#include "include/database/GroupsRepo.h"
#include "include/database/ProfilesRepo.h"
#include "include/engine/EngineEvents.h"
#include "include/engine/EditLocks.h"
#include "include/engine/services/SettingsService.h"
#include "include/engine/tests/TestRunner.h"
#include "include/global/LocalNetwork.hpp"
#include "include/ui/utils/GuiUtils.hpp"
#include "include/ui/utils/ProfilesTableFilterHeader.h"
#include "include/configs/sub/GroupUpdater.hpp"
#include "include/configs/sub/SubscriptionParser.hpp"
#include "NkrVersion.h"
#include "include/database/MobileBackup.h"
#include <algorithm>

#include <QClipboard>
#include <QComboBox>
#include <QDialog>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QProgressDialog>
#include <QRegularExpression>
#include <QShortcut>
#include <QThread>
#include <QUrl>
#include <QWheelEvent>

#include <QAbstractButton>
#include <QApplication>
#include <QButtonGroup>
#include <QDateTime>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPainterPath>
#include <QPointer>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QStylePainter>
#include <QStyleOptionButton>
#include <QTabBar>
#include <QTableView>
#include <QTimer>
#include <QVBoxLayout>

namespace {
using Model = ProfilesTableModel;
QString text(const char *en, const char *zh) {
    return QString::fromUtf8(GuiStartup::TranslationLocale().startsWith("zh") ? zh : en);
}

QLabel *label(const QString &value, const char *role) {
    auto *l = new QLabel(value);
    l->setTextFormat(Qt::PlainText);
    l->setProperty("ink", role);
    return l;
}

// Native Windows focus rectangles outlive mouse clicks and menu popups.
// Preserve normal focus/keyboard activation and draw a keyboard-only ring.
class DesktopButton final : public QPushButton {
public:
    using QPushButton::QPushButton;
protected:
    void paintEvent(QPaintEvent *) override {
        QStyleOptionButton opt;
        initStyleOption(&opt);
        const bool keyboard = hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange);
        opt.state &= ~QStyle::State_HasFocus;
        QStylePainter painter(this);
        painter.drawControl(QStyle::CE_PushButton, opt);
        if (!keyboard) return;
        painter.setRenderHint(QPainter::Antialiasing);
        const QColor color = property("kind") == "primary" ? QColor(Qt::white) : QColor("#4785fc");
        painter.setPen(QPen(color, 1.5));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(rect().adjusted(3,3,-3,-3), 7, 7);
    }
};

QPushButton *button(const QString &caption, const char *name, const char *kind, const char *glyph = "") {
    auto *b = new DesktopButton(caption);
    b->setObjectName(name);
    b->setProperty("kind",kind);
    b->setProperty("glyph",glyph);
    b->setAutoDefault(false);
    b->setCursor(Qt::PointingHandCursor);
    b->setIconSize(QSize(18,18));
    return b;
}

QFrame *card(const char *name) {
    auto *f = new QFrame;
    f->setObjectName(name);
    f->setProperty("tile", true);
    return f;
}

// Draw small monochrome controls at the device's pixel ratio.
QIcon symbol(const QString &name, QColor color, QColor on) {
    auto draw = [&](QColor c) {
        QPixmap pix(72,72);
        pix.fill(Qt::transparent);
        QPainter p(&pix);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(3,3);
        p.setPen(QPen(c,1.85,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
        auto line=[&](std::initializer_list<QPointF> pts) { p.drawPolyline(pts.begin(),int(pts.size())); };
        auto circle=[&](int x,int y,int r) { p.drawEllipse(QPoint(x,y),r,r); };
        if (name=="home") {
            for (int x : {3,14}) for (int y : {3,14}) p.drawRoundedRect(QRectF(x,y,7,7),1.8,1.8);
        } else if (name=="nodes") {
            for(int y : {3,14}) { p.drawRoundedRect(QRectF(2.5,y,19,7),2,2); line({{6.5,y+3.5},{7.3,y+3.5}}); }
        } else if (name=="subs") {
            line({{2,7},{12,2},{22,7},{12,12},{2,7}});
            for (int y : {12,17}) line({{2,qreal(y)},{12,y+5.},{22,qreal(y)}});
        } else if (name=="pulse") {
            line({{2,12},{7,12},{10,3},{14,21},{17,12},{22,12}});
        } else if (name=="route") {
            circle(5,5,2.6); circle(19,19,2.6);
            QPainterPath path; path.moveTo(7.5,5);path.lineTo(16,5);
            path.cubicTo(21,5,21,12,16,12);path.lineTo(8,12);path.cubicTo(3,12,3,19,8,19);path.lineTo(16.5,19);p.drawPath(path);
        } else if (name=="tools") {
            QPainterPath path;path.moveTo(21,7);path.lineTo(16,10);path.lineTo(13.8,7.4);path.lineTo(17,2.9);
            path.cubicTo(12.5,2,9,4,9.9,10.7);path.lineTo(3,17.6);path.cubicTo(.8,20.9,4.4,23.3,6.5,21);
            path.lineTo(13.5,14);path.cubicTo(18,15,22,12,21,7);p.drawPath(path);
        } else if (name=="settings") {
            for(int x : {5,12,19}) { const int y=x==12?15:9; p.drawLine(x,3,x,y-2); p.drawLine(x,y+2,x,21); circle(x,y,2); }
        } else if (name=="more") {
            p.setBrush(c);for(int x : {5,12,19}) circle(x,12,1);
        } else if (name=="moon") {
            QPainterPath path;path.moveTo(10,2.6);path.cubicTo(6,11,13,18,21.5,14.1);
            path.cubicTo(20,23.3,6,24.7,3,14);path.cubicTo(1.5,9,5,3.6,10,2.6);p.drawPath(path);
        } else if (name=="sun") {
            circle(12,12,4);p.translate(12,12); for(int k=0;k<8;++k){p.drawLine(0,8,0,10);p.rotate(45);}
        } else if (name=="add") {
            line({{4,12},{20,12}});line({{12,4},{12,20}});
        } else if (name=="sync") {
            p.drawArc(QRectF(3,3,18,18),25*16,134*16);p.drawArc(QRectF(3,3,18,18),205*16,134*16);
            line({{20.5,3},{20.5,8.5},{15,8.5}});line({{3.5,21},{3.5,15.5},{9,15.5}});
        } else if (name=="power") {
            p.drawArc(QRectF(3.5,4,17,17),126*16,288*16);line({{12,2.2},{12,11}});
        } else if(name=="filter") {
            line({{2,4},{22,4},{14,13},{14,19},{10,21},{10,13},{2,4}});
        } else if(name=="speed") {
            p.drawArc(QRectF(2,4,20,20),-25*16,230*16); line({{3,18},{21,18}});line({{12,14},{17,9}});
        } else if(name=="folder") {
            line({{2,6},{4,4},{10,4},{12,7},{20,7},{22,9},{22,18},{20,20},{4,20},{2,18},{2,6}});
        } else if(name=="arrow") {
            line({{5,12},{19,12}});line({{13,6},{19,12},{13,18}});
        }
        p.end(); pix.setDevicePixelRatio(3);
        return pix;
    };
    QIcon icon;
    icon.addPixmap(draw(color),QIcon::Normal,QIcon::Off);
    icon.addPixmap(draw(on),QIcon::Normal,QIcon::On);
    return icon;
}

class ModeToggle final : public QPushButton {
public:
    explicit ModeToggle(QCheckBox *source) : original(source) {
        setText(source->text());
        setAccessibleName(text());
        setCheckable(true);
        setCursor(Qt::PointingHandCursor);
        setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
        connect(original,&QAbstractButton::toggled,this,&QAbstractButton::setChecked);
        connect(this,&QAbstractButton::clicked,this,[this] {
            original->click();
            setChecked(original->isChecked());
        });
    }
    QSize sizeHint() const override { return {fontMetrics().horizontalAdvance(text())+62,38}; }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        auto dark=property("night").toBool();
        p.setPen(dark ? QColor("#e3eafa") : QColor("#28374d"));
        p.drawText(rect().adjusted(0,0,-50,0),Qt::AlignLeft|Qt::AlignVCenter,text());
        const QRectF track(width()-40,(height()-22)*0.5,40,22);
        p.setPen(Qt::NoPen);
        p.setBrush(isChecked() ? QColor("#3877f5") : QColor(dark ? "#485571" : "#c6cede"));
        p.drawRoundedRect(track,11,11);
        p.setBrush(Qt::white);
        p.drawEllipse(track.center()+QPointF(isChecked()?9:-9,0),8,8);
        if (hasFocus() && window()->testAttribute(Qt::WA_KeyboardFocusChange)) {
            p.setPen(QPen(QColor("#4785fc"),1.5));p.setBrush(Qt::NoBrush);
            p.drawLine(0,height()-1,width(),height()-1);
        }
    }
private:
    QCheckBox *original;
};

// Painted at the actual card size. The landscape stays behind the controls.
class Panorama final : public QWidget {
    void paintEvent(QPaintEvent *) override {
        const bool night=property("night").toBool();
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(),QColor(night?"#101724":"#f4f7fc"));
        QPainterPath mask;
        mask.addRoundedRect(QRectF(rect()),18,18);
        p.setClipPath(mask);
        const auto shade=[night](const char *day,const char *dusk){return QColor(night?dusk:day);};
        const QColor base=shade("#eef5ff","#192a49");
        p.fillRect(rect(),base);
        const qreal h=height();
        const qreal w=qMin(width()*0.86,h*2.72);
        p.translate(width()-w,0);
        p.scale(w/540,h/220);
        QLinearGradient sky(0,0,0,206);
        sky.setColorAt(0,shade("#94c6f8","#132854"));
        sky.setColorAt(0.72,shade("#e4f5ff","#5168a3"));
        sky.setColorAt(1,shade("#f3faff","#1b345c"));
        p.fillRect(QRectF(0,0,540,220),sky);
        p.setPen(Qt::NoPen);
        QRadialGradient glow(408,62,86);
        glow.setColorAt(0,QColor(255,249,217,night?80:220));
        glow.setColorAt(1,QColor(255,249,235,0));
        p.setBrush(glow);
        p.drawEllipse(QPointF(408,62),86,86);
        p.setBrush(shade("#fffdec","#e0f1ff"));
        p.drawEllipse(QPointF(408,62),24,24);
        if (night) {
            p.setBrush(QColor("#223968"));
            p.drawEllipse(QPointF(418,54),20,20);
            p.setBrush(QColor(224,245,255,180));
            for (int i=0;i<38;++i) {
                qreal x=173+(i*83)%361,y=8+((i*59+7*i*i)%95);
                if (qAbs(x-408)>30) p.drawEllipse(QPointF(x,y),0.65+(i%5==0)*0.7,0.65+(i%5==0)*0.7);
            }
        } else {
            p.setBrush(QColor(255,255,255,105));
            for(const auto center : {QPointF(316,52),QPointF(513,83),QPointF(239,86)}) {
                QPainterPath cloud;
                cloud.moveTo(-60,0);cloud.cubicTo(-46,-2,-37,0,-25,-4);
                cloud.cubicTo(-16,-11,-11,-9,-5,-9);cloud.cubicTo(10,-23,24,-8,30,-6);
                cloud.cubicTo(38,-6,44,-1,67,0);cloud.closeSubpath();
                p.drawPath(cloud.translated(center));
            }
        }
        auto ridge=[&](std::initializer_list<QPointF> pts,const QColor &top,const QColor &bottom){
            QPainterPath path;
            path.moveTo(0,222);
            for(auto pt:pts)path.lineTo(pt);
            path.lineTo(541,222);path.closeSubpath();
            QLinearGradient fill(0,path.boundingRect().top(),0,223);
            fill.setColorAt(0,top);fill.setColorAt(1,bottom);
            p.fillPath(path,fill);
        };
        ridge({{0,136},{120,120},{154,127},{192,100},{225,105},{262,72},{282,81},{301,104},
               {317,94},{356,125},{391,100},{416,110},{446,79},{463,88},{508,51},{524,71},{541,62}},
              shade("#91b7ed","#3e5996"),shade("#daeaff","#6f8bc8"));
        ridge({{0,154},{125,110},{174,143},{210,112},{233,119},{265,105},{280,109},{319,75},
               {333,81},{350,62},{369,79},{377,80},{384,91},{402,98},{422,120},{455,113},{507,91},{542,103}},
              shade("#588fe3","#405da0"),shade("#cbe9f9","#92a4d2"));
        p.setBrush(shade("#f4fbff","#9ab6e6"));
        p.drawPolygon(QPolygonF{{276,111},{319,75},{333,81},{350,62},{369,79},{377,80},{384,91},
                                {400,97},{375,90},{366,83},{368,95},{349,70},{345,88},{338,82},
                                {325,98},{322,89},{305,104},{311,91}});
        p.setBrush(shade("#afcff2","#6482bb"));
        p.drawPolygon(QPolygonF{{350,62},{347,81},{342,89},{348,99},{313,139},{329,96},{337,84}});
        p.drawPolygon(QPolygonF{{349,70},{364,90},{363,99},{382,118},{364,104}});
        ridge({{0,145},{105,118},{130,128},{149,122},{187,138},{213,123},{240,134},{275,121},
               {301,133},{319,125},{353,153},{380,132},{398,130},{435,103},{446,108},{472,90},{507,116},{541,98}},
              shade("#5793df","#2e508d"),shade("#a9d1f9","#536da9"));
        ridge({{0,139},{130,156},{160,140},{193,161},{225,153},{275,138},{319,156},
               {340,151},{376,163},{400,151},{418,147},{474,110},{495,124},{541,97}},
              shade("#3276d6","#25437d"),shade("#83b6f5","#5371a4"));
        ridge({{0,176},{114,147},{155,159},{175,153},{198,166},{241,171},{279,158},{310,173},
               {366,185},{412,167},{455,161},{474,150},{512,134},{541,122}},
              shade("#235bc2","#162e62"),shade("#7cb0f3","#355591"));
        ridge({{0,197},{140,173},{168,183},{230,175},{300,202},{350,214},{420,189},{457,184},
               {483,165},{505,165},{541,145}},shade("#1f54b1","#0e2045"),shade("#488aeb","#1d396e"));
        // A few silhouettes give the nearest ridge a scale reference.
        p.setBrush(shade("#1f55b0","#102348"));
        for(int i=0;i<34;++i){
            const qreal x=426+3.5*i,y=194-(x-426)*0.395;
            const qreal t=6+(i*i*13)%12;
            p.drawPolygon(QPolygonF{{x-3,y},{x,y-t},{x+3,y}});
        }
        QLinearGradient fade(8,0,295,0);
        fade.setColorAt(0,base);auto veil=base;veil.setAlpha(224);fade.setColorAt(.23,veil);
        veil.setAlpha(0);fade.setColorAt(1,veil);p.fillRect(QRectF(-1,0,541,220),fade);
        p.setPen(QPen(shade("#4c76b3","#d5e5ff"),1.4,Qt::SolidLine,Qt::RoundCap));
        for(QPointF v:{QPointF(302,32),QPointF(284,40),QPointF(318,39)}){
            QPainterPath b;b.moveTo(-5,-2);b.quadTo(-1,-2,0,1);b.quadTo(2,-2,5,-2);p.drawPath(b.translated(v));
        }
    }
};

class NodeDelegate final : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter *p,const QStyleOptionViewItem &o,const QModelIndex &idx) const override {
        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        p->setClipRect(o.rect);
        const bool dark=o.widget->property("night").toBool();
        auto ink=[dark](const char *a,const char *b){return QColor(dark?b:a);};
        const bool selected=o.state.testFlag(QStyle::State_Selected);
        const bool first=idx.column()==Model::ColName;
        const QColor blue=ink("#275fd7","#8bb5ff");
        if(selected) p->fillRect(o.rect,ink("#eff5ff","#213859"));
        else if(o.state & QStyle::State_MouseOver)p->fillRect(o.rect,ink("#f7faff","#24324a"));
        p->fillRect(o.rect.x(),o.rect.bottom(),o.rect.width(),1,ink("#eff2f7","#29384e"));
        auto value=idx.data().toString();
        QRect area=o.rect.adjusted(12,0,-8,0);
        QColor fg=ink("#455571","#c0cee4");
        QFont f=o.font;
        if(first) {
            fg=selected?blue:ink("#172944","#ebf1fb");
            f.setWeight(QFont::DemiBold);
            if (value.isEmpty()) value=idx.siblingAtColumn(Model::ColAddress).data().toString();
            const QPointF ctr(o.rect.left()+21,o.rect.center().y()+0.5);
            p->setPen(QPen(selected?blue:ink("#bbc7da","#61728b"),1.5));
            p->setBrush(Qt::NoBrush);
            p->drawEllipse(ctr,6.5,6.5);
            if (idx.data(Model::ProfileIdRole).toInt() == o.widget->property("runningId").toInt()) {
                p->setPen(QPen(ink("#008766","#47d6af"),2,Qt::SolidLine,Qt::RoundCap));
                p->setBrush(Qt::NoBrush);
                p->drawEllipse(ctr,7.5,7.5);
                p->drawLine(ctr+QPointF(-3,0),ctr+QPointF(-1,2));
                p->drawLine(ctr+QPointF(-1,2),ctr+QPointF(3,-2));
            } else if(selected) { p->setPen(Qt::NoPen);p->setBrush(blue);p->drawEllipse(ctr,3.6,3.6); }
            area.setLeft(o.rect.left()+42);
        } else if(idx.column()==Model::ColLatency && !value.isEmpty()) {
            const QColor latency=idx.data(Qt::ForegroundRole).value<QColor>();
            fg=latency.isValid()?latency:fg;
            if (dark && fg.lightness() < 150) fg.setHsl(fg.hslHue(),qMin(fg.hslSaturation(),185),183);
            f.setWeight(QFont::DemiBold);
            p->setPen(Qt::NoPen);p->setBrush(fg);
            p->drawEllipse(QPointF(area.left()+4,area.center().y()+0.5),3,3);
            area.adjust(15,0,0,0);
        } else if(idx.column()==Model::ColType) {
            f.setPixelSize(qMax(11,o.fontMetrics.height()*3/5));
            f.setWeight(QFont::Medium);
            p->setPen(Qt::NoPen);p->setBrush(ink("#eef2f8","#304158"));
            int chip=qMin(area.width(),QFontMetrics(f).horizontalAdvance(value)+16);
            p->drawRoundedRect(QRectF(area.left(),area.center().y()-11,chip,23),6,6);
            area.adjust(8,0,-6,0);
        }
        if(value.trimmed().isEmpty())value=QStringLiteral("—");
        p->setFont(f);p->setPen(fg);
        p->drawText(area,Qt::AlignLeft|Qt::AlignVCenter,QFontMetrics(f).elidedText(value,Qt::ElideRight,area.width()));
        p->restore();
    }
};
} // namespace

DesktopShell::DesktopShell(MainWindow *window, Ui::MainWindow *widgets)
    : QWidget(window),host(window),ui(widgets) {
    setObjectName("desktop");
    auto *classic=host->takeCentralWidget();
    // Keep the original actions, hotkeys and signal connections alive. Only one
    // copy of the navigation, mode switches and progress panel is displayed.
    auto *commands=new QWidget(classic);
    commands->hide();
    classic->layout()->removeItem(ui->horizontalLayout_2);
    commands->setLayout(ui->horizontalLayout_2);
    // The original tool buttons are hidden. Give their actions a visible
    // shortcut context on every page, using the same actions and key bindings.
    const auto attach = [this](auto &&self, QMenu *menu) -> void {
        for (auto *action : menu->actions()) {
            if (auto *sub = action->menu()) self(self, sub);
            else if (!action->isSeparator()) addAction(action);
        }
    };
    for (auto *menu : {ui->menu_program, ui->menu_preferences, ui->menuRouting_Menu,
                       ui->menuTesting, ui->menuTools}) attach(attach, menu);
    auto *root=new QHBoxLayout(this);
    root->setContentsMargins(0,0,0,0);
    root->setSpacing(0);
    buildRail();
    root->addWidget(rail);
    body=new QVBoxLayout;
    root->addLayout(body,1);
    auto *top=new QHBoxLayout;
    top->setSpacing(10);
    heading=label({},"heading");
    top->addWidget(heading);
    top->addStretch();
    theme=button({},"deskTheme","tool","moon");
    theme->setFixedWidth(38);
    top->addWidget(theme);
    connect(theme,&QPushButton::clicked,this,[this] {
        if(Engine::IsBeingEdited(Engine::EditTarget::Settings)) {
            QMessageBox::information(host,ui->menu_basic_settings->text(),
                text("Close the settings window to switch the theme.","请先关闭设置窗口，再切换主题。"));
            return;
        }
        const auto error=Engine::SettingsService::Update([this](Configs::SettingsValues &values) {
            values.theme=dark ? "Fusion" : "QDarkStyle";
        },{.interactive=true});
        if(error) QMessageBox::warning(host,ui->menu_basic_settings->text(),error->message);
        else themeManager()->ApplyTheme(Configs::dataManager->settingsRepo->theme);
    });
    details=button({},"nodes","tool","nodes");
    top->addWidget(details);
    connect(details,&QPushButton::clicked,this,[this]{go(page==Profiles ? Overview : Profiles);});
    manage=button(text("Manage groups","管理分组"),"deskManage","tool","folder");
    top->addWidget(manage);
    connect(manage,&QPushButton::clicked,this,[this] {
        if(page!=Subscriptions) ui->menuTesting->popup(manage->mapToGlobal(QPoint(0,manage->height()+4)));
        else ui->menu_manage_groups->trigger();
    });
    updateAll=button(text("Update all","全部更新"),"deskUpdate","tool","sync");
    updateAll->setToolTip(ui->actionUpdate_All_Subscriptions->text());
    connect(updateAll,&QPushButton::clicked,ui->actionUpdate_All_Subscriptions,&QAction::trigger);
    top->addWidget(updateAll);
    add=button(text("Add","添加"),"deskAdd","primary","add");
    top->addWidget(add);
    connect(add,&QPushButton::clicked,this,[this]{
        if(page==Subscriptions) ui->menu_add_subscription->trigger();
        else ui->menu_profiles_space->popup(add->mapToGlobal(QPoint(0,add->height()+4)));
    });
    auto *mobile = ui->menu_profiles_space->addAction(text("Import from OwnBox mobile", "从 OwnBox 手机端导入"));
    mobile->setObjectName("importOwnBoxAndroid");
    ui->menuTools->addAction(mobile);
    connect(mobile, &QAction::triggered, this, &DesktopShell::importMobile);

    // Clean, dedicated import menu for the top-right button (keeps menu_profiles_space intact for right-click / shortcut parity).
    importMenu = new QMenu(this);
    importMenu->setObjectName("deskImportMenu");
    auto *quickImportAct = importMenu->addAction(text("Quick import (link / subscription / config)...", "快速导入（粘贴链接 / 订阅 / 配置）..."));
    quickImportAct->setObjectName("deskQuickImport");
    connect(quickImportAct, &QAction::triggered, this, &DesktopShell::openQuickImport);
    if (const auto existing = ui->menu_profiles_space->actions(); !existing.isEmpty()) {
        ui->menu_profiles_space->insertAction(existing.first(), quickImportAct);
        ui->menu_profiles_space->insertSeparator(existing.first());
    } else {
        ui->menu_profiles_space->addAction(quickImportAct);
    }
    auto *clipAct = importMenu->addAction(text("Import from clipboard", "从剪贴板一键导入"));
    clipAct->setShortcut(ui->menu_add_from_clipboard->shortcut());
    connect(clipAct, &QAction::triggered, ui->menu_add_from_clipboard, &QAction::trigger);
    auto *subAct = importMenu->addAction(text("Add subscription group...", "添加订阅分组..."));
    connect(subAct, &QAction::triggered, ui->menu_add_subscription, &QAction::trigger);
    auto *fileAct = importMenu->addAction(text("Import from local file (JSON / YAML / QR)...", "从本地文件导入（JSON / YAML / 链接 / 二维码）..."));
    fileAct->setShortcut(ui->actionAdd_profile_from_File->shortcut());
    connect(fileAct, &QAction::triggered, ui->actionAdd_profile_from_File, &QAction::trigger);
    auto *qrAct = importMenu->addAction(text("Scan QR code on screen", "屏幕扫描二维码"));
    qrAct->setShortcut(ui->menu_scan_qr->shortcut());
    connect(qrAct, &QAction::triggered, ui->menu_scan_qr, &QAction::trigger);
    importMenu->addAction(mobile);
    importMenu->addSeparator();
    auto *manualAct = importMenu->addAction(text("Add profile manually...", "手动新建节点..."));
    manualAct->setShortcut(ui->menu_add_from_input->shortcut());
    connect(manualAct, &QAction::triggered, ui->menu_add_from_input, &QAction::trigger);

    disconnect(add, &QPushButton::clicked, nullptr, nullptr);
    connect(add, &QPushButton::clicked, this, [this] {
        if (page == Subscriptions) ui->menu_add_subscription->trigger();
        else importMenu->popup(add->mapToGlobal(QPoint(0, add->height() + 4)));
    });

    body->addLayout(top);
    toast = label({}, "accent");
    toast->setObjectName("deskToast");
    toast->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    toast->setWordWrap(true);
    toast->setContentsMargins(14, 8, 14, 8);
    toast->hide();
    body->addWidget(toast);
    progress=new DataView;
    progress->setFixedHeight(56);
    connect(progress,&DataView::actionTriggered,ui->data_view,&DataView::actionTriggered);
    body->addWidget(progress);
    pages=new QStackedWidget;
    pages->setObjectName("deskPages");
    body->addWidget(pages,1);
    pages->addWidget(home=buildOverview());
    // Detailed node management lives under the same connection card as the quick list.
    home->layout()->addWidget(classic);
    static_cast<QVBoxLayout*>(home->layout())->setStretchFactor(classic,1);
    subscriptions=new QScrollArea;
    subscriptions->setObjectName("deskSubscriptions");
    subscriptions->setFrameShape(QFrame::NoFrame);
    subscriptions->setWidgetResizable(true);
    subscriptions->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    pages->addWidget(subscriptions);
    host->setCentralWidget(this);
    connect(themeManager(),&ThemeManager::themeChanged,this,[this]{applyColors();});
    connect(ui->tabWidget,&QTabWidget::currentChanged,this,[this](int i){
        QSignalBlocker block(groups);
        groups->setCurrentIndex(i);
        QTimer::singleShot(0,this,[this]{syncRows();});
    });
    connect(ui->tabWidget->tabBar(),&QTabBar::tabMoved,this,[this] {syncGroups();});
    auto *events=Engine::EngineEvents::instance();
    connect(events,&Engine::EngineEvents::subscriptionFinished,this,[this]{
        syncGroups();
        const auto cur = Configs::dataManager->groupsRepo->CurrentGroup();
        const int count = cur ? static_cast<int>(cur->Profiles().size()) : 0;
        showToast(text("Profiles updated · %1 in current group", "导入 / 更新完成 · 当前分组共 %1 个节点").arg(count));
    });
    connect(events,&Engine::EngineEvents::profilesChanged,this,[this]{if(page==Subscriptions)rebuildSubscriptions();});
    connect(events,&Engine::EngineEvents::profilesRemoved,this,[this]{if(page==Subscriptions)rebuildSubscriptions();});
    applyColors();
    syncGroups();
    go(Overview);
}

void DesktopShell::buildRail() {
    rail=new QFrame;
    rail->setObjectName("deskRail");
    auto *l=new QVBoxLayout(rail);
    l->setContentsMargins(14,25,14,19);
    l->setSpacing(6);
    auto *brand=new QHBoxLayout;
    auto *mark=label({},"mark");
    mark->setAlignment(Qt::AlignCenter);
    mark->setFixedSize(46,40);
    mark->setPixmap(QIcon(":/OwnBox/OwnBox.png").pixmap(QSize(34,34),devicePixelRatioF()));
    brand->addWidget(mark);
    wordmark=label("OwnBox","brand");
    brand->addWidget(wordmark,1);
    l->addLayout(brand);
    l->addSpacing(25);
    const QStringList titles{text("Overview","连接概览"),text("Profiles","节点管理"),text("Subscriptions","订阅管理"),text("Activity","运行监控")};
    const char *icons[]={"home","nodes","subs","pulse"};
    for(int i=0;i<4;++i) {
        if (i==Profiles) continue;
        auto *b=button(titles[i],icons[i],"nav",icons[i]);
        b->setCheckable(true);b->setAutoExclusive(true);
        navigation[i]=b;l->addWidget(b);
        connect(b,&QPushButton::clicked,this,[this,i]{go(Page(i));});
    }
    l->addSpacing(9);
    auto *divider=new QFrame;
    divider->setObjectName("railRule");divider->setFixedHeight(1);
    l->addWidget(divider);l->addSpacing(9);
    auto menuLink=[this,l](const QString &caption,const char *name,QMenu *menu) {
        auto *b=button(caption,name,"nav",name);
        l->addWidget(b);
        connect(b,&QPushButton::clicked,this,[b,menu]{menu->popup(b->mapToGlobal(QPoint(b->width()+5,0)));});
    };
    menuLink(text("Routing","路由策略"),"route",ui->menuRouting_Menu);
    menuLink(text("Tools","网络工具"),"tools",ui->menuTools);
    l->addStretch();
    rate=label({},"rate");
    rate->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    l->addWidget(rate);
    menuLink(text("Settings","偏好设置"),"settings",ui->menu_preferences);
    menuLink(text("Program","更多选项"),"more",ui->menu_program);
    version=label(QStringLiteral("v") + QStringLiteral(NKR_VERSION) + text("  ·  Preview","  ·  预览版"),"caption");
    version->setContentsMargins(15,9,0,0);
    l->addWidget(version);
    for(auto *b:rail->findChildren<QPushButton*>()){
        b->setFixedHeight(44);
        b->setProperty("fullText",b->text());
        b->setAccessibleName(b->text());
        b->setToolTip(b->text());
        b->setIconSize({20,20});
    }
}

QWidget *DesktopShell::buildOverview() {
    auto *widget=new QWidget;
    widget->setObjectName("deskOverview");
    auto *col=new QVBoxLayout(widget);
    col->setContentsMargins(0,0,0,0);
    col->setSpacing(18);
    overviewPanel=new QWidget;
    auto *row=new QHBoxLayout(overviewPanel);
    row->setContentsMargins(0,0,0,0);
    row->setSpacing(16);
    col->addWidget(overviewPanel);
    auto *scene=new Panorama;
    scene->setObjectName("deskScene");
    auto *hero=new QVBoxLayout(scene);
    hero->setContentsMargins(24,19,24,20);
    hero->setSpacing(2);
    status=label({},"status");status->setObjectName("deskStatus");
    profile=label({},"profile");profile->setObjectName("deskProfile");
    detail=label({},"detail");
    for(auto *l:{status,profile,detail}){
        l->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        hero->addWidget(l);
    }
    hero->addStretch();
    power=button({},"deskPower","primary","power");
    power->setFixedHeight(40);
    power->setMinimumWidth(118);
    connect(power,&QPushButton::clicked,this,[this] {
        const int id=switchTarget();
        if (id>=0) host->profile_start(id);
        else ui->toolButton_startstop->click();
    });
    power->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(power,&QWidget::customContextMenuRequested,host,&MainWindow::show_startstop_menu);
    auto *controls=new QHBoxLayout;
    controls->setSpacing(10);
    controls->addWidget(power);
    disconnectNode=button(text("Disconnect","断开连接"),"deskDisconnect","tool");
    disconnectNode->setFixedHeight(40);
    connect(disconnectNode,&QPushButton::clicked,this,[this] {
        if (ui->toolButton_startstop->state()==StartStopButton::State::Running)
            host->profile_stop(false,false,true);
    });
    controls->addWidget(disconnectNode);
    testCurrent = button(text("Test latency", "测当前延迟"), "deskTestCurrent", "light", "pulse");
    testCurrent->setFixedHeight(40);
    testCurrent->setToolTip(text("Test latency of the current connection", "测试当前连接延迟"));
    testCurrent->hide();
    connect(testCurrent, &QPushButton::clicked, this, [this] {
        host->url_test_current();
        showToast(text("Testing current connection latency…", "正在测试当前连接延迟…"));
    });
    controls->addWidget(testCurrent);
    controls->addStretch();
    hero->addLayout(controls);
    row->addWidget(scene,7);
    auto *modes=card("deskModes");
    auto *box=new QVBoxLayout(modes);
    box->setContentsMargins(21,17,21,16);box->setSpacing(3);
    box->addWidget(label(text("Network mode","网络模式"),"section"));
    box->addStretch();
    proxy=new ModeToggle(ui->checkBox_SystemProxy);
    tun=new ModeToggle(ui->checkBox_VPN);
    proxy->setObjectName("deskProxy");tun->setObjectName("deskTun");
    box->addWidget(proxy);box->addWidget(tun);
    box->addStretch();
    inbound=label({},"caption");
    inbound->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    inbound->setCursor(Qt::PointingHandCursor);
    inbound->installEventFilter(this);
    box->addWidget(inbound);
    row->addWidget(modes,3);

    quickList=card("deskList");
    auto *list=new QVBoxLayout(quickList);
    list->setContentsMargins(16,14,16,9);list->setSpacing(10);
    auto *bar=new QHBoxLayout;
    groups=new QTabBar;
    groups->setObjectName("deskGroups");
    groups->setExpanding(false);groups->setUsesScrollButtons(true);
    groups->setDrawBase(false);groups->setElideMode(Qt::ElideRight);
    groups->setAccessibleName(text("Profile groups","节点分组"));
    groups->setContextMenuPolicy(Qt::CustomContextMenu);
    groups->installEventFilter(this);
    connect(groups, &QWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
        if (const int idx = groups->tabAt(pos); idx >= 0) {
            groups->setCurrentIndex(idx);
            ui->menuTesting->popup(groups->mapToGlobal(pos));
            return;
        }
        QMenu menu(this);
        menu.addAction(ui->actionAdd_New_Group);
        menu.addAction(ui->menu_add_subscription);
        menu.addAction(ui->menu_manage_groups);
        menu.exec(groups->mapToGlobal(pos));
    });
    bar->addWidget(groups,1);
    connect(groups,&QTabBar::currentChanged,this,[this](int i){
        if(i>=0) chooseGroup(groups->tabData(i).toInt());
    });
    searchBox = new QLineEdit;
    searchBox->setObjectName("deskSearch");
    searchBox->setPlaceholderText(text("Search nodes…", "搜索节点…"));
    searchBox->setAccessibleName(text("Search nodes", "搜索节点"));
    searchBox->setClearButtonEnabled(true);
    searchBox->setFixedWidth(164);
    searchBox->setFixedHeight(31);
    searchBox->installEventFilter(this);
    connect(searchBox, &QLineEdit::textChanged, this, [this](const QString &t) {
        host->nameFilterString = t;
        if (auto *fh = qobject_cast<ProfilesTableFilterHeader *>(ui->profilesTableView->horizontalHeader())) {
            fh->setNameFilterText(t);
        }
        if (host->m_filterRefreshDebounce) host->m_filterRefreshDebounce->start();
    });
    bar->addWidget(searchBox);
    auto *filter=button(text("Filter","筛选"),"deskFilter","light","filter");
    bar->addWidget(filter);
    connect(filter,&QPushButton::clicked,this,[this] {
        showProfiles();
        if(!host->profileFilterButton->isChecked())host->profileFilterButton->click();
    });
    refreshGroup=button(text("Refresh","更新订阅"),"deskRefreshGroup","light","sync");
    refreshGroup->setToolTip(text("Refresh the active subscription group","立即更新当前订阅分组"));
    refreshGroup->hide();
    bar->addWidget(refreshGroup);
    connect(refreshGroup,&QPushButton::clicked,this,[this]{
        ui->menu_update_subscription->trigger();
    });
    pingGroup = button(text("Ping all", "一键测延迟"), "deskPingGroup", "secondary", "speed");
    pingGroup->setToolTip(text("Test latency for all nodes in this group (Ctrl+Shift+G)", "一键测试当前分组全部节点延迟 (Ctrl+Shift+G)"));
    bar->addWidget(pingGroup);
    connect(pingGroup, &QPushButton::clicked, this, [this] {
        if (host->tests()->isRunning()) ui->menu_stop_testing->trigger();
        else ui->actionUrl_Test_Group->trigger();
    });
    auto *selectedTest=button(text("Test selection","单节点测试"),"deskTestSelected","secondary","pulse");
    selectedTest->setToolTip(text("Test only the selected nodes","仅测试选中的节点，不影响同组其他节点。"));
    bar->addWidget(selectedTest);
    connect(selectedTest,&QPushButton::clicked,this,[this,selectedTest]{
        if (!table->selectionModel()->hasSelection()) return;
        ui->menu_test_selected->popup(selectedTest->mapToGlobal(QPoint(0,selectedTest->height()+3)));
    });
    test=button(text("Group tests","分组测试"),"deskTest","light","speed");
    bar->addWidget(test);
    connect(test,&QPushButton::clicked,this,[this]{
        ui->menu_test_group->popup(test->mapToGlobal(QPoint(0,test->height()+3)));
    });
    list->addLayout(bar);
    table=new QTableView;
    table->setObjectName("deskTable");
    table->setAccessibleName(text("Quick profile selection","快速选择节点"));
    table->setModel(ui->profilesTableView->model());
    // One selection even for grouped or filtered tables. No duplicate profile storage.
    table->setSelectionModel(ui->profilesTableView->selectionModel());
    const auto updateTestButton=[this,selectedTest]{
        const auto *selection=table->selectionModel();
        const auto ranges=selection->selection();
        selectedTest->setEnabled(selection->hasSelection());
        selectedTest->setText(ranges.size()>1 || (!ranges.isEmpty() && ranges.first().height()>1)
            ? text("Test selection","测试所选") : text("Test node","单节点测试"));
        selectedTest->setToolTip(selection->hasSelection()
            ? text("Test only the selected nodes","仅测试选中的节点，不影响同组其他节点。")
            : text("Select one or more nodes below first","请先在下方列表选中一个或多个节点"));
    };
    connect(table->selectionModel(),&QItemSelectionModel::selectionChanged,this,updateTestButton);
    connect(table->model(),&QAbstractItemModel::modelReset,this,updateTestButton);
    updateTestButton();
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    table->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(table,&QWidget::customContextMenuRequested,host,&MainWindow::showProfilesContextMenu);
    table->setToolTip(text("Double-click to connect or switch. Right-click for more actions.",
                           "双击连接或切换节点，右键可编辑、测试和管理节点。"));
    table->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setFrameShape(QFrame::NoFrame);
    table->setShowGrid(false);
    table->setTabKeyNavigation(false);
    table->setMouseTracking(true);
    table->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    table->verticalHeader()->hide();
    table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    table->setItemDelegate(new NodeDelegate(table));
    auto *head=table->horizontalHeader();
    head->setDefaultAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    head->setHighlightSections(false);
    head->setMinimumSectionSize(98);
    head->setSectionResizeMode(QHeaderView::Interactive);
    head->setToolTip(text("Drag a divider to resize. Double-click a divider to reset.",
                          "拖动列分隔线调整宽度，双击分隔线恢复自动列宽。"));
    head->setSectionsClickable(true);
    head->setFixedHeight(37);
    table->hideColumn(Model::ColAddress);
    table->hideColumn(Model::ColTraffic);
    head->moveSection(head->visualIndex(Model::ColName),0);
    head->moveSection(head->visualIndex(Model::ColLatency),head->count()-1);
    connect(head,&QHeaderView::sectionResized,this,[this](int,int,int){
        if (!adjustingQuickWidths) quickWidthsEdited=true;
    });
    connect(head,&QHeaderView::sectionHandleDoubleClicked,this,[this](int){
        quickWidthsEdited=false;
        fitQuickColumns();
    });
    connect(head,&QHeaderView::sectionClicked,this,[this,head](int col){
        ui->profilesTableView->horizontalHeader()->sectionClicked(col);
        const auto group=Configs::dataManager->groupsRepo->CurrentGroup();
        if(group && Model::columnOfSort(*group)==col) {
            head->setSortIndicator(col,group->sort.descending?Qt::DescendingOrder:Qt::AscendingOrder);
            head->setSortIndicatorShown(true);
        }
    });
    connect(table,&QTableView::doubleClicked,this,[this](const QModelIndex &idx) {
        if (!idx.isValid()) return;
        if (host->select_mode) {
            host->on_profilesTableView_doubleClicked(idx);
            return;
        }
        const auto state=ui->toolButton_startstop->state();
        if (state!=StartStopButton::State::Idle && state!=StartStopButton::State::Running) return;
        const auto current=host->runningSnapshot();
        const int id=idx.data(Model::ProfileIdRole).toInt();
        if (!current || current->id!=id) host->profile_start(id);
    });
    connect(table->model(),&QAbstractItemModel::modelReset,this,&DesktopShell::syncRows);
    connect(table->model(),&QAbstractItemModel::rowsRemoved,this,&DesktopShell::syncRows);
    connect(table->model(),&QAbstractItemModel::rowsInserted,this,&DesktopShell::syncRows);
    connect(table->model(),&QAbstractItemModel::dataChanged,this,[this](const QModelIndex &a,const QModelIndex &b) {
        int row=table->currentIndex().row();
        if((page==Overview || page==Profiles) && row>=a.row() && row<=b.row()) updateSelection();
    });
    list->addWidget(table,1);
    empty=label({},"caption");empty->setAlignment(Qt::AlignCenter);
    auto *welcome=new QWidget;
    auto *prompts=new QVBoxLayout(welcome);
    prompts->setSpacing(12);
    prompts->addStretch();
    auto *headline=label(text("No profiles","暂无节点"),"section");
    headline->setAlignment(Qt::AlignCenter);
    prompts->addWidget(headline);
    prompts->addWidget(empty);
    auto *firstRow = new QHBoxLayout;
    firstRow->setSpacing(10);
    firstRow->addStretch();
    auto *firstAction=button({},"deskFirstAction","primary","add");
    connect(firstAction,&QPushButton::clicked,this,[this]{
        if(host->profilesFilterModel->hasActiveFilter())showProfiles();
        else ui->menu_add_subscription->trigger();
    });
    firstRow->addWidget(firstAction);
    auto *clipBtn=button(text("Import from clipboard","从剪贴板导入"),"deskEmptyClipboard","secondary","add");
    connect(clipBtn,&QPushButton::clicked,ui->menu_add_from_clipboard,&QAction::trigger);
    firstRow->addWidget(clipBtn);
    auto *quickBtn=button(text("Quick import / file","快速导入 / 文件"),"deskEmptyQuickImport","light","folder");
    connect(quickBtn,&QPushButton::clicked,this,&DesktopShell::openQuickImport);
    firstRow->addWidget(quickBtn);
    clearFilterBtn=button(text("Clear filter","清空筛选"),"deskClearFilter","secondary");
    clearFilterBtn->hide();
    connect(clearFilterBtn,&QPushButton::clicked,this,[this]{
        if (searchBox) {
            const QSignalBlocker block(searchBox);
            searchBox->clear();
        }
        host->typeFilterString.clear();
        host->addressFilterString.clear();
        host->nameFilterString.clear();
        host->testFilterString.clear();
        if (auto *fh = qobject_cast<ProfilesTableFilterHeader *>(ui->profilesTableView->horizontalHeader())) {
            fh->setNameFilterText({});
        }
        if (host->profileFilterButton && host->profileFilterButton->isChecked()) {
            host->profileFilterButton->setChecked(false);
        }
        host->applyProfileFilters();
    });
    firstRow->addWidget(clearFilterBtn);
    firstRow->addStretch();
    prompts->addLayout(firstRow);
    auto *dropHint=label(text("Tip: You can also drag and drop config files, share links, or QR images into this window.",
                              "提示：也可以直接把配置文件、分享链接或二维码图片拖进窗口。"),"caption");
    dropHint->setAlignment(Qt::AlignCenter);
    prompts->addWidget(dropHint);
    prompts->addStretch();
    list->addWidget(welcome,1);
    col->addWidget(quickList,1);
    return widget;
}

void DesktopShell::go(Page next) {
    page=next;
    auto *nav=navigation[page==Profiles ? Overview : page];
    nav->setChecked(true);
    heading->setText(nav->property("fullText").toString());
    const bool dashboard=page==Overview || page==Profiles;
    details->setText(page==Profiles ? text("Quick list","简洁列表") : text("Manage nodes","节点管理"));
    manage->setVisible(page!=Monitor);
    const auto groupTitle=page==Subscriptions ? text("Manage groups","管理分组") : text("Group actions","分组操作");
    manage->setAccessibleName(groupTitle);
    manage->setToolTip(groupTitle);
    manage->setText(compact ? QString() : groupTitle);
    add->setText(page==Subscriptions ? text("Add subscription","添加订阅") : text("Import","导入配置"));
    add->setVisible(page!=Monitor);
    updateAll->setVisible(page!=Monitor);
    if(page==Subscriptions) rebuildSubscriptions();
    overviewPanel->setVisible(dashboard);
    quickList->setVisible(page==Overview);
    ui->centralwidget->setVisible(page==Profiles || page==Monitor);
    if(page==Profiles || page==Monitor) {
        if (ui->splitter->sizes().contains(0)) ui->splitter->setSizes({1,1});
        ui->tabWidget->setVisible(page==Profiles);
        ui->splitter->widget(1)->setVisible(page==Monitor);
    }
    pages->setCurrentWidget(page==Subscriptions ? static_cast<QWidget*>(subscriptions) : home);
    if(page==Profiles) {
        host->refresh_proxy_list_column_size();
        ui->profilesTableView->setFocus(Qt::OtherFocusReason);
        if(ui->profilesTableView->currentIndex().isValid())
            ui->profilesTableView->scrollTo(ui->profilesTableView->currentIndex());
    }
    if(page==Overview) {
        syncRows();
        if(table->currentIndex().isValid())table->scrollTo(table->currentIndex());
    }
    host->syncConnectionViewState();
    setProgress(ui->data_view->content());
    syncStatus();
}

void DesktopShell::showProfiles() {go(Profiles);}

QTableView *DesktopShell::activeNodeTable() const {
    return page==Overview ? table : ui->profilesTableView;
}

void DesktopShell::chooseGroup(int gid) {
    auto *bar=ui->tabWidget->tabBar();
    for(int i=0;i<bar->count();++i) {
        if(bar->tabData(i).toInt()==gid) {
            ui->tabWidget->setCurrentIndex(i);
            return;
        }
    }
}

void DesktopShell::syncGroups() {
    const QSignalBlocker block(groups);
    while(groups->count()>0)groups->removeTab(0);
    auto *bar=ui->tabWidget->tabBar();
    for(int i=0;i<bar->count();++i){
        groups->addTab(bar->tabText(i));
        groups->setTabData(i,bar->tabData(i));
        groups->setTabToolTip(i,host->groupTabToolTip(bar->tabData(i).toInt()));
    }
    groups->setCurrentIndex(bar->currentIndex());
    if(page==Subscriptions)rebuildSubscriptions();
    syncRows();
}

void DesktopShell::syncRows() {
    const bool none=table->model()->rowCount()==0;
    const bool filtered = host->profilesFilterModel->hasActiveFilter();
    table->setVisible(!none);
    empty->parentWidget()->setVisible(none);
    if(none) {
        empty->parentWidget()->findChild<QPushButton*>("deskFirstAction")->setText(
            filtered ? text("Edit filters","调整筛选条件") : text("Add subscription","添加订阅"));
        if (auto *cb = empty->parentWidget()->findChild<QPushButton*>("deskEmptyClipboard")) cb->setVisible(!filtered);
        if (auto *qb = empty->parentWidget()->findChild<QPushButton*>("deskEmptyQuickImport")) qb->setVisible(!filtered);
        if (clearFilterBtn) clearFilterBtn->setVisible(filtered);
    }
    empty->setText(filtered ?
        text("No matches. Change the filters in Profiles.","没有匹配的节点，请在节点管理中调整筛选条件。") :
        text("Paste a subscription URL or share link to get started right away.","粘贴订阅链接、节点分享链接或直接导入配置文件即可开始使用。"));
    const auto group=Configs::dataManager->groupsRepo->CurrentGroup();
    if (refreshGroup) refreshGroup->setVisible(group != nullptr && !group->url.isEmpty());
    const int column=group ? Model::columnOfSort(*group) : -1;
    auto *head=table->horizontalHeader();
    head->setSortIndicatorShown(column>=0);
    if(column>=0)head->setSortIndicator(column,group->sort.descending ? Qt::DescendingOrder : Qt::AscendingOrder);
    syncStatus();
}

int DesktopShell::switchTarget() const {
    if (ui->toolButton_startstop->state()!=StartStopButton::State::Running ||
        !table->selectionModel()->hasSelection() || host->select_mode) return -1;
    const auto running=host->runningSnapshot();
    const int id=host->get_profile_to_start();
    return running && running->id!=id ? id : -1;
}

void DesktopShell::updateSelection() {
    const auto running=host->runningSnapshot();
    const int id=running ? switchTarget() : host->get_profile_to_start();
    const auto picked=id>=0 ? Configs::dataManager->profilesRepo->GetProfile(id) : running;
    QString title,sub;
    if(picked && picked->outbound) {
        title=picked->outbound->DisplayName();
        QStringList fields{picked->outbound->DisplayType()};
        const auto group=Configs::dataManager->groupsRepo->GetGroup(picked->gid);
        if(group)fields<<group->name;
        if(picked->latency!=0) fields<<picked->DisplayLatency();
        sub=fields.join(QStringLiteral("    ·    "));
    } else {
        title=text("Choose a profile","请选择节点");
        sub=text("Select one profile to connect","选择一个节点后即可连接");
    }
    profile->setText(title);
    detail->setText(sub);
    profile->setToolTip(title.toHtmlEscaped());
}

void DesktopShell::syncStatus() {
    if(page!=Overview && page!=Profiles)return;
    using State=StartStopButton::State;
    const auto *source=ui->toolButton_startstop;
    QString state=text("Disconnected","未连接"),action=text("Connect","连接");
    switch(source->state()) {
        case State::Running: state=text("Connected","已连接");action=text("Disconnect","断开连接");break;
        case State::Connecting: state=MainWindow::tr("Connecting");action=text("Stop","停止");break;
        case State::Disconnecting: state=MainWindow::tr("Disconnecting");action=state;break;
        default: break;
    }
    const auto running=host->runningSnapshot();
    const int runningId=running ? running->id : -1;
    if (!table->property("runningId").isValid() || table->property("runningId").toInt()!=runningId) {
        table->setProperty("runningId",runningId);
        table->viewport()->update();
    }
    const bool switching=running && running->outbound && switchTarget()>=0;
    disconnectNode->setVisible(switching);
    if (testCurrent) {
        testCurrent->setVisible(running != nullptr);
        testCurrent->setEnabled(running != nullptr && source->state() == State::Running);
    }
    if (pingGroup) {
        const bool testing = host->tests()->isRunning();
        pingGroup->setText(testing ? text("Stop test", "停止测试") : text("Ping all", "一键测延迟"));
        pingGroup->setToolTip(testing
            ? text("Stop running tests (Ctrl+.)", "停止当前测试 (Ctrl+.)")
            : text("Test latency for all nodes in this group (Ctrl+Shift+G)", "一键测试当前分组全部节点延迟 (Ctrl+Shift+G)"));
        pingGroup->setEnabled(testing || table->model()->rowCount() > 0);
    }
    if (switching) {
        state=text("Connected to ","当前连接 · ")+running->outbound->DisplayName();
        action=text("Switch node","切换节点");
    }
    if(source->lock()!=StartStopButton::Lock::Hidden)
        state+="   ·   "+source->toolTip().section('\n',1,1);
    status->setText(QStringLiteral("●  ")+state);
    status->setToolTip(source->toolTip());
    power->setEnabled(source->isEnabled());power->setText(action);
    power->setToolTip(switching ? text("Switch to the selected node","切换到选中的节点") : source->toolTip());
    for(auto pair : {std::pair{proxy,ui->checkBox_SystemProxy},std::pair{tun,ui->checkBox_VPN}}){
        pair.first->setEnabled(pair.second->isEnabled());
        pair.first->setChecked(pair.second->isChecked());
    }
    inbound->setText(ui->label_inbound->text());
    const QString inboundHint = text("Click to copy local proxy address · Right-click for settings", "点击复制本地代理地址 · 右键打开基础设置");
    inbound->setToolTip(ui->label_inbound->toolTip().isEmpty() ? inboundHint : ui->label_inbound->toolTip() + "\n" + inboundHint);
    updateSelection();
}

void DesktopShell::updateRate(const QString &value) {
    rate->setText(value);
    rate->setToolTip(value);
    rate->setVisible(!compact && !value.isEmpty());
}

void DesktopShell::setProgress(const DataViewContent &content) {
    progress->setContent(content);
    progress->setVisible(!content.isEmpty());
}

void DesktopShell::rebuildSubscriptions() {
    auto *inner=new QWidget;
    inner->setObjectName("subBody");
    auto *layout=new QVBoxLayout(inner);
    layout->setContentsMargins(0,0,0,0);layout->setSpacing(14);
    auto *bar=ui->tabWidget->tabBar();
    int subCount = 0;
    for (int i = 0; i < bar->count(); ++i) {
        if (const auto g = Configs::dataManager->groupsRepo->GetGroup(bar->tabData(i).toInt()); g && !g->url.isEmpty()) ++subCount;
    }
    if (subCount == 0) {
        auto *banner = card("subEmptyBanner");
        auto *bLayout = new QVBoxLayout(banner);
        bLayout->setContentsMargins(22, 18, 22, 18);
        bLayout->setSpacing(10);
        auto *msg = label(text("No subscriptions yet. Add a subscription URL or use Quick Import to get started.",
                               "还没有订阅分组，点击添加订阅或快速导入即可开始使用。"), "detail");
        msg->setWordWrap(true);
        bLayout->addWidget(msg);
        auto *bRow = new QHBoxLayout;
        bRow->setSpacing(10);
        auto *addSubBtn = button(text("Add subscription", "添加订阅"), "subEmptyAdd", "primary", "add");
        connect(addSubBtn, &QPushButton::clicked, ui->menu_add_subscription, &QAction::trigger);
        auto *quickSubBtn = button(text("Quick import", "快速导入"), "subEmptyQuickImport", "secondary", "folder");
        connect(quickSubBtn, &QPushButton::clicked, this, &DesktopShell::openQuickImport);
        bRow->addWidget(addSubBtn);
        bRow->addWidget(quickSubBtn);
        bRow->addStretch();
        bLayout->addLayout(bRow);
        layout->addWidget(banner);
    }
    for(int i=0;i<bar->count();++i) {
        const int gid=bar->tabData(i).toInt();
        const auto group=Configs::dataManager->groupsRepo->GetGroup(gid);
        if(!group)continue;
        auto *tile=card("subTile");
        auto *stack=new QVBoxLayout(tile);
        stack->setContentsMargins(22,15,22,17);stack->setSpacing(10);
        auto *row=new QHBoxLayout;
        auto *name=label(group->name,"section");
        name->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
        name->setToolTip(group->name.toHtmlEscaped());
        row->addWidget(name,1);
        row->addWidget(label(text("%1 profiles","%1 个节点").arg(group->Profiles().size()),"caption"));
        row->addSpacing(9);
        if (!group->url.isEmpty()) {
            auto *copyUrl = button(text("Copy URL", "复制链接"), "subCopyUrl", "light");
            const QString subUrl = group->url;
            connect(copyUrl, &QPushButton::clicked, this, [this, subUrl] {
                QApplication::clipboard()->setText(subUrl);
                showToast(text("Subscription URL copied", "已复制订阅链接"));
            });
            row->addWidget(copyUrl);
        }
        auto *edit=button(text("Edit","编辑"),"subEdit","light");
        row->addWidget(edit);
        if (bar->count() > 1) {
            auto *del = button(text("Delete", "删除"), "subDelete", "light");
            connect(del, &QPushButton::clicked, this, [this, group] { DeleteGroupInteractive(host, group); });
            row->addWidget(del);
        }
        auto *view=button(text("View profiles","查看节点"),"subView","secondary","arrow");
        view->setProperty("groupId",gid);
        row->addWidget(view);
        stack->addLayout(row);
        connect(view,&QPushButton::clicked,this,[this,gid]{chooseGroup(gid);go(Overview);});
        connect(edit,&QPushButton::clicked,this,[this,gid]{
            chooseGroup(gid);
            if(Configs::dataManager->settingsRepo->current_group==gid)ui->actionEdit_Group->trigger();
        });
        auto *meta=new QHBoxLayout;
        auto &info=group->sub_info;
        auto date=[](qint64 secs,const QString &fmt) {return QDateTime::fromSecsSinceEpoch(secs).toString(fmt);};
        if(group->url.isEmpty()) {
            meta->addWidget(label(text("Local group","本地分组"),"caption"));
        } else {
            const bool known=info.valid && info.has_quota;
            meta->addWidget(label(known ? text("Used   %1","已用   %1").arg(QuotaUsage(info.used(),info.total))
                                        : text("Quota unavailable","未提供流量信息"),"detail"));
            if(known && info.total>0) {
                meta->addSpacing(6);
                meta->addWidget(label(QString::number(qRound(info.percentUsed()))+"%","accent"));
            }
            meta->addStretch();
            if(info.expire>0)
                meta->addWidget(label(text("Expires   %1","到期   %1").arg(date(info.expire,"yyyy.MM.dd")),info.isExpired()?"error":"caption"));
            if (known && info.total>0) {
                auto *usage=new QProgressBar;
                usage->setObjectName("quota");usage->setFixedHeight(6);
                usage->setRange(0,1000);usage->setTextVisible(false);
                usage->setValue(qRound(info.percentUsed()*10));
                stack->addLayout(meta);meta=new QHBoxLayout;
                stack->addWidget(usage);
            }
            if(group->sub_last_update>0) {
                auto *stamp=label(text("Updated   %1","上次更新   %1").arg(date(group->sub_last_update,"MM.dd  HH:mm")),"caption");
                stamp->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
                meta->addWidget(stamp,1);
            } else meta->addStretch();
            auto *refresh=button(text("Refresh","更新订阅"),"subUpdate","flat","sync");
            meta->addWidget(refresh);
            connect(refresh,&QPushButton::clicked,this,[this,gid,gname = group->name] {
                chooseGroup(gid);
                if(Configs::dataManager->settingsRepo->current_group==gid) {
                    showToast(text("Refreshing \"%1\"…", "正在更新订阅「%1」…").arg(gname));
                    ui->menu_update_subscription->trigger();
                }
            });
        }
        stack->addLayout(meta);
        layout->addWidget(tile);
    }
    layout->addStretch();
    const int scroll=subscriptions->verticalScrollBar()->value();
    if (auto *old=subscriptions->takeWidget())old->deleteLater();
    subscriptions->setWidget(inner);
    subscriptions->verticalScrollBar()->setValue(scroll);
    for(auto *b:inner->findChildren<QPushButton*>()) {
        auto icon=b->property("glyph").toString();
        if(!icon.isEmpty())b->setIcon(symbol(icon,QColor(dark?"#92bafa":"#2d60ce"),Qt::white));
    }
}

void DesktopShell::syncNameFilter(const QString &value) {
    if (!searchBox || searchBox->text() == value) return;
    const QSignalBlocker block(searchBox);
    searchBox->setText(value);
}

void DesktopShell::showToast(const QString &message) {
    if (!toast || message.trimmed().isEmpty()) return;
    toast->setText(message);
    toast->show();
    QTimer::singleShot(4200, toast, [t = QPointer<QLabel>(toast), message] {
        if (t && t->text() == message) t->hide();
    });
}

void DesktopShell::openQuickImport() {
    QDialog dialog(this);
    dialog.setObjectName("quickImportDialog");
    dialog.setWindowTitle(text("Quick Import", "快速导入"));
    dialog.resize(620, 440);

    auto *layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(22, 20, 22, 18);
    layout->setSpacing(12);
    layout->addWidget(label(text("Quick Import", "快速导入"), "heading"));
    auto *desc = label(text("Paste a subscription URL, node share links, Base64 text, Clash YAML, or sing-box JSON.",
                            "支持粘贴订阅链接、单条或多条节点链接、Base64 文本、Clash YAML 或 sing-box JSON。"), "caption");
    desc->setWordWrap(true);
    layout->addWidget(desc);

    auto *toolsRow = new QHBoxLayout;
    auto *pasteBtn = button(text("Paste clipboard", "从剪贴板粘贴"), "qiPaste", "secondary");
    auto *fileBtn = button(text("Choose local file...", "选择本地文件..."), "qiFile", "light", "folder");
    auto *clearBtn = button(text("Clear", "清空"), "qiClear", "flat");
    toolsRow->addWidget(pasteBtn);
    toolsRow->addWidget(fileBtn);
    toolsRow->addStretch();
    toolsRow->addWidget(clearBtn);
    layout->addLayout(toolsRow);

    auto *editor = new QPlainTextEdit;
    editor->setObjectName("qiEditor");
    editor->setPlaceholderText(text("https://example.com/sub...\nvless://...\nvmess://...\nhysteria2://...",
                                    "https://example.com/sub...\nvless://...\nvmess://...\nhysteria2://..."));
    editor->setTabChangesFocus(true);
    layout->addWidget(editor, 1);

    auto *detect = label(text("Waiting for input…", "等待输入…"), "detail");
    detect->setObjectName("qiDetect");
    detect->setWordWrap(true);
    layout->addWidget(detect);

    auto *targetRow = new QHBoxLayout;
    targetRow->setSpacing(10);
    targetRow->addWidget(label(text("Import as", "导入方式"), "caption"));
    auto *mode = new QComboBox;
    mode->setObjectName("qiMode");
    mode->addItem(text("New subscription group (auto-update)", "新建订阅分组（推荐，可自动更新）"), "new_sub");
    mode->addItem(text("Add nodes to current group", "导入节点到当前分组"), "current_group");
    targetRow->addWidget(mode, 1);
    auto *groupName = new QLineEdit;
    groupName->setObjectName("qiGroupName");
    groupName->setPlaceholderText(text("Optional group name", "分组名称（可选，默认取域名）"));
    targetRow->addWidget(groupName, 1);
    layout->addLayout(targetRow);

    const auto analyze = [&] {
        const QString raw = editor->toPlainText().trimmed();
        if (raw.isEmpty()) {
            detect->setText(text("Waiting for input…", "等待输入…"));
            groupName->setVisible(false);
            return;
        }
        const bool oneLine = !raw.contains('\n');
        const auto wrapped = Subscription::UnwrapSubscriptionLink(raw);
        if (!wrapped.none()) {
            if (!wrapped.refusal.isEmpty()) detect->setText(wrapped.refusal);
            else {
                detect->setText(text("Detected: Wrapped subscription URL (%1)", "已识别：订阅链接（%1）").arg(QUrl(wrapped.url).host()));
                if (groupName->text().isEmpty() && !wrapped.name.isEmpty()) groupName->setText(wrapped.name);
            }
            mode->setCurrentIndex(0);
            groupName->setVisible(true);
            return;
        }
        if (oneLine && (raw.startsWith("http://", Qt::CaseInsensitive) || raw.startsWith("https://", Qt::CaseInsensitive))) {
            detect->setText(text("Detected: Subscription URL (%1)", "已识别：订阅链接（%1）").arg(QUrl(raw).host()));
            mode->setCurrentIndex(0);
            groupName->setVisible(mode->currentData().toString() == "new_sub");
            return;
        }
        if (!oneLine) {
            QStringList lines;
            for (const auto &line : raw.split('\n', Qt::SkipEmptyParts)) {
                const QString trimmed = line.trimmed();
                if (!trimmed.isEmpty()) lines << trimmed;
            }
            const bool allUrls = lines.size() > 1 && std::all_of(lines.cbegin(), lines.cend(), [](const QString &l) {
                return l.startsWith("http://", Qt::CaseInsensitive) || l.startsWith("https://", Qt::CaseInsensitive);
            });
            if (allUrls) {
                detect->setText(text("Detected: %1 subscription URLs", "已识别：%1 条订阅链接").arg(lines.size()));
                mode->setCurrentIndex(0);
                groupName->setVisible(false);
                return;
            }
        }
        if (raw.startsWith('{') || raw.startsWith('[')) {
            detect->setText(text("Detected: sing-box JSON configuration", "已识别：sing-box JSON 配置"));
            mode->setCurrentIndex(1);
            groupName->setVisible(false);
            return;
        }
        if (raw.contains("proxies:") && raw.contains("type:")) {
            detect->setText(text("Detected: Clash YAML configuration", "已识别：Clash YAML 配置"));
            mode->setCurrentIndex(1);
            groupName->setVisible(false);
            return;
        }
        static const QRegularExpression linkRe(R"([a-zA-Z][a-zA-Z0-9+.-]*://\S+)");
        int count = 0;
        auto it = linkRe.globalMatch(raw);
        while (it.hasNext()) { it.next(); ++count; }
        if (count > 0) {
            detect->setText(text("Detected: %1 share link(s)", "已识别：%1 条节点分享链接").arg(count));
        } else {
            detect->setText(text("Detected: Raw text / Base64 subscription content", "已识别：文本 / Base64 订阅内容"));
        }
        mode->setCurrentIndex(1);
        groupName->setVisible(false);
    };

    connect(editor, &QPlainTextEdit::textChanged, &dialog, analyze);
    connect(mode, &QComboBox::currentIndexChanged, &dialog, [&] {
        groupName->setVisible(mode->currentData().toString() == "new_sub");
    });
    connect(pasteBtn, &QPushButton::clicked, &dialog, [&] {
        editor->setPlainText(QApplication::clipboard()->text().trimmed());
    });
    connect(clearBtn, &QPushButton::clicked, &dialog, [&] {
        editor->clear();
        groupName->clear();
    });
    connect(fileBtn, &QPushButton::clicked, &dialog, [&] {
        dialog.reject();
        ui->actionAdd_profile_from_File->trigger();
    });

    auto *buttons = new QHBoxLayout;
    buttons->addWidget(label(text("Ctrl+Enter to import", "按 Ctrl+Enter 立即导入"), "caption"));
    buttons->addStretch();
    auto *cancel = button(text("Cancel", "取消"), "qiCancel", "light");
    auto *submit = button(text("Import now", "立即导入"), "qiConfirm", "primary");
    buttons->addWidget(cancel);
    buttons->addWidget(submit);
    layout->addLayout(buttons);

    connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    connect(submit, &QPushButton::clicked, &dialog, &QDialog::accept);
    auto *shortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Return), &dialog);
    connect(shortcut, &QShortcut::activated, &dialog, &QDialog::accept);
    auto *shortcutEnter = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Enter), &dialog);
    connect(shortcutEnter, &QShortcut::activated, &dialog, &QDialog::accept);

    // Pre-fill automatically if clipboard already holds something useful.
    if (const QString clip = QApplication::clipboard()->text().trimmed(); !clip.isEmpty() && clip.size() < 256 * 1024) {
        if (clip.contains("://") || clip.contains("proxies:") || clip.startsWith('{')) {
            editor->setPlainText(clip);
            editor->selectAll();
        }
    }
    analyze();
    editor->setFocus();

    if (dialog.exec() != QDialog::Accepted) return;
    const QString content = editor->toPlainText().trimmed();
    if (content.isEmpty()) return;

    const int gid = Configs::dataManager->settingsRepo->current_group;
    const bool oneLine = !content.contains('\n');
    const auto wrapped = Subscription::UnwrapSubscriptionLink(content);
    if (!wrapped.none()) {
        if (!wrapped.refusal.isEmpty()) {
            QMessageBox::warning(this, text("Quick Import", "快速导入"), wrapped.refusal);
            return;
        }
        const QString name = groupName->text().trimmed().isEmpty() ? wrapped.name : groupName->text().trimmed();
        Subscription::updater()->SubscribeUrl(wrapped.url, name, true);
        showToast(text("Adding subscription and fetching nodes…", "正在创建订阅分组并拉取节点…"));
        return;
    }
    if (oneLine && (content.startsWith("http://", Qt::CaseInsensitive) || content.startsWith("https://", Qt::CaseInsensitive))) {
        if (mode->currentData().toString() == "new_sub") {
            const QString name = groupName->text().trimmed().isEmpty() ? QUrl(content).host() : groupName->text().trimmed();
            Subscription::updater()->SubscribeUrl(content, name, true);
            showToast(text("Adding subscription and fetching nodes…", "正在创建订阅分组并拉取节点…"));
        } else {
            Subscription::updater()->ImportUrl(gid, content);
            showToast(text("Importing nodes from URL…", "正在从链接导入节点…"));
        }
        return;
    }
    if (!oneLine) {
        QStringList lines;
        for (const auto &line : content.split('\n', Qt::SkipEmptyParts)) {
            const QString trimmed = line.trimmed();
            if (!trimmed.isEmpty()) lines << trimmed;
        }
        const bool allUrls = lines.size() > 1 && std::all_of(lines.cbegin(), lines.cend(), [](const QString &l) {
            return l.startsWith("http://", Qt::CaseInsensitive) || l.startsWith("https://", Qt::CaseInsensitive);
        });
        if (allUrls) {
            const bool newSub = mode->currentData().toString() == "new_sub";
            for (const QString &u : lines) {
                if (newSub) Subscription::updater()->SubscribeUrl(u, {}, true);
                else Subscription::updater()->ImportUrl(gid, u);
            }
            showToast(newSub
                ? text("Adding %1 subscriptions and fetching nodes…", "正在创建 %1 个订阅分组并拉取节点…").arg(lines.size())
                : text("Importing nodes from %1 URLs…", "正在从 %1 条链接导入节点…").arg(lines.size()));
            return;
        }
    }
    host->import_or_handle_deeplink(content, gid);
    showToast(text("Importing profiles…", "正在解析并导入节点…"));
}

void DesktopShell::importMobile() {
    const auto title = text("Import from OwnBox mobile", "从 OwnBox 手机端导入");
    const auto busy = [&] {
        if (!Engine::IsBeingEdited(Engine::EditTarget::Routes) &&
            !Engine::IsBeingEdited(Engine::EditTarget::Group) &&
            !Engine::IsBeingEdited(Engine::EditTarget::Settings)) return false;
        QMessageBox::information(this, title, text("Close open group, routing and settings editors first.",
                                                   "请先关闭分组、路由和设置编辑窗口。"));
        return true;
    };
    if (busy()) return;
    const auto path = QFileDialog::getOpenFileName(this, title, {}, text("OwnBox backup (*.json *.zip)", "OwnBox 备份 (*.json *.zip)"));
    if (path.isEmpty()) return;
    Configs::MobileBackup backup(GuiStartup::TranslationLocale().startsWith("zh"));
    auto run = [&](const QString &message, auto work) {
        QProgressDialog progress(message, {}, 0, 0, this);
        progress.setWindowTitle(title);
        progress.setWindowModality(Qt::ApplicationModal);
        progress.setCancelButton(nullptr);
        progress.setMinimumDuration(300);
        progress.setValue(0);
        QEventLoop loop;
        bool succeeded = false;
        auto thread = std::unique_ptr<QThread>(QThread::create([&] {
            try { succeeded = work(); } catch (...) { succeeded = false; }
        }));
        connect(thread.get(), &QThread::finished, &loop, &QEventLoop::quit, Qt::QueuedConnection);
        thread->start();
        loop.exec(QEventLoop::ExcludeUserInputEvents);
        thread->wait();
        progress.reset();
        if (!succeeded) {
            QMessageBox error(QMessageBox::Warning, title, backup.error().isEmpty()
                ? text("Could not read or save this backup. Check the file and available space (32 MB maximum).",
                       "无法读取或保存备份，请检查文件和可用空间。备份上限为 32 MB。")
                : backup.error(), QMessageBox::Ok, this);
            error.setTextFormat(Qt::PlainText);
            error.exec();
        }
        return succeeded;
    };
    if (!run(text("Reading backup…", "正在读取备份…"), [&] {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly) || file.size() > Configs::MobileBackup::MaxBytes) return false;
        const auto data = file.read(Configs::MobileBackup::MaxBytes + 1);
        return file.error() == QFile::NoError && backup.read(data);
    })) return;

    QDialog preview(this);
    preview.setObjectName("mobilePreview");
    preview.setWindowTitle(title);
    preview.resize(584, 580);
    auto *layout = new QVBoxLayout(&preview);
    layout->setContentsMargins(22, 20, 22, 18);
    layout->setSpacing(12);
    layout->addWidget(label(text("Import preview", "导入预览"), "heading"));
    layout->addWidget(label(backup.summary(), "accent"));
    auto *panel = card("mobileContents");
    auto *box = new QVBoxLayout(panel);
    auto *details = new QPlainTextEdit(backup.details());
    details->setObjectName("mobileDetails");
    details->setReadOnly(true);
    details->setFrameShape(QFrame::NoFrame);
    details->setTabChangesFocus(true);
    box->addWidget(details);
    layout->addWidget(panel, 1);
    auto *note = label(text("Adds new items only. Existing groups and the active route are preserved.",
                            "仅追加新内容，保留已有分组和当前路由。"), "caption");
    note->setWordWrap(true);
    layout->addWidget(note);
    auto *row = new QHBoxLayout;
    if (backup.hasWarnings()) row->addWidget(label(text("Compatible items only", "仅导入兼容项"), "status"));
    row->addStretch();
    auto *cancel = button(text("Cancel", "取消"), "mobileCancel", "light");
    auto *ok = button(text("Append", "确认追加"), "mobileConfirm", "primary");
    cancel->setDefault(true);
    cancel->setFocus();
    row->addWidget(cancel);
    row->addWidget(ok);
    layout->addLayout(row);
    connect(cancel, &QPushButton::clicked, &preview, &QDialog::reject);
    connect(ok, &QPushButton::clicked, &preview, &QDialog::accept);
    if (preview.exec() != QDialog::Accepted || busy()) return;
    if (!run(text("Importing…", "正在导入…"), [&] { return backup.commit(); })) return;
    host->refresh_groups();
    syncGroups();
    QMessageBox::information(this, title, text("Imported successfully\n", "已导入\n") + backup.summary());
}


void DesktopShell::applyColors() {
    dark=themeManager()->tokens.surface.lightness()<128;
    const DesktopColors colors{dark};
    const QString accent=colors.accent(), soft=colors.secondary();
    QString sheet=QStringLiteral(R"QSS(
#desktop, #deskPages, #deskOverview, #deskSubscriptions, #deskSubscriptions > QWidget > QWidget, #subBody {
    background: @bg; border:none;
}
#mobilePreview {background:@bg;}
#mobileDetails {color:@fg; background:@panel; font-size:14px; border:0; padding:5px;}
#quickImportDialog {background:@bg;}
#qiEditor {color:@fg; background:@panel; border:1px solid @edge; border-radius:10px; padding:10px; font-size:13px;}
#qiEditor:focus {border-color:@accent;}
#deskSearch {color:@fg; background:@panel; border:1px solid @edge; border-radius:8px; padding:0 10px; font-size:13px;}
#deskSearch:focus {border-color:@accent;}
#deskToast {background:@active; border:1px solid @edge; border-radius:10px; color:@accent; font-size:13px; font-weight:600;}
#deskRail {background:@panel; border:none; border-right:1px solid @edge;}
#railRule {background:@edge; border:none;}
QFrame[tile="true"] {background:@panel;border:1px solid @edge;border-radius:17px;}
QLabel[ink] {border:0;background:transparent;color:@fg;padding:0;}
QLabel[ink="brand"] {font-size:22px;font-weight:700;letter-spacing:-0.6px;}
QLabel[ink="heading"] {font-size:23px;font-weight:700;}
QLabel[ink="section"] {font-size:17px;font-weight:600;}
QLabel[ink="profile"] {font-size:26px;font-weight:700;letter-spacing:0px;}
QLabel[ink="caption"] {font-size:13px;color:@soft;}
QLabel[ink="detail"] {font-size:14px;color:@soft;}
QLabel[ink="rate"] {font-size:12px;color:@soft;padding:8px;}
QLabel[ink="status"] {font-size:14px;color:@accent;font-weight:600;}
QLabel[ink="accent"] {font-size:14px;color:@accent;font-weight:600;}
QLabel[ink="error"] {color:#ec5e61;}
QPushButton[kind] {border:1px solid @edge;background:@panel;color:@fg;border-radius:10px;
    font-size:14px;font-weight:500;padding:0 14px;min-height:36px;}
QPushButton[kind]:hover {background:@hover;border-color:#94b4ee;}
QPushButton[kind]:pressed {background:@active;border-color:#4c84f2;}
QPushButton[kind="nav"] {padding:0 14px;border:1px solid transparent;text-align:left;border-radius:11px;
    font-weight:500;color:@soft;font-size:15px;background:transparent;}
QPushButton[kind="nav"]:hover {background:@hover;color:@fg;}
QPushButton[kind="nav"]:checked {background:@active;color:@accent;font-weight:600;}
QPushButton[kind="nav"][mini="true"] {padding:0;text-align:center;}
QPushButton[kind="primary"] {color:#fff;background:#306cf1;border:1px solid #306cf1;padding:0 18px;}
QPushButton[kind="primary"]:hover {background:#225bd7;border-color:#225bd7;}
QPushButton[kind="primary"]:pressed {background:#194dbd;}
QPushButton[kind="primary"]:disabled {color:#f4f8ff;background:#8ba3ca;border-color:#8ba3ca;}
QPushButton[kind="light"], QPushButton[kind="flat"], QPushButton[kind="secondary"] {
    font-size:13px;border:1px solid transparent;min-height:31px;background:@band;color:@soft;padding:0 12px;border-radius:8px;
}
QPushButton[kind="flat"] {background:transparent;color:@accent;padding:0 2px;min-height:23px;}
QPushButton[kind="secondary"] {background:@active;color:@accent;}
QPushButton[kind="secondary"]:disabled {background:@band;color:@soft;}
QPushButton[kind="light"]:hover, QPushButton[kind="flat"]:hover, QPushButton[kind="secondary"]:hover {color:@accent;background:@hover;}
QPushButton#deskTheme {padding:0;}
QPushButton#deskPower {font-weight:600;font-size:15px;border-radius:11px;}
#deskGroups {background:transparent;border:none;}
#deskGroups::tab {border:none;padding:8px 13px;margin-right:3px;background:transparent;border-radius:9px;color:@soft;font-size:14px;}
#deskGroups::tab:hover {background:@hover;}
#deskGroups::tab:selected {background:@active;color:@accent;font-weight:600;}
#deskTable, #deskTable QHeaderView {background:@panel;border:0;color:@fg;font-size:14px;outline:0;}
#deskTable QHeaderView::section {border:0;border-right:1px solid @edge;background:@band;color:@soft;padding:0 12px;font-size:13px;font-weight:500;}
#deskTable QHeaderView::section:first {padding-left:42px;}
#deskTable QHeaderView::section:hover {color:@accent;}
#desktop QScrollBar:vertical {width:9px;background:transparent;margin:0;}
#desktop QScrollBar::handle:vertical {background:@edge;border-radius:4px;min-height:32px;}
#desktop QScrollBar::handle:vertical:hover {background:@soft;}
#desktop QScrollBar::add-line:vertical,#desktop QScrollBar::sub-line:vertical {height:0;}
#desktop QScrollBar::add-page:vertical,#desktop QScrollBar::sub-page:vertical {background:transparent;}
QProgressBar#quota {background:@edge;border:0;border-radius:3px;}
QProgressBar#quota::chunk {background:#427cf3;border-radius:3px;}
QWidget#centralwidget {border:1px solid @edge;border-radius:16px;background:@panel;}
#centralwidget #RuntimeStatsWidget, #centralwidget #runtime_tab, #centralwidget #down_tab, #centralwidget #stats_widget, #centralwidget #tabWidget {background:@panel;}
#RuntimeStatsWidget QGroupBox {background:@band; border:1px solid @edge; border-radius:12px; margin-top:10px; padding:19px 10px 8px 10px; color:@accent; font-weight:600;}
#RuntimeStatsWidget QGroupBox::title {subcontrol-origin:margin; subcontrol-position:top left; left:14px; top:0; padding:0 6px; background:@panel;}
#centralwidget #profilesTableView {selection-background-color:@active;selection-color:@accent; font-size:14px; outline:0;}
#centralwidget #profilesTableView QHeaderView::section {padding:7px 4px; border-right:1px solid @edge; color:@soft; font-size:13px; background:@band;}
#centralwidget #profilesTableView QLineEdit {border:1px solid @edge; padding:2px 4px; background:@panel;color:@fg; border-radius:4px;}
#centralwidget #profilesTableView QLineEdit:focus {border-color:@accent;}
#centralwidget QTabWidget::pane {border:none; background:@panel;}
#centralwidget QTabBar::tab {color:@soft;background:transparent;border:none;border-radius:8px;margin:4px 2px;padding:7px 13px;}
#centralwidget QTabBar::tab:selected {color:@accent;font-weight:600;background:@active;}
#centralwidget QTabBar::tab:hover:!selected {background:@hover;}
#centralwidget QTableView, #centralwidget QTreeView, #masterLogBrowser {
    background:@panel;alternate-background-color:@band;color:@fg;gridline-color:@edge;border:none;
}
#centralwidget QHeaderView::section {border:0;background:@band;color:@soft;padding:5px;}
#centralwidget QTableView::item:selected, #centralwidget QTreeView::item:selected {background:@active;color:@accent;}
#centralwidget QTableView::item:hover:!selected, #centralwidget QTreeView::item:hover:!selected {background:@hover;}
#centralwidget QSplitter::handle {background:@bg;height:6px;}
#centralwidget QToolButton {border:1px solid transparent;background:transparent;border-radius:8px;color:@fg;}
#centralwidget QToolButton:hover {background:@hover;border:1px solid @edge;}
#centralwidget QToolButton:checked {background:@active;}
#centralwidget QCheckBox,#centralwidget QLabel {color:@fg;background:transparent;}
)QSS");
    setStyleSheet(colors.apply(sheet));
    theme->setProperty("glyph",dark?"sun":"moon");
    theme->setToolTip(dark?text("Use light theme","切换至浅色"):text("Use dark theme","切换至深色"));
    theme->setAccessibleName(theme->toolTip());
    for (auto *b: findChildren<QPushButton*>()) {
        const auto glyph=b->property("glyph").toString();
        if(glyph.isEmpty())continue;
        const auto kind=b->property("kind").toString();
        b->setIcon(symbol(glyph,QColor(kind=="primary"?"#ffffff":kind=="flat" || kind=="secondary"?accent:soft),QColor(accent)));
    }
    for(QWidget *part:{home->findChild<QWidget*>("deskScene"),static_cast<QWidget*>(proxy),
                      static_cast<QWidget*>(tun),static_cast<QWidget*>(table)}) {
        part->setProperty("night",dark);
        part->update();
    }
    ui->profilesTableView->verticalHeader()->setDefaultSectionSize(qMax(42,fontMetrics().height()+14));
    ui->profilesTableView->setShowGrid(false);
    table->viewport()->update();
    fitWindow();
}

void DesktopShell::fitWindow() {
    if(!home)return;
    compact=width()<990;
    const bool tight=height()<718;
    rail->setFixedWidth(compact ? 76 : (GuiStartup::TranslationLocale().startsWith("zh") ? 188 : 208));
    body->setContentsMargins(compact?16:26,tight?14:23,compact?16:26,tight?14:23);
    body->setSpacing(tight?12:19);
    wordmark->setVisible(!compact);version->setVisible(!compact);
    manage->setText(compact ? QString() : manage->accessibleName());
    rate->setVisible(!compact && !rate->text().isEmpty());
    for(auto *b:rail->findChildren<QPushButton*>()){
        b->setText(compact ? QString() : QStringLiteral("  ")+b->property("fullText").toString());
        if(b->property("mini").toBool()!=compact) {
            b->setProperty("mini",compact);b->style()->unpolish(b);b->style()->polish(b);
        }
    }
    home->findChild<QWidget*>("deskScene")->setFixedHeight(tight?182:205);
    home->findChild<QWidget*>("deskModes")->setMinimumWidth(compact?208:250);
    if (searchBox) searchBox->setVisible(!compact);
    table->verticalHeader()->setDefaultSectionSize(tight?39:48);
    fitQuickColumns();
}

void DesktopShell::fitQuickColumns() {
    if (quickWidthsEdited || adjustingQuickWidths) return;
    adjustingQuickWidths=true;
    const int w=width()-rail->width()-body->contentsMargins().left()*2-46;
    table->setColumnHidden(Model::ColSpeed,w<704);
    table->setColumnHidden(Model::ColExitIP,w<540);
    table->setColumnWidth(Model::ColType,w<794?128:148);
    table->setColumnWidth(Model::ColExitIP,w<794?149:168);
    table->setColumnWidth(Model::ColSpeed,w<794?138:147);
    table->setColumnWidth(Model::ColLatency,114);
    const int others=table->columnWidth(Model::ColType)+table->columnWidth(Model::ColExitIP)
        +table->columnWidth(Model::ColSpeed)+table->columnWidth(Model::ColLatency);
    table->setColumnWidth(Model::ColName,qMax(180,w-others));
    adjustingQuickWidths=false;
}

void DesktopShell::resizeEvent(QResizeEvent *e) {
    QWidget::resizeEvent(e);
    fitWindow();
}

bool DesktopShell::eventFilter(QObject *obj, QEvent *event) {
    if (obj == inbound && event->type() == QEvent::MouseButtonPress) {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() == Qt::RightButton) {
            host->on_menu_basic_settings_triggered();
            return true;
        }
        if (mouse->button() == Qt::LeftButton) {
            const auto &settings = Configs::dataManager->settingsRepo;
            if (settings->disable_mixed_inbound) {
                host->on_menu_basic_settings_triggered();
                return true;
            }
            QString hostAddr = settings->inbound_address.trimmed();
            if (hostAddr.isEmpty() || hostAddr == QLatin1String("0.0.0.0") || hostAddr == QLatin1String("::")) {
                hostAddr = QStringLiteral("127.0.0.1");
            }
            const QString addr = QStringLiteral("http://%1:%2").arg(
                hostAddr.contains(':') ? QStringLiteral("[%1]").arg(hostAddr) : hostAddr,
                QString::number(settings->inbound_socks_port));
            QApplication::clipboard()->setText(addr);
            showToast(text("Copied proxy address: %1", "已复制本地代理地址：%1").arg(addr));
            return true;
        }
    }
    if (obj == groups && event->type() == QEvent::Wheel && groups->count() > 1) {
        const auto *wheel = static_cast<QWheelEvent *>(event);
        const int delta = wheel->angleDelta().y() != 0 ? wheel->angleDelta().y() : wheel->angleDelta().x();
        if (delta != 0) {
            const int step = delta > 0 ? -1 : 1;
            groups->setCurrentIndex(qBound(0, groups->currentIndex() + step, groups->count() - 1));
            return true;
        }
    }
    if (obj == searchBox && event->type() == QEvent::KeyPress) {
        const int key = static_cast<QKeyEvent *>(event)->key();
        if (key == Qt::Key_Escape) {
            searchBox->clear();
            table->setFocus();
            return true;
        }
        if (key == Qt::Key_Return || key == Qt::Key_Enter) {
            table->setFocus();
            if (table->model()->rowCount() > 0) table->selectRow(0);
            return true;
        }
    }
    return QWidget::eventFilter(obj, event);
}
