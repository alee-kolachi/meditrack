#include "mainwindow.h"
#include "dialogs.h"
#include "theme.h"

#include <QAction>
#include <QButtonGroup>
#include <QCloseEvent>
#include <QDateEdit>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QVBoxLayout>

enum { P_OVERVIEW, P_INVENTORY, P_DISPENSE, P_HISTORY, P_AUDIT };

MainWindow::MainWindow() {
    setWindowTitle("MediTrack");
    resize(1360, 820);
    setMinimumSize(1100, 680);

    dataFolder = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataFolder);
    dataPath = QDir(dataFolder).filePath("meditrack_data.txt").toStdString();
    logPath = QDir(dataFolder).filePath("meditrack_log.txt").toStdString();

    st.today = toDate(QDate::currentDate());
    loadSettings();
    st.changed = [this]() { onChanged(); };
    st.openDispense = [this](int id) {
        if (id <= 0) return;
        goTo(P_DISPENSE);
        dispense->preselect(id);
    };
    st.reveal = [this](int id) {
        goTo(P_INVENTORY);
        inventory->select(id);
    };

    // ---------------- sidebar ----------------
    QFrame* side = new QFrame;
    side->setObjectName("sidebar");
    side->setFixedWidth(216);
    QVBoxLayout* sv = new QVBoxLayout(side);
    sv->setContentsMargins(14, 20, 14, 16);
    sv->setSpacing(2);
    QLabel* brand = makeLabel("MediTrack", "brand");
    QLabel* brandSub = makeLabel(st.pharmacyName, "brandSub");
    brandSub->setWordWrap(true);
    sv->addWidget(brand);
    sv->addWidget(brandSub);
    sv->addSpacing(22);

    nav = new QButtonGroup(this);
    struct NavItem { const char* text; const char* key; };
    NavItem items[5] = { { "Overview", "1" }, { "Inventory", "2" }, { "Dispense", "3" }, { "History", "4" }, { "Audit", "5" } };
    for (int i = 0; i < 5; i++) {
        QPushButton* b = makeButton(items[i].text, "nav");
        b->setCheckable(true);
        b->setToolTip(QString("%1  (Ctrl+%2)").arg(items[i].text, items[i].key));
        nav->addButton(b, i);
        sv->addWidget(b);
    }
    sv->addStretch();

    sv->addWidget(makeLabel("WORKING DATE", "sideCaption"));
    sv->addSpacing(4);
    dateEdit = new QDateEdit(QDate::currentDate());
    dateEdit->setCalendarPopup(true);
    dateEdit->setDisplayFormat("dd MMM yyyy");
    dateEdit->setDateRange(QDate(1900, 1, 1), QDate(2200, 12, 31));
    dateEdit->setToolTip("All expiry checks and prices use this date.");
    sv->addWidget(dateEdit);
    QPushButton* todayBtn = makeButton("Back to today", "link");
    todayBtn->setStyleSheet("text-align:left; padding-left:0;");
    sv->addWidget(todayBtn);
    sv->addSpacing(14);
    sv->addWidget(makeRule());
    sv->addSpacing(10);
    QHBoxLayout* saveRow = new QHBoxLayout;
    saveState = makeLabel("", "saveState");
    saveBtn = makeButton("Save", "link");
    saveRow->addWidget(saveState, 1);
    saveRow->addWidget(saveBtn);
    sv->addLayout(saveRow);

    // ---------------- pages ----------------
    stack = new QStackedWidget;
    overview = new OverviewPage(st);
    inventory = new InventoryPage(st);
    dispense = new DispensePage(st);
    history = new HistoryPage(st);
    audit = new AuditPage(st);
    stack->addWidget(overview);
    stack->addWidget(inventory);
    stack->addWidget(dispense);
    stack->addWidget(history);
    stack->addWidget(audit);

    QWidget* central = new QWidget;
    QHBoxLayout* root = new QHBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(side);
    root->addWidget(stack, 1);
    setCentralWidget(central);

    connect(nav, QOverload<int>::of(&QButtonGroup::buttonClicked), this, [this](int id) { goTo(id); });
    connect(dateEdit, &QDateEdit::dateChanged, this, [this](const QDate& d) {
        st.today = toDate(d);
        refreshAll();
    });
    connect(todayBtn, &QPushButton::clicked, this, [this]() { dateEdit->setDate(QDate::currentDate()); });
    connect(saveBtn, &QPushButton::clicked, this, [this]() { save(); });

    buildMenus();

    // ---------------- load saved data ----------------
    if (QFileInfo::exists(QString::fromStdString(dataPath))) loadAll(dataPath, st.stock, st.metrics);
    loadLog(logPath, st.log);

    setDirty(false);
    refreshAll();
    goTo(st.stock.empty() ? P_INVENTORY : P_OVERVIEW);
}

MainWindow::~MainWindow() {
    freeAll(st.stock);   // delete every pointer before the program ends
}

void MainWindow::goTo(int page) {
    stack->setCurrentIndex(page);
    nav->button(page)->setChecked(true);
}

void MainWindow::refreshAll() {
    overview->refresh();
    inventory->refresh();
    dispense->refresh();
    history->refresh();
    audit->refresh();
}

// ------------------------------------------------------------
//  Menus & shortcuts
// ------------------------------------------------------------
void MainWindow::buildMenus() {
    QMenu* file = menuBar()->addMenu("File");
    QAction* aAdd = file->addAction("New batch...", this, [this]() { goTo(P_INVENTORY); inventory->addBatch(); });
    aAdd->setShortcut(QKeySequence::New);
    file->addSeparator();
    QAction* aSave = file->addAction("Save", this, [this]() { save(); });
    aSave->setShortcut(QKeySequence::Save);
    file->addAction("Back up data...", this, [this]() { backup(); });
    file->addAction("Restore from backup...", this, [this]() { restore(); });
    file->addSeparator();
    file->addAction("Export inventory (CSV)...", this, [this]() { inventory->exportCsv(); });
    file->addAction("Export history (CSV)...", this, [this]() { history->exportCsv(); });
    file->addAction("Export audit report (PDF)...", this, [this]() { audit->exportPdf(); });
    file->addSeparator();
    QAction* aSettings = file->addAction("Settings...", this, [this]() { openSettings(); });
    aSettings->setShortcut(QKeySequence::Preferences);
    aSettings->setMenuRole(QAction::PreferencesRole);

    QMenu* batch = menuBar()->addMenu("Batch");
    QAction* aDisp = batch->addAction("Dispense selected", this, [this]() {
        if (inventory->selectedId() > 0) st.openDispense(inventory->selectedId());
        else goTo(P_DISPENSE);
    });
    aDisp->setShortcut(QKeySequence("Ctrl+D"));
    QAction* aRestock = batch->addAction("Restock...", this, [this]() { inventory->restockSelected(); });
    aRestock->setShortcut(QKeySequence("Ctrl+R"));
    QAction* aEdit = batch->addAction("Edit selected...", this, [this]() { goTo(P_INVENTORY); inventory->editSelected(); });
    aEdit->setShortcut(QKeySequence("Ctrl+E"));
    batch->addAction("Remove selected...", this, [this]() { goTo(P_INVENTORY); inventory->removeSelected(); });
    batch->addSeparator();
    QAction* aFind = batch->addAction("Find in inventory", this, [this]() { goTo(P_INVENTORY); inventory->focusSearch(); });
    aFind->setShortcut(QKeySequence::Find);
    batch->addSeparator();
    batch->addAction("Write off expired stock...", this, [this]() { goTo(P_AUDIT); audit->writeOff(); });
    batch->addAction("Load sample data", this, [this]() { loadSample(); });

    QMenu* view = menuBar()->addMenu("View");
    const char* names[5] = { "Overview", "Inventory", "Dispense", "History", "Audit" };
    for (int i = 0; i < 5; i++) {
        QAction* a = view->addAction(names[i], this, [this, i]() { goTo(i); });
        a->setShortcut(QKeySequence(QString("Ctrl+%1").arg(i + 1)));
    }
}

// ------------------------------------------------------------
//  Settings & persistence
// ------------------------------------------------------------
void MainWindow::loadSettings() {
    QSettings s;
    st.pharmacyName = s.value("pharmacyName", "MediTrack Pharmacy").toString();
    setCurrency(s.value("currency", "Rs").toString());
    st.lowStock = s.value("lowStock", 20).toInt();
    autosave = s.value("autosave", true).toBool();
}

void MainWindow::saveSettings() {
    QSettings s;
    s.setValue("pharmacyName", st.pharmacyName);
    s.setValue("currency", currency());
    s.setValue("lowStock", st.lowStock);
    s.setValue("autosave", autosave);
}

void MainWindow::onChanged() {
    if (autosave) save();
    else setDirty(true);
    refreshAll();
}

bool MainWindow::save() {
    bool ok = saveAll(dataPath, st.stock, st.metrics) && saveLog(logPath, st.log);
    if (!ok) {
        QMessageBox::warning(this, "Save failed", "Could not write to\n" + dataFolder);
        setDirty(true);
        return false;
    }
    setDirty(false);
    return true;
}

void MainWindow::setDirty(bool d) {
    dirty = d;
    setWindowModified(d);
    setWindowTitle("MediTrack[*]");
    saveState->setText(d ? "Unsaved changes" : (autosave ? "Saved automatically" : "All changes saved"));
    saveState->setStyleSheet(d ? QString("color:%1;").arg(Theme::Warn) : QString());
    saveBtn->setVisible(d);
}

void MainWindow::loadSample() {
    int n = loadSampleData(st.stock, st.today);
    if (n == 0) {
        QMessageBox::information(this, "Sample data", "The sample batches are already in the inventory.");
        return;
    }
    for (int i = (int)st.stock.size() - n; i < (int)st.stock.size(); i++) {
        Medicine* m = st.stock[i];
        st.addLog("ADD", m, m->getQuantity(), m->getUnitCost(), m->getQuantity() * m->getUnitCost(), 0, "Sample data");
    }
    onChanged();
    goTo(P_OVERVIEW);
}

void MainWindow::openSettings() {
    Settings s { st.pharmacyName, currency(), st.lowStock, autosave };
    if (!runSettingsDialog(this, s, dataFolder)) return;
    st.pharmacyName = s.pharmacyName;
    setCurrency(s.currency);
    st.lowStock = s.lowStock;
    autosave = s.autosave;
    saveSettings();
    if (autosave && dirty) save();
    setDirty(dirty);
    QLabel* sub = findChild<QLabel*>("brandSub");
    if (sub) sub->setText(st.pharmacyName);
    refreshAll();
}

void MainWindow::backup() {
    QString dir = QFileDialog::getExistingDirectory(this, "Choose a folder for the backup");
    if (dir.isEmpty()) return;
    QString stamp = QDateTime::currentDateTime().toString("yyyy-MM-dd-HHmm");
    QString inv = QDir(dir).filePath("meditrack-backup-" + stamp + ".txt");
    QString lg = QDir(dir).filePath("meditrack-backup-" + stamp + "-log.txt");
    if (saveAll(inv.toStdString(), st.stock, st.metrics) && saveLog(lg.toStdString(), st.log))
        QMessageBox::information(this, "Backup", "Backup saved:\n" + inv);
    else
        QMessageBox::warning(this, "Backup", "Could not write the backup files.");
}

void MainWindow::restore() {
    QString path = QFileDialog::getOpenFileName(this, "Restore inventory backup", QString(), "MediTrack data (*.txt)");
    if (path.isEmpty()) return;
    if (QMessageBox::question(this, "Restore", "Replace the current inventory with this backup?") != QMessageBox::Yes)
        return;
    int n = loadAll(path.toStdString(), st.stock, st.metrics);
    if (n < 0) { QMessageBox::warning(this, "Restore", "Could not read that file."); return; }
    QString lg = path.left(path.size() - 4) + "-log.txt";
    if (QFileInfo::exists(lg)) loadLog(lg.toStdString(), st.log);
    onChanged();
    QMessageBox::information(this, "Restore", QString("Restored %1 batches.").arg(n));
}

void MainWindow::closeEvent(QCloseEvent* e) {
    if (!dirty) { e->accept(); return; }
    QMessageBox::StandardButton b = QMessageBox::question(this, "Unsaved changes",
        "Save your changes before closing?", QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
        QMessageBox::Save);
    if (b == QMessageBox::Cancel || (b == QMessageBox::Save && !save())) { e->ignore(); return; }
    e->accept();
}
