// Shared state and small UI building blocks used by every page.
#ifndef MEDITRACK_UI_H
#define MEDITRACK_UI_H

#include <QColor>
#include <QDate>
#include <QFrame>
#include <QLabel>
#include <QStyledItemDelegate>
#include <QWidget>
#include <functional>
#include <vector>

#include "meditrack_core.h"

class QPushButton;
class QHBoxLayout;

// ------------------------------------------------------------
//  Application state shared by all pages
// ------------------------------------------------------------
struct AppState {
    std::vector<Medicine*> stock;     // base-class pointers -> RUNTIME POLYMORPHISM
    Metrics metrics;
    std::vector<LogEntry> log;
    ExpiryAndLossAuditor auditor;     // FRIEND CLASS
    Date today;
    int lowStock = 20;
    QString pharmacyName = "MediTrack Pharmacy";

    // Hooks set by the main window.
    std::function<void()> changed;           // data changed: save + refresh
    std::function<void(int)> openDispense;   // go to dispense page with this batch
    std::function<void(int)> reveal;         // show this batch in inventory

    bool isLow(const Medicine* m) const { return !m->isExpired(today) && m->getQuantity() <= lowStock; }
    int nextReceipt() const;
    void addLog(const std::string& type, const Medicine* m, int qty, double unitPrice,
        double amount, double cost, const std::string& note, int receipt = 0);
    Medicine* byId(int id);
};

// ------------------------------------------------------------
//  Conversions & formatting
// ------------------------------------------------------------
Date toDate(const QDate& q);
QDate toQDate(const Date& d);
QString qs(const std::string& s);
void setCurrency(const QString& c);
QString currency();
QString fmtMoney(double v);      // "Rs 1,200.00"
QString fmtNum(double v);        // "1,200.00"
QString fmtInt(long long v);     // "1,200"
QString shortType(const Medicine* m);

enum class Stat { Expired, Soon, Ok, Low };
Stat statusOf(const AppState& s, const Medicine* m);
QString statusLabel(Stat st);
QColor statusColor(Stat st);
QString daysText(int days);      // "in 12 days", "3 days ago", "today"

// ------------------------------------------------------------
//  Widgets
// ------------------------------------------------------------
QLabel* makeLabel(const QString& text, const char* role = nullptr);
QFrame* makePanel();
QFrame* makeRule();
QPushButton* makeButton(const QString& text, const char* role = nullptr);
QWidget* pageHeader(const QString& title, QLabel** subtitle, QHBoxLayout** actions);

class Kpi : public QFrame {
public:
    explicit Kpi(const QString& title);
    void set(const QString& value, const QString& sub, const QColor& valueColor = QColor());
private:
    QLabel* valueLbl;
    QLabel* subLbl;
};

// A compact horizontal bar list (label, bar, value), painted by hand.
class BarList : public QWidget {
public:
    struct Row { QString label; double value; QString valueText; QColor color; };
    void setRows(const std::vector<Row>& r);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }
protected:
    void paintEvent(QPaintEvent*) override;
private:
    std::vector<Row> rows;
};

// Draws a coloured dot followed by the status text.
enum Roles { SortRole = Qt::UserRole + 1, IdRole, DotRole };
class StatusDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx) const override;
};

// Configures a table for the app's look (row height, no grid, etc.)
class QTableView;
void styleTable(QTableView* t);

#endif
