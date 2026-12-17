#include "ui.h"
#include "theme.h"

#include <QDateTime>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLocale>
#include <QPainter>
#include <QPushButton>
#include <QTableView>
#include <QVBoxLayout>

// ============================================================
//  AppState
// ============================================================
int AppState::nextReceipt() const {
    int mx = 1000;
    for (const LogEntry& e : log) if (e.receipt > mx) mx = e.receipt;
    return mx + 1;
}

void AppState::addLog(const std::string& type, const Medicine* m, int qty, double unitPrice,
    double amount, double cost, const std::string& note, int receipt) {
    LogEntry e;
    e.stamp = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm").toStdString();
    e.date = today;
    e.type = type;
    if (m) {
        e.medId = m->getId();
        e.name = m->getName();
        e.batch = m->getBatch();
    }
    e.qty = qty;
    e.unitPrice = unitPrice;
    e.amount = amount;
    e.cost = cost;
    e.receipt = receipt;
    e.note = note;
    log.push_back(e);
}

Medicine* AppState::byId(int id) {
    int i = searchMedicine(stock, id);
    return i < 0 ? nullptr : stock[i];
}

// ============================================================
//  Formatting
// ============================================================
static QString g_currency = "Rs";

Date toDate(const QDate& q) { return Date(q.day(), q.month(), q.year()); }
QDate toQDate(const Date& d) { return QDate(d.getYear(), d.getMonth(), d.getDay()); }
QString qs(const std::string& s) { return QString::fromStdString(s); }
void setCurrency(const QString& c) { g_currency = c.trimmed(); }
QString currency() { return g_currency; }

QString fmtNum(double v) { return QLocale(QLocale::English).toString(v, 'f', 2); }
QString fmtInt(long long v) { return QLocale(QLocale::English).toString(v); }
QString fmtMoney(double v) {
    if (g_currency.isEmpty()) return fmtNum(v);
    if (v < 0) return "-" + g_currency + " " + fmtNum(-v);
    return g_currency + " " + fmtNum(v);
}

QString shortType(const Medicine* m) {
    std::string c = m->getCategory();
    if (c == "Over-The-Counter") return "OTC";
    if (c == "Prescription (Rx)") return "Prescription";
    if (c == "Controlled Drug") return "Controlled";
    if (c == "Cold-Chain Medicine") return "Cold chain";
    if (c == "Biologic Vaccine") return "Vaccine";
    return qs(c);
}

Stat statusOf(const AppState& s, const Medicine* m) {
    if (m->isExpired(s.today)) return Stat::Expired;
    if (m->isNearExpiry(s.today)) return Stat::Soon;
    return Stat::Ok;
}

QString statusLabel(Stat st) {
    switch (st) {
    case Stat::Expired: return "Expired";
    case Stat::Soon: return "Expires soon";
    case Stat::Low: return "Low stock";
    default: return "In date";
    }
}

QColor statusColor(Stat st) {
    switch (st) {
    case Stat::Expired: return QColor(Theme::Danger);
    case Stat::Soon: return QColor(Theme::Warn);
    case Stat::Low: return QColor(Theme::Info);
    default: return QColor(Theme::Ok);
    }
}

QString daysText(int days) {
    if (days == 0) return "today";
    if (days == 1) return "tomorrow";
    if (days == -1) return "yesterday";
    if (days > 0) return QString("in %1 days").arg(days);
    return QString("%1 days ago").arg(-days);
}

// ============================================================
//  Widgets
// ============================================================
QLabel* makeLabel(const QString& text, const char* role) {
    QLabel* l = new QLabel(text);
    if (role) l->setObjectName(role);
    return l;
}

QFrame* makePanel() {
    QFrame* f = new QFrame;
    f->setObjectName("panel");
    return f;
}

QFrame* makeRule() {
    QFrame* f = new QFrame;
    f->setObjectName("rule");
    return f;
}

QPushButton* makeButton(const QString& text, const char* role) {
    QPushButton* b = new QPushButton(text);
    if (role) b->setObjectName(role);
    b->setCursor(Qt::PointingHandCursor);
    b->setAutoDefault(false);
    return b;
}

QWidget* pageHeader(const QString& title, QLabel** subtitle, QHBoxLayout** actions) {
    QWidget* w = new QWidget;
    QHBoxLayout* h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    QVBoxLayout* v = new QVBoxLayout;
    v->setSpacing(2);
    v->addWidget(makeLabel(title, "h1"));
    QLabel* sub = makeLabel("", "muted");
    v->addWidget(sub);
    h->addLayout(v);
    h->addStretch();
    QHBoxLayout* a = new QHBoxLayout;
    a->setSpacing(8);
    h->addLayout(a);
    if (subtitle) *subtitle = sub;
    if (actions) *actions = a;
    return w;
}

Kpi::Kpi(const QString& title) {
    setObjectName("panel");
    QVBoxLayout* v = new QVBoxLayout(this);
    v->setContentsMargins(16, 13, 16, 13);
    v->setSpacing(3);
    v->addWidget(makeLabel(title, "kpiTitle"));
    valueLbl = makeLabel("-", "kpiValue");
    subLbl = makeLabel("", "kpiSub");
    v->addWidget(valueLbl);
    v->addWidget(subLbl);
}

void Kpi::set(const QString& value, const QString& sub, const QColor& valueColor) {
    valueLbl->setText(value);
    subLbl->setText(sub);
    valueLbl->setStyleSheet(valueColor.isValid() ? QString("color:%1;").arg(valueColor.name()) : QString());
}

void BarList::setRows(const std::vector<Row>& r) {
    rows = r;
    updateGeometry();
    update();
}

QSize BarList::sizeHint() const { return QSize(260, (int)rows.size() * 30 + 4); }

void BarList::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    double mx = 0;
    for (const Row& r : rows) if (r.value > mx) mx = r.value;
    QFontMetrics fm(font());
    int labelW = 0, valueW = 0;
    for (const Row& r : rows) {
        labelW = qMax(labelW, fm.horizontalAdvance(r.label));
        valueW = qMax(valueW, fm.horizontalAdvance(r.valueText));
    }
    labelW += 14;
    valueW += 12;
    int barX = labelW, barW = qMax(40, width() - labelW - valueW);
    int y = 2;
    for (const Row& r : rows) {
        QRect rowRect(0, y, width(), 26);
        p.setPen(QColor(Theme::Text));
        p.drawText(QRect(0, y, labelW, 26), Qt::AlignLeft | Qt::AlignVCenter, r.label);
        QRectF track(barX, y + 9, barW, 8);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#F0EFEA"));
        p.drawRoundedRect(track, 4, 4);
        if (mx > 0 && r.value > 0) {
            QRectF fill(barX, y + 9, qMax(4.0, barW * r.value / mx), 8);
            p.setBrush(r.color);
            p.drawRoundedRect(fill, 4, 4);
        }
        p.setPen(QColor(Theme::Muted));
        p.drawText(QRect(width() - valueW, y, valueW, 26), Qt::AlignRight | Qt::AlignVCenter, r.valueText);
        y += 30;
        (void)rowRect;
    }
}

void StatusDelegate::paint(QPainter* p, const QStyleOptionViewItem& option, const QModelIndex& idx) const {
    QStyleOptionViewItem opt(option);
    initStyleOption(&opt, idx);
    QString text = opt.text;
    opt.text = "";
    const QWidget* w = opt.widget;
    QStyle* style = w ? w->style() : QApplication::style();
    style->drawControl(QStyle::CE_ItemViewItem, &opt, p, w);

    QColor c = idx.data(DotRole).value<QColor>();
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    int cy = opt.rect.center().y();
    int x = opt.rect.left() + 10;
    if (c.isValid()) {
        p->setPen(Qt::NoPen);
        p->setBrush(c);
        p->drawEllipse(QPointF(x + 3, cy + 0.5), 3.5, 3.5);
        x += 14;
    }
    p->setPen(c.isValid() ? c : QColor(Theme::Text));
    p->drawText(QRect(x, opt.rect.top(), opt.rect.right() - x, opt.rect.height()),
        Qt::AlignLeft | Qt::AlignVCenter, text);
    p->restore();
}

void styleTable(QTableView* t) {
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setSelectionMode(QAbstractItemView::SingleSelection);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setShowGrid(false);
    t->setWordWrap(false);
    t->setFocusPolicy(Qt::StrongFocus);
    t->verticalHeader()->hide();
    t->verticalHeader()->setDefaultSectionSize(34);
    t->horizontalHeader()->setHighlightSections(false);
    t->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    t->horizontalHeader()->setStretchLastSection(true);
    t->setHorizontalScrollMode(QAbstractItemView::ScrollPerPixel);
    t->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
}
