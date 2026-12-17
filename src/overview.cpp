#include "pages.h"
#include "theme.h"

#include <QGridLayout>
#include <QLocale>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QScrollArea>
#include <QSet>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>

OverviewPage::OverviewPage(AppState& s) : Page(s) {
    QWidget* content = new QWidget;
    QVBoxLayout* v = new QVBoxLayout(content);
    v->setContentsMargins(28, 24, 28, 24);
    v->setSpacing(18);

    v->addWidget(pageHeader("Overview", &sub, nullptr));

    // ---- KPI row ----
    QHBoxLayout* kpis = new QHBoxLayout;
    kpis->setSpacing(12);
    kValue = new Kpi("Stock on hand (cost)");
    kExpired = new Kpi("Expired, still on shelf");
    kSoon = new Kpi("Expiring in 30 days");
    kLow = new Kpi("Low stock");
    kSales = new Kpi("Sales today");
    for (Kpi* k : { kValue, kExpired, kSoon, kLow, kSales }) kpis->addWidget(k, 1);
    v->addLayout(kpis);

    // ---- Attention + charts ----
    QHBoxLayout* mid = new QHBoxLayout;
    mid->setSpacing(12);

    QFrame* attPanel = makePanel();
    QVBoxLayout* av = new QVBoxLayout(attPanel);
    av->setContentsMargins(0, 14, 0, 6);
    av->setSpacing(8);
    QHBoxLayout* ah = new QHBoxLayout;
    ah->setContentsMargins(16, 0, 16, 0);
    ah->addWidget(makeLabel("Needs attention", "h2"));
    ah->addStretch();
    ah->addWidget(makeLabel("Double-click to open", "faint"));
    av->addLayout(ah);
    attention = new QTableWidget(0, 3);
    attention->setHorizontalHeaderLabels({ "Item", "Issue", "Suggested action" });
    styleTable(attention);
    attention->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    attention->setColumnWidth(1, 210);
    attention->setMinimumHeight(260);
    av->addWidget(attention, 1);
    attentionEmpty = makeLabel("Nothing needs attention. All stock is in date and above the reorder level.", "muted");
    attentionEmpty->setContentsMargins(16, 8, 16, 16);
    attentionEmpty->setWordWrap(true);
    av->addWidget(attentionEmpty);
    connect(attention, &QTableWidget::cellDoubleClicked, this, [this](int r, int) {
        int id = attention->item(r, 0)->data(IdRole).toInt();
        if (st.reveal) st.reveal(id);
    });
    mid->addWidget(attPanel, 3);

    QVBoxLayout* right = new QVBoxLayout;
    right->setSpacing(12);
    QFrame* outPanel = makePanel();
    QVBoxLayout* ov = new QVBoxLayout(outPanel);
    ov->setContentsMargins(16, 14, 16, 14);
    ov->setSpacing(10);
    ov->addWidget(makeLabel("Expiry outlook", "h2"));
    ov->addWidget(makeLabel("Stock value at cost, by time to expiry", "faint"));
    outlook = new BarList;
    ov->addWidget(outlook);
    right->addWidget(outPanel);

    QFrame* typePanel = makePanel();
    QVBoxLayout* tv = new QVBoxLayout(typePanel);
    tv->setContentsMargins(16, 14, 16, 14);
    tv->setSpacing(10);
    tv->addWidget(makeLabel("Stock value by type", "h2"));
    byType = new BarList;
    tv->addWidget(byType);
    right->addWidget(typePanel);
    right->addStretch();
    mid->addLayout(right, 2);
    v->addLayout(mid, 1);

    // ---- Sales & losses ----
    QFrame* mPanel = makePanel();
    QVBoxLayout* mv = new QVBoxLayout(mPanel);
    mv->setContentsMargins(16, 14, 16, 16);
    mv->setSpacing(12);
    mv->addWidget(makeLabel("Sales and losses, all time", "h2"));
    QGridLayout* g = new QGridLayout;
    g->setHorizontalSpacing(28);
    g->setVerticalSpacing(10);
    const char* names[8] = { "Completed sales", "Revenue", "Cost of goods sold", "Gross profit",
        "Clearance discounts given", "Blocked expired-sale attempts", "Value of blocked sales",
        "Expired stock written off" };
    for (int i = 0; i < 8; i++) {
        QVBoxLayout* cell = new QVBoxLayout;
        cell->setSpacing(2);
        cell->addWidget(makeLabel(names[i], "factKey"));
        metricVals[i] = makeLabel("-");
        metricVals[i]->setStyleSheet("font-size:15px; font-weight:600;");
        cell->addWidget(metricVals[i]);
        g->addLayout(cell, i / 4, i % 4);
    }
    mv->addLayout(g);
    v->addWidget(mPanel);

    QScrollArea* scroll = new QScrollArea;
    scroll->setWidget(content);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    QVBoxLayout* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(scroll);
}

void OverviewPage::refresh() {
    QDate d = toQDate(st.today);
    sub->setText(QLocale(QLocale::English).toString(d, "dddd, d MMMM yyyy") +
        QString("  ·  %1 batches").arg(st.stock.size()));

    double cost = 0, retail = 0, expiredCost = 0, soonCost = 0;
    int expired = 0, soon = 0, low = 0;
    double b7 = 0, b30 = 0, b90 = 0, bMore = 0;
    std::vector<std::pair<QString, double>> types;

    struct Issue { int rank; int sortKey; Medicine* m; QString issue; QString action; QColor color; };
    std::vector<Issue> issues;

    for (Medicine* m : st.stock) {
        double c = m->getQuantity() * m->getUnitCost();
        cost += c;
        retail += m->getQuantity() * m->getRetailPrice();
        int days = m->daysLeft(st.today);

        bool found = false;
        for (auto& t : types) if (t.first == shortType(m)) { t.second += c; found = true; }
        if (!found) types.push_back({ shortType(m), c });

        if (m->isExpired(st.today)) {
            expired++;
            expiredCost += c;
            if (m->getQuantity() > 0)
                issues.push_back({ 0, days, m, "Expired " + daysText(days), "Write off, ask supplier about return",
                    QColor(Theme::Danger) });
            continue;
        }
        if (days <= 7) b7 += c; else if (days <= 30) b30 += c; else if (days <= 90) b90 += c; else bMore += c;

        ColdChainMedicine* cc = dynamic_cast<ColdChainMedicine*>(m);
        if (cc && !cc->isColdChainIntact())
            issues.push_back({ 1, days, m, "Cold chain broken", "Quarantine, cannot be sold", QColor(Theme::Danger) });
        if (m->isNearExpiry(st.today)) {
            soon++;
            soonCost += c;
            QString act = m->getDiscountPercent() > 0
                ? QString("Sell first at %1% off").arg(m->getDiscountPercent())
                : QString("Dispense first or return");
            issues.push_back({ 2, days, m, "Expires " + daysText(days), act, QColor(Theme::Warn) });
        }
        if (st.isLow(m)) {
            low++;
            issues.push_back({ 3, m->getQuantity(), m,
                m->getQuantity() == 0 ? QString("Out of stock") : QString("Only %1 left").arg(m->getQuantity()),
                "Reorder", QColor(Theme::Info) });
        }
    }

    // Sales today (from the activity log)
    double todayRevenue = 0;
    QSet<int> receipts;
    for (const LogEntry& e : st.log) {
        if (e.type == "SALE" && e.date.toDays() == st.today.toDays()) {
            todayRevenue += e.amount;
            receipts.insert(e.receipt);
        }
    }

    kValue->set(fmtMoney(cost), "Retail value " + fmtMoney(retail));
    kExpired->set(fmtMoney(expiredCost), expired == 0 ? QString("No expired batches")
        : QString("%1 batch%2, loss at cost").arg(expired).arg(expired == 1 ? "" : "es"),
        expired > 0 ? QColor(Theme::Danger) : QColor());
    kSoon->set(fmtMoney(soonCost), QString("%1 batch%2 at risk").arg(soon).arg(soon == 1 ? "" : "es"),
        soon > 0 ? QColor(Theme::Warn) : QColor());
    kLow->set(QString::number(low), QString("At or below %1 units").arg(st.lowStock));
    kSales->set(fmtMoney(todayRevenue), QString("%1 receipt%2").arg(receipts.size()).arg(receipts.size() == 1 ? "" : "s"));

    std::sort(issues.begin(), issues.end(), [](const Issue& a, const Issue& b) {
        if (a.rank != b.rank) return a.rank < b.rank;
        return a.sortKey < b.sortKey;
    });
    attention->setRowCount(0);
    for (const Issue& is : issues) {
        int r = attention->rowCount();
        attention->insertRow(r);
        QTableWidgetItem* item = new QTableWidgetItem(qs(is.m->getName()) + "   " + qs(is.m->getBatch()));
        item->setData(IdRole, is.m->getId());
        attention->setItem(r, 0, item);
        QTableWidgetItem* iss = new QTableWidgetItem(is.issue);
        iss->setData(DotRole, is.color);
        attention->setItem(r, 1, iss);
        QTableWidgetItem* act = new QTableWidgetItem(is.action);
        act->setForeground(QColor(Theme::Muted));
        attention->setItem(r, 2, act);
    }
    attention->setItemDelegateForColumn(1, new StatusDelegate(attention));
    attention->setVisible(!issues.empty());
    attentionEmpty->setVisible(issues.empty());

    outlook->setRows({
        { "Expired", expiredCost, fmtMoney(expiredCost), QColor(Theme::Danger) },
        { "Within 7 days", b7, fmtMoney(b7), QColor("#C2410C") },
        { "8 to 30 days", b30, fmtMoney(b30), QColor(Theme::Warn) },
        { "31 to 90 days", b90, fmtMoney(b90), QColor("#7C8B5A") },
        { "Over 90 days", bMore, fmtMoney(bMore), QColor(Theme::Ok) },
    });

    std::sort(types.begin(), types.end(), [](auto& a, auto& b) { return a.second > b.second; });
    std::vector<BarList::Row> trows;
    for (auto& t : types) trows.push_back({ t.first, t.second, fmtMoney(t.second), QColor(Theme::Accent) });
    if (trows.empty()) trows.push_back({ "No stock", 0, "-", QColor(Theme::Accent) });
    byType->setRows(trows);

    const Metrics& m = st.metrics;
    metricVals[0]->setText(fmtInt(m.sales));
    metricVals[1]->setText(fmtMoney(m.revenue));
    metricVals[2]->setText(fmtMoney(m.costOfSold));
    metricVals[3]->setText(fmtMoney(m.revenue - m.costOfSold));
    metricVals[4]->setText(fmtMoney(m.discountGiven));
    metricVals[5]->setText(fmtInt(m.blockedTries));
    metricVals[6]->setText(fmtMoney(m.blockedValue));
    metricVals[7]->setText(fmtMoney(m.writtenOff));
}
