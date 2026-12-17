#include "pages.h"
#include "dialogs.h"
#include "theme.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QTableView>
#include <QTextStream>
#include <QVBoxLayout>

enum { C_ID, C_NAME, C_BATCH, C_TYPE, C_QTY, C_PRICE, C_NOW, C_EXP, C_STATUS, C_COUNT };
enum { StatusRole = Qt::UserRole + 20, LowRole, TypeRole, SearchRole };

// ------------------------------------------------------------
//  Filter for the inventory table (status / type / text)
// ------------------------------------------------------------
class InventoryFilter : public QSortFilterProxyModel {
public:
    QString text;
    int status = 0;     // 0 all, 1 in date, 2 expiring, 3 expired, 4 low stock
    QString type;
    void apply() { invalidateFilter(); }
protected:
    bool filterAcceptsRow(int row, const QModelIndex& parent) const override {
        QModelIndex i = sourceModel()->index(row, 0, parent);
        int s = i.data(StatusRole).toInt();
        bool low = i.data(LowRole).toBool();
        if (status == 1 && s != (int)Stat::Ok) return false;
        if (status == 2 && s != (int)Stat::Soon) return false;
        if (status == 3 && s != (int)Stat::Expired) return false;
        if (status == 4 && !low) return false;
        if (!type.isEmpty() && i.data(TypeRole).toString() != type) return false;
        if (!text.isEmpty() && !i.data(SearchRole).toString().contains(text)) return false;
        return true;
    }
};

static QStandardItem* cell(const QString& text, const QVariant& sortKey, bool right = false) {
    QStandardItem* it = new QStandardItem(text);
    it->setData(sortKey, SortRole);
    it->setEditable(false);
    if (right) it->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    return it;
}

InventoryPage::InventoryPage(AppState& s) : Page(s) {
    QVBoxLayout* v = new QVBoxLayout(this);
    v->setContentsMargins(28, 24, 28, 20);
    v->setSpacing(16);

    QHBoxLayout* actions;
    v->addWidget(pageHeader("Inventory", &sub, &actions));
    QPushButton* exportBtn = makeButton("Export CSV");
    QPushButton* restockBtn = makeButton("Restock...");
    QPushButton* addBtn = makeButton("Add batch", "primary");
    actions->addWidget(exportBtn);
    actions->addWidget(restockBtn);
    actions->addWidget(addBtn);

    // ---- filter bar ----
    QHBoxLayout* bar = new QHBoxLayout;
    bar->setSpacing(10);
    search = new QLineEdit;
    search->setPlaceholderText("Search name, batch or ID");
    search->setClearButtonEnabled(true);
    search->setMinimumWidth(240);
    bar->addWidget(search, 1);

    QFrame* segWrap = new QFrame;
    segWrap->setObjectName("segWrap");
    QHBoxLayout* seg = new QHBoxLayout(segWrap);
    seg->setContentsMargins(3, 3, 3, 3);
    seg->setSpacing(2);
    statusGroup = new QButtonGroup(this);
    const char* segs[5] = { "All", "In date", "Expiring", "Expired", "Low stock" };
    for (int i = 0; i < 5; i++) {
        QPushButton* b = makeButton(segs[i], "seg");
        b->setCheckable(true);
        if (i == 0) b->setChecked(true);
        statusGroup->addButton(b, i);
        seg->addWidget(b);
    }
    bar->addWidget(segWrap);

    typeFilter = new QComboBox;
    typeFilter->addItems({ "All types", "OTC", "Prescription", "Controlled", "Cold chain", "Vaccine" });
    bar->addWidget(typeFilter);
    v->addLayout(bar);

    // ---- table + inspector ----
    QHBoxLayout* body = new QHBoxLayout;
    body->setSpacing(14);

    QFrame* tablePanel = makePanel();
    QVBoxLayout* tp = new QVBoxLayout(tablePanel);
    tp->setContentsMargins(1, 1, 1, 1);
    tp->setSpacing(0);
    model = new QStandardItemModel(0, C_COUNT, this);
    model->setHorizontalHeaderLabels({ "ID", "Medicine", "Batch", "Type", "In stock", "Price",
        "Price today", "Expiry", "Status" });
    for (int c : { C_QTY, C_PRICE, C_NOW })
        model->horizontalHeaderItem(c)->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    proxy = new InventoryFilter;
    proxy->setParent(this);
    proxy->setSourceModel(model);
    proxy->setSortRole(SortRole);
    table = new QTableView;
    table->setModel(proxy);
    styleTable(table);
    table->setSortingEnabled(true);
    table->sortByColumn(C_ID, Qt::AscendingOrder);
    table->setItemDelegateForColumn(C_STATUS, new StatusDelegate(table));
    table->setContextMenuPolicy(Qt::CustomContextMenu);
    tp->addWidget(table, 1);
    countLbl = makeLabel("", "faint");
    countLbl->setContentsMargins(12, 8, 12, 8);
    tp->addWidget(makeRule());
    tp->addWidget(countLbl);
    body->addWidget(tablePanel, 1);

    // Inspector
    inspector = makePanel();
    inspector->setFixedWidth(290);
    QVBoxLayout* iv = new QVBoxLayout(inspector);
    iv->setContentsMargins(18, 18, 18, 18);

    inspEmpty = new QWidget;
    QVBoxLayout* ev = new QVBoxLayout(inspEmpty);
    ev->addStretch();
    QLabel* e1 = makeLabel("No batch selected", "h2");
    e1->setAlignment(Qt::AlignCenter);
    QLabel* e2 = makeLabel("Pick a row to see its details and actions.", "muted");
    e2->setAlignment(Qt::AlignCenter);
    e2->setWordWrap(true);
    ev->addWidget(e1);
    ev->addWidget(e2);
    ev->addStretch();
    iv->addWidget(inspEmpty);

    inspBody = new QWidget;
    QVBoxLayout* bv = new QVBoxLayout(inspBody);
    bv->setContentsMargins(0, 0, 0, 0);
    bv->setSpacing(10);
    iName = makeLabel("", "h2");
    iName->setStyleSheet("font-size:17px;");
    iName->setWordWrap(true);
    iMeta = makeLabel("", "muted");
    iStatus = makeLabel("");
    iStatus->setTextFormat(Qt::RichText);
    iNotice = makeLabel("", "notice");
    iNotice->setWordWrap(true);
    iFacts = makeLabel("");
    iFacts->setTextFormat(Qt::RichText);
    iDetails = makeLabel("");
    iDetails->setTextFormat(Qt::RichText);
    iDetails->setWordWrap(true);
    bv->addWidget(iName);
    bv->addWidget(iMeta);
    bv->addWidget(iStatus);
    bv->addWidget(iNotice);
    bv->addWidget(makeRule());
    bv->addWidget(iFacts);
    bv->addWidget(makeRule());
    bv->addWidget(iDetails);
    bv->addStretch();
    bDispense = makeButton("Dispense", "primary");
    QPushButton* bRestock = makeButton("Restock");
    QPushButton* bEdit = makeButton("Edit");
    QPushButton* bRemove = makeButton("Remove batch", "danger");
    bv->addWidget(bDispense);
    QHBoxLayout* row = new QHBoxLayout;
    row->setSpacing(8);
    row->addWidget(bRestock);
    row->addWidget(bEdit);
    bv->addLayout(row);
    bv->addWidget(bRemove);
    iv->addWidget(inspBody);
    body->addWidget(inspector);
    v->addLayout(body, 1);

    // ---- signals ----
    connect(search, &QLineEdit::textChanged, this, [this](const QString& t) {
        proxy->text = t.trimmed().toLower();
        proxy->apply();
        refresh();
    });
    connect(statusGroup, QOverload<int>::of(&QButtonGroup::buttonClicked), this, [this](int id) {
        proxy->status = id;
        proxy->apply();
        refresh();
    });
    connect(typeFilter, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int i) {
        proxy->type = i == 0 ? QString() : typeFilter->itemText(i);
        proxy->apply();
        refresh();
    });
    connect(table->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this]() { updateInspector(); });
    connect(table, &QTableView::doubleClicked, this, [this]() {
        if (selectedId() > 0 && st.openDispense) st.openDispense(selectedId());
    });
    connect(table, &QTableView::customContextMenuRequested, this, [this](const QPoint& p) {
        if (!table->indexAt(p).isValid()) return;
        QMenu menu(this);
        QAction* a1 = menu.addAction("Dispense");
        QAction* a2 = menu.addAction("Restock...");
        QAction* a3 = menu.addAction("Edit...");
        menu.addSeparator();
        QAction* a4 = menu.addAction("Remove batch...");
        QAction* c = menu.exec(table->viewport()->mapToGlobal(p));
        if (c == a1 && st.openDispense) st.openDispense(selectedId());
        else if (c == a2) restockSelected();
        else if (c == a3) editSelected();
        else if (c == a4) removeSelected();
    });
    connect(addBtn, &QPushButton::clicked, this, [this]() { addBatch(); });
    connect(restockBtn, &QPushButton::clicked, this, [this]() { restockSelected(); });
    connect(exportBtn, &QPushButton::clicked, this, [this]() { exportCsv(); });
    connect(bDispense, &QPushButton::clicked, this, [this]() { if (st.openDispense) st.openDispense(selectedId()); });
    connect(bRestock, &QPushButton::clicked, this, [this]() { restockSelected(); });
    connect(bEdit, &QPushButton::clicked, this, [this]() { editSelected(); });
    connect(bRemove, &QPushButton::clicked, this, [this]() { removeSelected(); });
}

void InventoryPage::refresh() {
    int keep = selectedId();
    int counts[5] = { 0, 0, 0, 0, 0 };
    double value = 0;

    model->removeRows(0, model->rowCount());
    for (Medicine* m : st.stock) {
        Stat s = statusOf(st, m);
        bool low = st.isLow(m);
        counts[0]++;
        counts[s == Stat::Ok ? 1 : s == Stat::Soon ? 2 : 3]++;
        if (low) counts[4]++;
        value += m->getQuantity() * m->getUnitCost();

        int days = m->daysLeft(st.today);
        double now = m->getCurrentPrice(st.today);
        QList<QStandardItem*> row;
        QStandardItem* idItem = cell(QString::number(m->getId()), m->getId(), true);
        idItem->setData((int)s, StatusRole);
        idItem->setData(low, LowRole);
        idItem->setData(shortType(m), TypeRole);
        idItem->setData(qs(toLower(m->getName() + " " + m->getBatch())) + " " + QString::number(m->getId()), SearchRole);
        idItem->setData(m->getId(), IdRole);
        idItem->setForeground(QColor(Theme::Faint));
        row << idItem;
        QStandardItem* name = cell(qs(m->getName()), qs(toLower(m->getName())));
        QFont bf = name->font();
        bf.setWeight(QFont::DemiBold);
        name->setFont(bf);
        row << name;
        row << cell(qs(m->getBatch()), qs(m->getBatch()));
        QStandardItem* type = cell(shortType(m), shortType(m));
        type->setForeground(QColor(Theme::Muted));
        row << type;
        QStandardItem* qty = cell(fmtInt(m->getQuantity()), m->getQuantity(), true);
        if (low) {
            qty->setForeground(QColor(Theme::Info));
            qty->setFont(bf);
            qty->setToolTip(QString("Low stock (at or below %1)").arg(st.lowStock));
        }
        row << qty;
        row << cell(fmtNum(m->getRetailPrice()), m->getRetailPrice(), true);
        QStandardItem* nowItem = cell(fmtNum(now), now, true);
        if (now < m->getRetailPrice()) {
            nowItem->setForeground(QColor(Theme::Warn));
            nowItem->setToolTip(QString("%1% clearance discount").arg(m->getDiscountPercent()));
        }
        row << nowItem;
        row << cell(qs(m->getExpiry().toString()), m->getExpiry().toDays());
        QString stText = s == Stat::Expired ? QString("Expired")
            : s == Stat::Soon ? QString("%1 day%2 left").arg(days).arg(days == 1 ? "" : "s")
            : QString("In date");
        QStandardItem* status = cell(stText, days);
        status->setData(statusColor(s), DotRole);
        row << status;
        model->appendRow(row);
    }

    const char* segs[5] = { "All", "In date", "Expiring", "Expired", "Low stock" };
    for (int i = 0; i < 5; i++)
        statusGroup->button(i)->setText(QString("%1  %2").arg(segs[i]).arg(counts[i]));

    sub->setText(QString("%1 batches  ·  %2 at cost").arg(st.stock.size()).arg(fmtMoney(value)));
    countLbl->setText(proxy->rowCount() == model->rowCount()
        ? QString("Showing all %1 batches").arg(model->rowCount())
        : QString("Showing %1 of %2 batches").arg(proxy->rowCount()).arg(model->rowCount()));

    QHeaderView* hh = table->horizontalHeader();
    hh->setStretchLastSection(false);
    for (int c = 0; c < C_COUNT; c++) hh->setSectionResizeMode(c, QHeaderView::ResizeToContents);
    hh->setSectionResizeMode(C_NAME, QHeaderView::Stretch);
    if (keep > 0) {
        for (int r = 0; r < proxy->rowCount(); r++)
            if (proxy->index(r, 0).data(IdRole).toInt() == keep) { table->selectRow(r); break; }
    }
    updateInspector();
}

void InventoryPage::select(int id) {
    for (int r = 0; r < proxy->rowCount(); r++) {
        if (proxy->index(r, 0).data(IdRole).toInt() == id) {
            table->selectRow(r);
            table->scrollTo(proxy->index(r, 0));
            return;
        }
    }
    // Not visible because of a filter: clear filters and try again once.
    if (!search->text().isEmpty() || proxy->status != 0 || !proxy->type.isEmpty()) {
        search->clear();
        statusGroup->button(0)->setChecked(true);
        typeFilter->setCurrentIndex(0);
        proxy->text.clear();
        proxy->status = 0;
        proxy->type.clear();
        proxy->apply();
        for (int r = 0; r < proxy->rowCount(); r++)
            if (proxy->index(r, 0).data(IdRole).toInt() == id) { table->selectRow(r); return; }
    }
}

int InventoryPage::selectedId() const {
    QModelIndexList rows = table->selectionModel()->selectedRows();
    if (rows.isEmpty()) return -1;
    return rows.first().sibling(rows.first().row(), 0).data(IdRole).toInt();
}

void InventoryPage::focusSearch() {
    search->setFocus();
    search->selectAll();
}

void InventoryPage::updateInspector() {
    Medicine* m = st.byId(selectedId());
    inspEmpty->setVisible(!m);
    inspBody->setVisible(m != nullptr);
    if (!m) return;

    Stat s = statusOf(st, m);
    int days = m->daysLeft(st.today);
    iName->setText(qs(m->getName()));
    iMeta->setText(QString("Batch %1  ·  ID %2  ·  %3").arg(qs(m->getBatch())).arg(m->getId()).arg(qs(m->getCategory())));
    QString when = s == Stat::Expired ? "expired " + daysText(days) : "expires " + daysText(days);
    iStatus->setText(QString("<span style='color:%1; font-size:16px'>&#9679;</span> "
        "<span style='color:%1; font-weight:600'>%2</span> <span style='color:%3'>&nbsp;%4</span>")
        .arg(statusColor(s).name(), statusLabel(s), Theme::Muted, when));

    QString notice;
    const char* role = "notice";
    ColdChainMedicine* cc = dynamic_cast<ColdChainMedicine*>(m);
    if (s == Stat::Expired) {
        notice = "This batch cannot be sold. Write it off from the Audit page.";
        role = "noticeBad";
    }
    else if (cc && !cc->isColdChainIntact()) {
        notice = "Cold chain broken. Sales are blocked because potency can't be guaranteed.";
        role = "noticeBad";
    }
    else if (s == Stat::Soon) {
        notice = m->getDiscountPercent() > 0
            ? QString("Clearance price applies: %1% off until it expires.").arg(m->getDiscountPercent())
            : QString("No discount for this category. Dispense first or return to supplier.");
    }
    else if (st.isLow(m)) {
        notice = QString("Low stock: %1 left. Consider reordering.").arg(m->getQuantity());
    }
    iNotice->setObjectName(role);
    iNotice->style()->unpolish(iNotice);
    iNotice->style()->polish(iNotice);
    iNotice->setText(notice);
    iNotice->setVisible(!notice.isEmpty());

    double margin = m->getRetailPrice() > 0 ? (m->getRetailPrice() - m->getUnitCost()) * 100.0 / m->getRetailPrice() : 0;
    auto row = [](const QString& k, const QString& v) {
        return QString("<tr><td style='color:%1; padding:3px 18px 3px 0'>%2</td>"
            "<td align='right' style='padding:3px 0'>%3</td></tr>").arg(Theme::Muted, k, v);
    };
    QString facts = "<table width='100%' cellspacing='0'>";
    facts += row("In stock", "<b>" + fmtInt(m->getQuantity()) + "</b> units");
    facts += row("Unit cost", fmtMoney(m->getUnitCost()));
    facts += row("Retail price", fmtMoney(m->getRetailPrice()));
    facts += row("Price today", "<b>" + fmtMoney(m->getCurrentPrice(st.today)) + "</b>");
    facts += row("Margin", QString::number(margin, 'f', 1) + "%");
    facts += row("Expiry date", qs(m->getExpiry().toString()));
    facts += row("Stock value", fmtMoney(m->getQuantity() * m->getUnitCost()));
    facts += "</table>";
    iFacts->setText(facts);

    QString det = QString("<span style='color:%1; font-size:12px; font-weight:600'>%2</span><br>")
        .arg(Theme::Muted, "TYPE DETAILS");
    QStringList parts = qs(m->getDetails()).split(" | ", Qt::SkipEmptyParts);
    det += parts.isEmpty() ? QString("None") : parts.join("<br>");
    iDetails->setText(det);
    bDispense->setEnabled(s != Stat::Expired && m->getQuantity() > 0);
}

// ------------------------------------------------------------
//  Actions
// ------------------------------------------------------------
void InventoryPage::addBatch() {
    Medicine* m = runBatchDialog(this, st, nullptr);
    if (!m) return;
    st.stock.push_back(m);      // base class pointer stores any derived object
    st.addLog("ADD", m, m->getQuantity(), m->getUnitCost(), m->getQuantity() * m->getUnitCost(), 0,
        "New batch, expires " + m->getExpiry().toString());
    if (st.changed) st.changed();
    select(m->getId());
}

void InventoryPage::editSelected() {
    Medicine* m = st.byId(selectedId());
    if (!m) { QMessageBox::information(this, "Edit batch", "Select a batch first."); return; }
    int before = m->getQuantity();
    if (!runBatchDialog(this, st, m)) return;
    std::string note = "Details updated";
    if (before != m->getQuantity())
        note = "Stock adjusted from " + std::to_string(before) + " to " + std::to_string(m->getQuantity());
    st.addLog("EDIT", m, m->getQuantity() - before, 0, 0, 0, note);
    if (st.changed) st.changed();
}

void InventoryPage::removeSelected() {
    Medicine* m = st.byId(selectedId());
    if (!m) { QMessageBox::information(this, "Remove batch", "Select a batch first."); return; }
    QMessageBox box(this);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle("Remove batch");
    box.setText(QString("Remove %1 (batch %2)?").arg(qs(m->getName()), qs(m->getBatch())));
    box.setInformativeText("Use this for batches entered by mistake or returned to the supplier. "
        "It does not record a loss; use Write off for expired stock.");
    QPushButton* rm = box.addButton("Remove", QMessageBox::DestructiveRole);
    box.addButton(QMessageBox::Cancel);
    box.exec();
    if (box.clickedButton() != rm) return;
    st.addLog("REMOVE", m, m->getQuantity(), m->getUnitCost(), m->getQuantity() * m->getUnitCost(), 0, "Batch removed");
    removeBatch(st.stock, m->getId());
    if (st.changed) st.changed();
}

void InventoryPage::restockSelected() {
    if (runRestockDialog(this, st, selectedId()) && st.changed) st.changed();
}

static QString csvField(QString s) {
    if (s.contains(',') || s.contains('"') || s.contains('\n')) s = "\"" + s.replace("\"", "\"\"") + "\"";
    return s;
}

void InventoryPage::exportCsv() {
    QString path = QFileDialog::getSaveFileName(this, "Export inventory",
        "inventory-" + toQDate(st.today).toString("yyyy-MM-dd") + ".csv", "CSV files (*.csv)");
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Export", "Could not write the file.");
        return;
    }
    QTextStream out(&f);
    out << "ID,Name,Batch,Category,Quantity,Unit cost,Retail price,Price today,Expiry,Days left,Status,Details\n";
    for (Medicine* m : st.stock) {
        QStringList r;
        r << QString::number(m->getId()) << csvField(qs(m->getName())) << csvField(qs(m->getBatch()))
          << csvField(qs(m->getCategory())) << QString::number(m->getQuantity())
          << QString::number(m->getUnitCost(), 'f', 2) << QString::number(m->getRetailPrice(), 'f', 2)
          << QString::number(m->getCurrentPrice(st.today), 'f', 2) << qs(m->getExpiry().toString())
          << QString::number(m->daysLeft(st.today)) << statusLabel(statusOf(st, m))
          << csvField(qs(m->getDetails()));
        out << r.join(",") << "\n";
    }
}
