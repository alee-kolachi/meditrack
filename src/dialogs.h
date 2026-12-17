#ifndef MEDITRACK_DIALOGS_H
#define MEDITRACK_DIALOGS_H

#include <QString>

#include "ui.h"

class QWidget;

// Add a new batch (editing == nullptr) or edit an existing one.
// Returns the new medicine (add), the edited one (edit) or nullptr if cancelled.
Medicine* runBatchDialog(QWidget* parent, AppState& st, Medicine* editing);

// Restock by ID or by name (both overloads of restock). Returns true if stock changed.
bool runRestockDialog(QWidget* parent, AppState& st, int preselectId);

struct Settings {
    QString pharmacyName;
    QString currency;
    int lowStock;
    bool autosave;
};
bool runSettingsDialog(QWidget* parent, Settings& s, const QString& dataFolder);

// Shows a printable receipt.
void showReceipt(QWidget* parent, const QString& html);

// Saves HTML or plain text as a PDF chosen by the user.
void exportPdf(QWidget* parent, const QString& suggestedName, const QString& html, bool plainText);

#endif
