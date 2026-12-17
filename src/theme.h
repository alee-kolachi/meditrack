#ifndef MEDITRACK_THEME_H
#define MEDITRACK_THEME_H

#include <QApplication>
#include <QPalette>
#include <QStyleFactory>

// Colour tokens (also used from C++ code for painting).
namespace Theme {
const char* const Bg = "#F5F5F2";
const char* const Sidebar = "#ECEBE6";
const char* const Surface = "#FFFFFF";
const char* const Border = "#E3E1DB";
const char* const BorderStrong = "#CFCCC4";
const char* const Text = "#1D1D1B";
const char* const Muted = "#6E6C66";
const char* const Faint = "#A3A099";
const char* const Accent = "#1E5E3B";
const char* const AccentSoft = "#E5EEE8";
const char* const Danger = "#B3261E";
const char* const Warn = "#A15C07";
const char* const Ok = "#2E7D4F";
const char* const Info = "#3D5A80";
}

inline void applyTheme(QApplication* app) {
    app->setStyle(QStyleFactory::create("Fusion"));

    QPalette p;
    p.setColor(QPalette::Window, QColor(Theme::Bg));
    p.setColor(QPalette::WindowText, QColor(Theme::Text));
    p.setColor(QPalette::Base, QColor(Theme::Surface));
    p.setColor(QPalette::AlternateBase, QColor("#FAFAF8"));
    p.setColor(QPalette::Text, QColor(Theme::Text));
    p.setColor(QPalette::Button, QColor(Theme::Surface));
    p.setColor(QPalette::ButtonText, QColor(Theme::Text));
    p.setColor(QPalette::Highlight, QColor(Theme::AccentSoft));
    p.setColor(QPalette::HighlightedText, QColor(Theme::Text));
    p.setColor(QPalette::ToolTipBase, QColor(Theme::Text));
    p.setColor(QPalette::ToolTipText, QColor("#FFFFFF"));
    p.setColor(QPalette::PlaceholderText, QColor(Theme::Faint));
    p.setColor(QPalette::Disabled, QPalette::Text, QColor(Theme::Faint));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(Theme::Faint));
    app->setPalette(p);

    QFont f = app->font();
#ifdef Q_OS_MAC
    f.setPointSize(13);
#else
    f.setPointSize(10);
#endif
    app->setFont(f);

    app->setStyleSheet(R"(
QWidget { color: #1D1D1B; }
QToolTip { background: #1D1D1B; color: white; border: none; padding: 4px 6px; }

/* ---------- sidebar ---------- */
#sidebar { background: #ECEBE6; border-right: 1px solid #E3E1DB; }
#brand { font-size: 15px; font-weight: 700; letter-spacing: 0.2px; }
#brandSub { color: #6E6C66; font-size: 12px; }
#sideCaption { color: #A3A099; font-size: 11px; font-weight: 600; }
QPushButton#nav { text-align: left; padding: 7px 10px; border: 1px solid transparent;
    border-radius: 6px; background: transparent; color: #3A3936; }
QPushButton#nav:hover { background: #E2E1DB; }
QPushButton#nav:checked { background: #FFFFFF; border-color: #E3E1DB; color: #1D1D1B; font-weight: 600; }
#saveState { color: #6E6C66; font-size: 12px; }

/* ---------- typography ---------- */
#h1 { font-size: 21px; font-weight: 650; }
#h2 { font-size: 14px; font-weight: 600; }
#muted { color: #6E6C66; }
#faint { color: #A3A099; font-size: 12px; }
#kpiTitle { color: #6E6C66; font-size: 12px; }
#kpiValue { font-size: 22px; font-weight: 600; }
#kpiSub { color: #A3A099; font-size: 12px; }
#factKey { color: #6E6C66; }
#notice { background: #FBF3E6; color: #7A4505; border: 1px solid #F0DDBE; border-radius: 6px; padding: 8px 10px; }
#noticeBad { background: #FBEDEC; color: #8C1D18; border: 1px solid #F1CFCC; border-radius: 6px; padding: 8px 10px; }
#noticeGood { background: #EAF3EE; color: #1E5E3B; border: 1px solid #CFE3D7; border-radius: 6px; padding: 8px 10px; }

/* ---------- surfaces ---------- */
QFrame#panel { background: #FFFFFF; border: 1px solid #E3E1DB; border-radius: 8px; }
QFrame#rule { background: #E3E1DB; max-height: 1px; min-height: 1px; border: none; }

/* ---------- buttons ---------- */
QPushButton { background: #FFFFFF; border: 1px solid #CFCCC4; border-radius: 6px; padding: 6px 12px; }
QPushButton:hover { border-color: #A3A099; }
QPushButton:pressed { background: #F0EFEA; }
QPushButton:disabled { color: #A3A099; border-color: #E3E1DB; }
QPushButton#primary { background: #1E5E3B; border-color: #1E5E3B; color: white; font-weight: 600; }
QPushButton#primary:hover { background: #174A2E; }
QPushButton#primary:disabled { background: #A9C2B3; border-color: #A9C2B3; }
QPushButton#danger { color: #B3261E; }
QPushButton#danger:hover { border-color: #B3261E; }
QPushButton#link { border: none; background: transparent; color: #1E5E3B; padding: 2px 4px; }
QPushButton#link:hover { text-decoration: underline; }
QPushButton#seg { border: none; border-radius: 5px; background: transparent; padding: 5px 11px; color: #3A3936; }
QPushButton#seg:checked { background: #FFFFFF; color: #1D1D1B; font-weight: 600; border: 1px solid #DDDBD4; }
QFrame#segWrap { background: #ECEBE6; border-radius: 7px; }

/* ---------- inputs ---------- */
QLineEdit, QSpinBox, QDoubleSpinBox, QDateEdit, QComboBox {
    background: #FFFFFF; border: 1px solid #CFCCC4; border-radius: 6px; padding: 5px 8px; min-height: 18px; }
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QDateEdit:focus, QComboBox:focus { border-color: #1E5E3B; }
QAbstractSpinBox::up-button, QAbstractSpinBox::down-button { width: 0; border: none; }
QCheckBox { spacing: 8px; }

/* ---------- tables & lists ---------- */
QTableView, QTableWidget, QListWidget { background: #FFFFFF; border: none; outline: 0; }
QTableView::item, QTableWidget::item { padding: 0 8px; border-bottom: 1px solid #F0EFEA; }
QTableView::item:selected, QTableWidget::item:selected { background: #E5EEE8; color: #1D1D1B; }
QListWidget::item { padding: 8px 10px; border-bottom: 1px solid #F0EFEA; }
QListWidget::item:selected { background: #E5EEE8; color: #1D1D1B; }
QHeaderView::section { background: #FFFFFF; color: #6E6C66; font-weight: 600; font-size: 12px;
    border: none; border-bottom: 1px solid #E3E1DB; padding: 7px 8px; }
QPlainTextEdit { background: #FFFFFF; border: none; }
QScrollBar:vertical { width: 10px; background: transparent; }
QScrollBar::handle:vertical { background: #D6D4CD; border-radius: 4px; min-height: 30px; margin: 2px; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; width: 0; }
QScrollBar:horizontal { height: 10px; background: transparent; }
QScrollBar::handle:horizontal { background: #D6D4CD; border-radius: 4px; min-width: 30px; margin: 2px; }
QSplitter::handle { background: transparent; }
QMenu { background: white; border: 1px solid #E3E1DB; padding: 4px; }
QMenu::item { padding: 5px 18px; border-radius: 4px; }
QMenu::item:selected { background: #E5EEE8; color: #1D1D1B; }
QStatusBar { background: #F5F5F2; color: #6E6C66; }
)");
}

#endif
