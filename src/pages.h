#ifndef MEDITRACK_PAGES_H
#define MEDITRACK_PAGES_H

#include <QWidget>
#include <vector>

#include "ui.h"

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QDateEdit;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QStandardItemModel;
class QTableView;
class QTableWidget;
class QVBoxLayout;
class InventoryFilter;

// Every page shows part of the shared AppState and redraws on refresh().
class Page : public QWidget {
public:
    explicit Page(AppState& s) : st(s) {}
    virtual void refresh() = 0;
protected:
    AppState& st;
};

// ------------------------------------------------------------
class OverviewPage : public Page {
public:
    explicit OverviewPage(AppState& s);
    void refresh() override;
private:
    QLabel* sub;
    Kpi* kValue;
    Kpi* kExpired;
    Kpi* kSoon;
    Kpi* kLow;
    Kpi* kSales;
    QTableWidget* attention;
    QLabel* attentionEmpty;
    BarList* outlook;
    BarList* byType;
    QLabel* metricVals[8];
};

// ------------------------------------------------------------
class InventoryPage : public Page {
public:
    explicit InventoryPage(AppState& s);
    void refresh() override;
    void select(int id);
    int selectedId() const;
    void focusSearch();
    void addBatch();
    void editSelected();
    void removeSelected();
    void restockSelected();
    void exportCsv();
private:
    QLabel* sub;
    QLineEdit* search;
    QButtonGroup* statusGroup;
    QComboBox* typeFilter;
    QTableView* table;
    QStandardItemModel* model;
    InventoryFilter* proxy;
    QLabel* countLbl;

    // inspector
    QWidget* inspector;
    QWidget* inspEmpty;
    QWidget* inspBody;
    QLabel* iName;
    QLabel* iMeta;
    QLabel* iStatus;
    QLabel* iNotice;
    QLabel* iFacts;
    QLabel* iDetails;
    QPushButton* bDispense;

    void updateInspector();
};

// ------------------------------------------------------------
struct CartLine {
    int id;
    int qty;
    bool rx;
};

class DispensePage : public Page {
public:
    explicit DispensePage(AppState& s);
    void refresh() override;
    void preselect(int id);
private:
    std::vector<CartLine> cart;
    QLineEdit* search;
    QListWidget* results;
    QLabel* pickName;
    QLabel* pickMeta;
    QSpinBox* qty;
    QCheckBox* rx;
    QPushButton* addBtn;
    QLabel* msg;
    QLineEdit* patient;
    QTableWidget* lines;
    QLabel* subtotalLbl;
    QLabel* savingsLbl;
    QLabel* totalLbl;
    QPushButton* checkout;
    QPushButton* clearBtn;
    QLabel* cartEmpty;

    int pickedId() const;
    void fillResults();
    void updatePick();
    void addToCart();
    void refreshCart();
    void completeSale();
    void showMsg(const QString& text, const char* role);
};

// ------------------------------------------------------------
class HistoryPage : public Page {
public:
    explicit HistoryPage(AppState& s);
    void refresh() override;
    void exportCsv();
private:
    QComboBox* type;
    QComboBox* period;
    QLineEdit* search;
    QTableWidget* table;
    QLabel* sub;
    Kpi* kSales;
    Kpi* kUnits;
    Kpi* kRevenue;
    Kpi* kProfit;
};

// ------------------------------------------------------------
class AuditPage : public Page {
public:
    explicit AuditPage(AppState& s);
    void refresh() override;
    void exportPdf();
    void writeOff();
private:
    QLabel* sub;
    QPlainTextEdit* text;
    QPushButton* writeOffBtn;
};

#endif
