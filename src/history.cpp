#include "pages.h"
#include "dialogs.h"
#include "theme.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSet>
#include <QTableWidget>
#include <QTextStream>
#include <QVBoxLayout>
#include <sstream>

// ============================================================
//  History page (activity log)
// ============================================================
struct TypeInfo { const char* code; const char* label; const char* color; };
static const TypeInfo TYPES[] = {
    { "SALE", "Sale", "#2E7D4F" },
    { "BLOCKED", "Blocked sale", "#B3261E" },
    { "RESTOCK", "Restock", "#3D5A80" },
    { "ADD", "New batch", "#3D5A80" },
    { "EDIT", "Edited", "#6E6C66" },
    { "REMOVE", "Removed", "#6E6C66" },
    { "WRITEOFF", "Write-off", "#A15C07" },
};

static const TypeInfo* typeInfo(const std::string& code) {
    for (const TypeInfo& t : TYPES) if (code == t.code) return &t;
    return nullptr;
}

HistoryPage::HistoryPage(AppState& s) : Page(s) {
    QVBoxLayout* v = new QVBoxLayout(this);
    v->setContentsMargins(28, 24, 28, 20);
    v->setSpacing(16);
    QHBoxLayout* actions;
    v->addWidget(pageHeader("History", &sub, &actions));
    QPushButton* exportBtn = makeButton("Export CSV");
    actions->addWidget(exportBtn);

    QHBoxLayout* bar = new QHBoxLayout;
    bar->setSpacing(10);
    search = new QLineEdit;
    search->setPlaceholderText("Search item, batch, receipt or note");
    search->setClearButtonEnabled(true);
    bar->addWidget(search, 1);
    type = new QComboBox;
    type->addItem("All activity", "");
    for (const TypeInfo& t : TYPES) type->addItem(QString(t.label) + "s", t.code);
    type->setItemText(1, "Sales");
    type->setItemText(2, "Blocked sales");
    type->setItemText(3, "Restocks");
    type->setItemText(4, "New batches");
    type->setItemText(5, "Edits");
    type->setItemText(6, "Removals");
    type->setItemText(7, "Write-offs");
    bar->addWidget(type);
    period = new QComboBox;
    period->addItems({ "All time", "Working day", "Last 7 days", "Last 30 days" });
    bar->addWidget(period);
    v->addLayout(bar);

    QHBoxLayout* kpis = new QHBoxLayout;
    kpis->setSpacing(12);
    kSales = new Kpi("Receipts");
    kUnits = new Kpi("Units sold");
    kRevenue = new Kpi("Revenue");
    kProfit = new Kpi("Gross profit");
    for (Kpi* k : { kSales, kUnits, kRevenue, kProfit }) kpis->addWidget(k, 1);
    v->addLayout(kpis);

    QFrame* panel = makePanel();
    QVBoxLayout* pv = new QVBoxLayout(panel);
    pv->setContentsMargins(1, 1, 1, 1);
    table = new QTableWidget(0, 9);
    table->setHorizontalHeaderLabels({ "Date", "Time", "Activity", "Item", "Batch", "Qty", "Amount", "Receipt", "Note" });
    styleTable(table);
    table->setItemDelegateForColumn(2, new StatusDelegate(table));
    pv->addWidget(table);
    v->addWidget(panel, 1);

    connect(search, &QLineEdit::textChanged, this, [this]() { refresh(); });
    connect(type, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() { refresh(); });
    connect(period, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this]() { refresh(); });
    connect(exportBtn, &QPushButton::clicked, this, [this]() { exportCsv(); });
}

void HistoryPage::refresh() {
    QString want = type->currentData().toString();
    QString q = search->text().trimmed().toLower();
    int p = period->currentIndex();
    int todayN = st.today.toDays();

    table->setRowCount(0);
    QSet<int> receipts;
    long long units = 0;
    double revenue = 0, cost = 0;
    int shown = 0;

    for (int i = (int)st.log.size() - 1; i >= 0; i--) {       // newest first
        const LogEntry& e = st.log[i];
        int d = e.date.toDays();
        if (p == 1 && d != todayN) continue;
        if (p == 2 && (d > todayN || d <= todayN - 7)) continue;
        if (p == 3 && (d > todayN || d <= todayN - 30)) continue;
        if (!want.isEmpty() && qs(e.type) != want) continue;
        QString hay = qs(toLower(e.name + " " + e.batch + " " + e.note)) + " " + QString::number(e.receipt);
        if (!q.isEmpty() && !hay.contains(q)) continue;

        if (e.type == "SALE") {
            receipts.insert(e.receipt);
            units += e.qty;
            revenue += e.amount;
            cost += e.cost;
        }
        const TypeInfo* ti = typeInfo(e.type);
        int r = table->rowCount();
        table->insertRow(r);
        auto put = [&](int c, const QString& text, bool right = false) {
            QTableWidgetItem* it = new QTableWidgetItem(text);
            if (right) it->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            table->setItem(r, c, it);
            return it;
        };
        put(0, toQDate(e.date).toString("dd MMM yyyy"));
        QString time = qs(e.stamp).section(' ', 1);
        put(1, time)->setForeground(QColor(Theme::Muted));
        QTableWidgetItem* act = put(2, ti ? ti->label : qs(e.type));
        if (ti) act->setData(DotRole, QColor(ti->color));
        put(3, qs(e.name));
        put(4, qs(e.batch))->setForeground(QColor(Theme::Muted));
        put(5, e.qty == 0 ? QString() : QString::number(e.qty), true);
        put(6, e.amount == 0 ? QString() : fmtNum(e.amount), true);
        put(7, e.receipt ? "#" + QString::number(e.receipt) : QString())->setForeground(QColor(Theme::Muted));
        put(8, qs(e.note))->setForeground(QColor(Theme::Muted));
        shown++;
    }
    table->resizeColumnsToContents();
    for (int c = 0; c < 8; c++) table->setColumnWidth(c, table->columnWidth(c) + 6);
    if (table->columnWidth(3) > 220) table->setColumnWidth(3, 220);

    sub->setText(QString("%1 of %2 entries").arg(shown).arg(st.log.size()));
    kSales->set(fmtInt(receipts.size()), "In this view");
    kUnits->set(fmtInt(units), "In this view");
    kRevenue->set(fmtMoney(revenue), "In this view");
    kProfit->set(fmtMoney(revenue - cost), revenue > 0
        ? QString("%1% margin").arg(QString::number((revenue - cost) * 100 / revenue, 'f', 1))
        : QString("In this view"));
}

void HistoryPage::exportCsv() {
    QString path = QFileDialog::getSaveFileName(this, "Export history",
        "history-" + toQDate(st.today).toString("yyyy-MM-dd") + ".csv", "CSV files (*.csv)");
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Export", "Could not write the file.");
        return;
    }
    QTextStream out(&f);
    QStringList head;
    for (int c = 0; c < table->columnCount(); c++) head << table->horizontalHeaderItem(c)->text();
    out << head.join(",") << "\n";
    for (int r = 0; r < table->rowCount(); r++) {
        QStringList row;
        for (int c = 0; c < table->columnCount(); c++) {
            QString t = table->item(r, c) ? table->item(r, c)->text() : QString();
            t.remove(',');
            row << t;
        }
        out << row.join(",") << "\n";
    }
}

// ============================================================
//  Audit page (ExpiryAndLossAuditor friend-class report)
// ============================================================
AuditPage::AuditPage(AppState& s) : Page(s) {
    QVBoxLayout* v = new QVBoxLayout(this);
    v->setContentsMargins(28, 24, 28, 20);
    v->setSpacing(16);
    QHBoxLayout* actions;
    v->addWidget(pageHeader("Expiry & loss audit", &sub, &actions));
    QPushButton* copy = makeButton("Copy");
    QPushButton* pdf = makeButton("Export PDF");
    writeOffBtn = makeButton("Write off expired", "danger");
    actions->addWidget(copy);
    actions->addWidget(pdf);
    actions->addWidget(writeOffBtn);

    QFrame* panel = makePanel();
    QVBoxLayout* pv = new QVBoxLayout(panel);
    pv->setContentsMargins(22, 18, 22, 18);
    text = new QPlainTextEdit;
    text->setReadOnly(true);
    text->setLineWrapMode(QPlainTextEdit::NoWrap);
    QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    mono.setPointSize(12);
    text->setFont(mono);
    pv->addWidget(text);
    v->addWidget(panel, 1);

    connect(copy, &QPushButton::clicked, this, [this]() {
        QApplication::clipboard()->setText(text->toPlainText());
    });
    connect(pdf, &QPushButton::clicked, this, [this]() { exportPdf(); });
    connect(writeOffBtn, &QPushButton::clicked, this, [this]() { writeOff(); });
}

void AuditPage::refresh() {
    std::ostringstream out;
    st.auditor.report(out, st.stock, st.today, st.metrics.writtenOff);   // friend class
    text->setPlainText(qs(out.str()));
    int expired = 0;
    for (Medicine* m : st.stock) if (m->isExpired(st.today)) expired++;
    writeOffBtn->setEnabled(expired > 0);
    writeOffBtn->setText(expired > 0 ? QString("Write off %1 expired").arg(expired) : QString("Nothing to write off"));
    sub->setText("Generated by the ExpiryAndLossAuditor for " + toQDate(st.today).toString("d MMMM yyyy"));
}

void AuditPage::exportPdf() {
    ::exportPdf(this, "audit-" + toQDate(st.today).toString("yyyy-MM-dd") + ".pdf", text->toPlainText(), true);
}

void AuditPage::writeOff() {
    int count = 0;
    double loss = 0;
    for (Medicine* m : st.stock) {
        if (m->isExpired(st.today)) { count++; loss += m->getQuantity() * m->getUnitCost(); }
    }
    if (count == 0) return;
    QMessageBox box(this);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle("Write off expired stock");
    box.setText(QString("Write off %1 expired batch%2?").arg(count).arg(count == 1 ? "" : "es"));
    box.setInformativeText(QString("They will be removed from inventory and a loss of %1 (at cost) will be recorded.")
        .arg(fmtMoney(loss)));
    QPushButton* ok = box.addButton("Write off", QMessageBox::DestructiveRole);
    box.addButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() != ok) return;
    for (Medicine* m : st.stock) {
        if (m->isExpired(st.today))
            st.addLog("WRITEOFF", m, m->getQuantity(), m->getUnitCost(), m->getQuantity() * m->getUnitCost(), 0,
                "Expired " + m->getExpiry().toString());
    }
    int removed = 0;
    writeOffExpired(st.stock, st.today, st.metrics, removed);
    if (st.changed) st.changed();
}
