#include "pages.h"
#include "dialogs.h"
#include "theme.h"

#include <QCheckBox>
#include <QDateTime>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

DispensePage::DispensePage(AppState& s) : Page(s) {
    QVBoxLayout* v = new QVBoxLayout(this);
    v->setContentsMargins(28, 24, 28, 20);
    v->setSpacing(16);
    QLabel* sub;
    v->addWidget(pageHeader("Dispense", &sub, nullptr));
    sub->setText("Build an order, check prescriptions and print a receipt.");

    QHBoxLayout* body = new QHBoxLayout;
    body->setSpacing(14);

    // ---------------- left: find & add ----------------
    QFrame* left = makePanel();
    QVBoxLayout* lv = new QVBoxLayout(left);
    lv->setContentsMargins(16, 16, 16, 16);
    lv->setSpacing(10);
    lv->addWidget(makeLabel("Find medicine", "h2"));
    search = new QLineEdit;
    search->setPlaceholderText("Type a name, batch or ID");
    search->setClearButtonEnabled(true);
    lv->addWidget(search);
    results = new QListWidget;
    results->setFrameShape(QFrame::NoFrame);
    results->setStyleSheet("QListWidget { border:1px solid #E3E1DB; border-radius:6px; }");
    lv->addWidget(results, 1);

    QFrame* pick = new QFrame;
    QVBoxLayout* pv = new QVBoxLayout(pick);
    pv->setContentsMargins(0, 6, 0, 0);
    pv->setSpacing(6);
    pickName = makeLabel("Select a medicine above", "h2");
    pickMeta = makeLabel("", "muted");
    pickMeta->setWordWrap(true);
    pv->addWidget(pickName);
    pv->addWidget(pickMeta);
    QHBoxLayout* ar = new QHBoxLayout;
    ar->setSpacing(10);
    ar->addWidget(makeLabel("Quantity", "factKey"));
    qty = new QSpinBox;
    qty->setRange(1, 100000);
    qty->setMinimumWidth(90);
    ar->addWidget(qty);
    rx = new QCheckBox("Prescription seen");
    ar->addWidget(rx);
    ar->addStretch();
    addBtn = makeButton("Add to order", "primary");
    ar->addWidget(addBtn);
    pv->addLayout(ar);
    msg = makeLabel("", "notice");
    msg->setWordWrap(true);
    msg->hide();
    pv->addWidget(msg);
    lv->addWidget(pick);
    body->addWidget(left, 1);

    // ---------------- right: order ----------------
    QFrame* right = makePanel();
    right->setFixedWidth(420);
    QVBoxLayout* rv = new QVBoxLayout(right);
    rv->setContentsMargins(16, 16, 16, 16);
    rv->setSpacing(10);
    rv->addWidget(makeLabel("Current order", "h2"));
    patient = new QLineEdit;
    patient->setPlaceholderText("Patient or customer name (optional)");
    rv->addWidget(patient);

    lines = new QTableWidget(0, 5);
    lines->setHorizontalHeaderLabels({ "Item", "Qty", "Price", "Total", "" });
    styleTable(lines);
    lines->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    lines->horizontalHeader()->setStretchLastSection(false);
    lines->setColumnWidth(4, 34);
    lines->setSelectionMode(QAbstractItemView::NoSelection);
    lines->setStyleSheet("QTableWidget { border:1px solid #E3E1DB; border-radius:6px; }");
    rv->addWidget(lines, 1);
    cartEmpty = makeLabel("The order is empty.\nAdd medicines from the list on the left.", "muted");
    cartEmpty->setAlignment(Qt::AlignCenter);
    rv->addWidget(cartEmpty, 1);

    auto totalRow = [&](const QString& name, QLabel*& value, bool big) {
        QHBoxLayout* h = new QHBoxLayout;
        QLabel* k = makeLabel(name, big ? nullptr : "factKey");
        value = makeLabel("-");
        value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        if (big) {
            k->setStyleSheet("font-size:15px; font-weight:600;");
            value->setStyleSheet("font-size:20px; font-weight:650;");
        }
        h->addWidget(k);
        h->addStretch();
        h->addWidget(value);
        rv->addLayout(h);
    };
    rv->addWidget(makeRule());
    totalRow("Subtotal at retail", subtotalLbl, false);
    totalRow("Clearance savings", savingsLbl, false);
    totalRow("Total", totalLbl, true);
    QHBoxLayout* br = new QHBoxLayout;
    clearBtn = makeButton("Clear");
    checkout = makeButton("Complete sale", "primary");
    checkout->setMinimumHeight(34);
    br->addWidget(clearBtn);
    br->addWidget(checkout, 1);
    rv->addLayout(br);
    body->addWidget(right);
    v->addLayout(body, 1);

    connect(search, &QLineEdit::textChanged, this, [this]() { fillResults(); });
    connect(search, &QLineEdit::returnPressed, this, [this]() {
        if (results->count() > 0 && !results->currentItem()) results->setCurrentRow(0);
        qty->setFocus();
        qty->selectAll();
    });
    connect(results, &QListWidget::currentRowChanged, this, [this]() { updatePick(); msg->hide(); });
    connect(results, &QListWidget::itemDoubleClicked, this, [this]() { addToCart(); });
    connect(addBtn, &QPushButton::clicked, this, [this]() { addToCart(); });
    connect(qty, QOverload<int>::of(&QSpinBox::valueChanged), this, [this]() { updatePick(); });
    connect(clearBtn, &QPushButton::clicked, this, [this]() {
        cart.clear();
        patient->clear();
        refreshCart();
    });
    connect(checkout, &QPushButton::clicked, this, [this]() { completeSale(); });
}

int DispensePage::pickedId() const {
    QListWidgetItem* it = results->currentItem();
    return it ? it->data(IdRole).toInt() : -1;
}

void DispensePage::refresh() {
    // Drop order lines whose batch no longer exists.
    std::vector<CartLine> keep;
    for (const CartLine& l : cart) if (st.byId(l.id)) keep.push_back(l);
    cart = keep;
    fillResults();
    refreshCart();
}

void DispensePage::preselect(int id) {
    search->clear();
    fillResults();
    for (int i = 0; i < results->count(); i++) {
        if (results->item(i)->data(IdRole).toInt() == id) {
            results->setCurrentRow(i);
            results->scrollToItem(results->item(i));
            break;
        }
    }
    qty->setValue(1);
    qty->setFocus();
    qty->selectAll();
}

void DispensePage::fillResults() {
    int keep = pickedId();
    QString q = search->text().trimmed().toLower();
    results->clear();
    // In-date batches first, then expired ones (still listed so attempts are recorded).
    for (int pass = 0; pass < 2; pass++) {
        for (Medicine* m : st.stock) {
            bool expired = m->isExpired(st.today);
            if ((pass == 0) == expired) continue;
            QString hay = qs(toLower(m->getName() + " " + m->getBatch())) + " " + QString::number(m->getId());
            if (!q.isEmpty() && !hay.contains(q)) continue;
            QString line2 = QString("%1  ·  %2 in stock  ·  %3").arg(qs(m->getBatch()))
                .arg(fmtInt(m->getQuantity())).arg(fmtMoney(m->getCurrentPrice(st.today)));
            if (expired) line2 += "  ·  Expired";
            else if (m->isNearExpiry(st.today)) line2 += "  ·  Expires " + daysText(m->daysLeft(st.today));
            if (m->requiresPrescription()) line2 += "  ·  Rx";
            QListWidgetItem* it = new QListWidgetItem(qs(m->getName()) + "\n" + line2);
            it->setData(IdRole, m->getId());
            if (expired || m->getQuantity() == 0) it->setForeground(QColor(Theme::Faint));
            results->addItem(it);
            if (m->getId() == keep) results->setCurrentItem(it);
        }
    }
    updatePick();
}

void DispensePage::updatePick() {
    Medicine* m = st.byId(pickedId());
    addBtn->setEnabled(m != nullptr);
    qty->setEnabled(m != nullptr);
    if (!m) {
        pickName->setText("Select a medicine above");
        pickMeta->setText("Double-click a result to add one unit straight away.");
        rx->hide();
        return;
    }
    pickName->setText(qs(m->getName()));
    double unit = m->getCurrentPrice(st.today);
    QString meta = QString("Batch %1  ·  %2  ·  %3 each").arg(qs(m->getBatch()), shortType(m), fmtMoney(unit));
    if (unit < m->getRetailPrice()) meta += QString(" (was %1)").arg(fmtMoney(m->getRetailPrice()));
    ControlledMedicine* c = dynamic_cast<ControlledMedicine*>(m);
    if (c) meta += QString("  ·  Max %1 per sale").arg(c->getMaxPerSale());
    meta += QString("  ·  Line total %1").arg(fmtMoney(unit * qty->value()));
    pickMeta->setText(meta);
    bool needRx = m->requiresPrescription() && !m->isExpired(st.today);
    rx->setVisible(needRx);
}

void DispensePage::showMsg(const QString& text, const char* role) {
    msg->setObjectName(role);
    msg->style()->unpolish(msg);
    msg->style()->polish(msg);
    msg->setText(text);
    msg->setVisible(!text.isEmpty());
}

void DispensePage::addToCart() {
    Medicine* m = st.byId(pickedId());
    if (!m) return;
    int q = qty->value();
    int already = 0;
    for (const CartLine& l : cart) if (l.id == m->getId()) already += l.qty;
    bool rxOk = !m->requiresPrescription() || rx->isChecked();

    std::string warn;
    if (!m->canSell(already + q, st.today, rxOk, warn)) {      // RUNTIME POLYMORPHISM
        if (m->isExpired(st.today)) {
            // Let the core record the blocked attempt in the metrics.
            std::string coreMsg;
            sellMedicine(st.stock, m->getId(), q, rxOk, st.today, st.metrics, coreMsg);
            st.addLog("BLOCKED", m, q, m->getRetailPrice(), q * m->getRetailPrice(), 0, "Expired batch");
            if (st.changed) st.changed();
        }
        QString text = qs(warn).replace("SALE BLOCKED: ", "");
        if (already > 0) text += QString(" (%1 already in this order)").arg(already);
        showMsg(text, "noticeBad");
        return;
    }

    bool merged = false;
    for (CartLine& l : cart) {
        if (l.id == m->getId()) { l.qty += q; l.rx = l.rx || rxOk; merged = true; }
    }
    if (!merged) cart.push_back({ m->getId(), q, rxOk });
    if (!warn.empty()) showMsg(qs(warn).replace("WARNING: ", "Added. "), "notice");
    else showMsg(QString("Added %1 x %2.").arg(q).arg(qs(m->getName())), "noticeGood");
    qty->setValue(1);
    rx->setChecked(false);
    refreshCart();
    search->setFocus();
    search->selectAll();
}

void DispensePage::refreshCart() {
    lines->setRowCount(0);
    double subtotal = 0, total = 0;
    for (int i = 0; i < (int)cart.size(); i++) {
        Medicine* m = st.byId(cart[i].id);
        if (!m) continue;
        double unit = m->getCurrentPrice(st.today);
        subtotal += m->getRetailPrice() * cart[i].qty;
        total += unit * cart[i].qty;
        int r = lines->rowCount();
        lines->insertRow(r);
        QTableWidgetItem* name = new QTableWidgetItem(qs(m->getName()));
        name->setToolTip("Batch " + qs(m->getBatch()));
        lines->setItem(r, 0, name);
        QTableWidgetItem* q = new QTableWidgetItem(QString::number(cart[i].qty));
        q->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        lines->setItem(r, 1, q);
        QTableWidgetItem* p = new QTableWidgetItem(fmtNum(unit));
        p->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        if (unit < m->getRetailPrice()) p->setForeground(QColor(Theme::Warn));
        lines->setItem(r, 2, p);
        QTableWidgetItem* t = new QTableWidgetItem(fmtNum(unit * cart[i].qty));
        t->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        lines->setItem(r, 3, t);
        QPushButton* x = makeButton(QString::fromUtf8("×"), "link");
        x->setToolTip("Remove from order");
        x->setStyleSheet("font-size:16px; color:#6E6C66;");
        int id = cart[i].id;
        connect(x, &QPushButton::clicked, this, [this, id]() {
            std::vector<CartLine> k;
            for (const CartLine& l : cart) if (l.id != id) k.push_back(l);
            cart = k;
            refreshCart();
        });
        lines->setCellWidget(r, 4, x);
    }
    lines->resizeColumnToContents(1);
    lines->resizeColumnToContents(2);
    lines->resizeColumnToContents(3);
    for (int c = 1; c <= 3; c++) lines->setColumnWidth(c, lines->columnWidth(c) + 14);
    bool empty = cart.empty();
    lines->setVisible(!empty);
    cartEmpty->setVisible(empty);
    subtotalLbl->setText(fmtMoney(subtotal));
    savingsLbl->setText(subtotal - total > 0.004 ? "-" + fmtMoney(subtotal - total) : fmtMoney(0));
    totalLbl->setText(fmtMoney(total));
    checkout->setEnabled(!empty);
    clearBtn->setEnabled(!empty || !patient->text().isEmpty());
}

void DispensePage::completeSale() {
    if (cart.empty()) return;
    int receipt = st.nextReceipt();
    std::string who = patient->text().trimmed().toStdString();
    QString rowsHtml;
    QStringList failed;
    double total = 0, savings = 0;
    int items = 0;

    for (const CartLine& l : cart) {
        Medicine* m = st.byId(l.id);
        if (!m) continue;
        double unit = m->getCurrentPrice(st.today);
        std::string result;
        if (sellMedicine(st.stock, l.id, l.qty, l.rx, st.today, st.metrics, result)) {
            st.addLog("SALE", m, l.qty, unit, unit * l.qty, l.qty * m->getUnitCost(),
                who.empty() ? "" : "Patient: " + who, receipt);
            total += unit * l.qty;
            savings += (m->getRetailPrice() - unit) * l.qty;
            items += l.qty;
            rowsHtml += QString("<tr><td>%1<br><span style='color:#777'>Batch %2</span></td>"
                "<td align='right'>%3</td><td align='right'>%4</td><td align='right'>%5</td></tr>")
                .arg(qs(m->getName()).toHtmlEscaped(), qs(m->getBatch()).toHtmlEscaped())
                .arg(l.qty).arg(fmtNum(unit), fmtNum(unit * l.qty));
        }
        else {
            failed << qs(m->getName()) + ": " + qs(result).replace("SALE BLOCKED: ", "");
        }
    }
    cart.clear();
    if (st.changed) st.changed();

    if (items == 0) {
        QMessageBox::warning(this, "Sale not completed", failed.join("\n"));
        return;
    }

    QString html = QString(
        "<div style='font-family:Menlo, Courier New, monospace; font-size:12px'>"
        "<div align='center'><b style='font-size:15px'>%1</b><br>Receipt #%2<br>%3</div><br>"
        "%4"
        "<table width='100%' cellspacing='0' cellpadding='3'>"
        "<tr><td><b>Item</b></td><td align='right'><b>Qty</b></td><td align='right'><b>Price</b></td>"
        "<td align='right'><b>Total</b></td></tr>%5</table><hr>"
        "<table width='100%'>"
        "<tr><td>Items</td><td align='right'>%6</td></tr>"
        "<tr><td>You saved</td><td align='right'>%7</td></tr>"
        "<tr><td><b>Total</b></td><td align='right'><b>%8</b></td></tr></table><br>"
        "<div align='center'>Thank you. Get well soon.</div></div>")
        .arg(st.pharmacyName.toHtmlEscaped()).arg(receipt)
        .arg(toQDate(st.today).toString("dd MMM yyyy") + "  " + QTime::currentTime().toString("HH:mm"))
        .arg(who.empty() ? QString() : "Patient: " + qs(who).toHtmlEscaped() + "<br><br>")
        .arg(rowsHtml).arg(items).arg(fmtMoney(savings)).arg(fmtMoney(total));
    patient->clear();
    refreshCart();
    if (!failed.isEmpty())
        QMessageBox::warning(this, "Some items were not sold", failed.join("\n"));
    showReceipt(this, html);
}
