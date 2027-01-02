#pragma once

#include <QWidget>
#include <array>
#include <memory>

class MainWindow;
class DataView;
struct DataViewContent;
class QStackedWidget;
class QTableView;
class QTabBar;
class QFrame;
class QScrollArea;
class QLabel;
class QLineEdit;
class QMenu;
class QPushButton;
class QVBoxLayout;
namespace Ui { class MainWindow; }

class DesktopShell final : public QWidget {
public:
    DesktopShell(MainWindow *window, Ui::MainWindow *widgets);
    void syncStatus();
    void syncGroups();
    void setProgress(const DataViewContent &content);
    void showProfiles();
    QTableView *activeNodeTable() const;
    void updateRate(const QString &text);
    void showToast(const QString &message);
    void syncNameFilter(const QString &text);

protected:
    void resizeEvent(QResizeEvent *) override;
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    enum Page { Overview, Profiles, Subscriptions, Monitor };
    void go(Page next);
    void applyColors();
    void importMobile();
    void openQuickImport();
    void fitWindow();
    void buildRail();
    QWidget *buildOverview();
    void rebuildSubscriptions();
    void syncRows();
    void chooseGroup(int gid);
    void updateSelection();
    int switchTarget() const;
    void fitQuickColumns();

    MainWindow *host;
    Ui::MainWindow *ui;
    Page page = Overview;
    QFrame *rail = nullptr;
    QVBoxLayout *body = nullptr;
    QStackedWidget *pages = nullptr;
    QWidget *home = nullptr, *overviewPanel = nullptr;
    QFrame *quickList = nullptr;
    QPushButton *details = nullptr, *disconnectNode = nullptr;
    bool quickWidthsEdited = false, adjustingQuickWidths = false;
    QScrollArea *subscriptions = nullptr;
    QLabel *heading = nullptr, *wordmark = nullptr, *version = nullptr;
    QLabel *profile = nullptr, *status = nullptr, *detail = nullptr, *inbound = nullptr, *rate = nullptr;
    QLabel *empty = nullptr, *toast = nullptr;
    QMenu *importMenu = nullptr;
    QTabBar *groups = nullptr;
    QTableView *table = nullptr;
    QPushButton *power = nullptr, *proxy = nullptr, *tun = nullptr, *theme = nullptr;
    QPushButton *add = nullptr, *updateAll = nullptr, *manage = nullptr, *test = nullptr, *refreshGroup = nullptr;
    QPushButton *pingGroup = nullptr, *testCurrent = nullptr, *clearFilterBtn = nullptr;
    QLineEdit *searchBox = nullptr;
    DataView *progress = nullptr;
    std::array<QPushButton *, 4> navigation{};
    bool dark = false;
    bool compact = false;
};
