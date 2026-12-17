#ifndef MEDITRACK_MAINWINDOW_H
#define MEDITRACK_MAINWINDOW_H

#include <QMainWindow>
#include <string>

#include "pages.h"

class QDateEdit;
class QStackedWidget;
class QButtonGroup;

class MainWindow : public QMainWindow {
public:
    MainWindow();
    ~MainWindow();
    void goTo(int page);
    AppState& state() { return st; }
    void refreshAll();

protected:
    void closeEvent(QCloseEvent* e) override;

private:
    AppState st;
    std::string dataPath;
    std::string logPath;
    QString dataFolder;
    bool dirty = false;
    bool autosave = true;

    QStackedWidget* stack;
    QButtonGroup* nav;
    QDateEdit* dateEdit;
    QLabel* saveState;
    QPushButton* saveBtn;
    OverviewPage* overview;
    InventoryPage* inventory;
    DispensePage* dispense;
    HistoryPage* history;
    AuditPage* audit;

    void buildMenus();
    void loadSettings();
    void saveSettings();
    void onChanged();
    bool save();
    void setDirty(bool d);
    void loadSample();
    void openSettings();
    void backup();
    void restore();
};

#endif
