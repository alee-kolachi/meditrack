#include "dialogs.h"
#include "theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDesktopServices>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFontDatabase>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPrintDialog>
#include <QPrinter>
#include <QPushButton>
#include <QRadioButton>
#include <QSet>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTextBrowser>
#include <QTextDocument>
#include <QUrl>
#include <QVBoxLayout>

static QDoubleSpinBox* moneyBox(double value) {
    QDoubleSpinBox* b = new QDoubleSpinBox;
    b->setRange(0.01, 1000000000);
    b->setDecimals(2);
    b->setValue(value);
    if (!currency().isEmpty()) b->setPrefix(currency() + " ");
    return b;
}

static QDoubleSpinBox* tempBox() {
    QDoubleSpinBox* b = new QDoubleSpinBox;
    b->setRange(-80, 30);
    b->setDecimals(1);
    b->setValue(5.0);
    b->setSuffix(QString::fromUtf8(" °C"));
    return b;
}

static QFormLayout* newForm() {
    QFormLayout* f = new QFormLayout;
    f->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    f->setHorizontalSpacing(14);
    f->setVerticalSpacing(10);
    f->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    return f;
}

static void alignLabels(QFormLayout* f) {
    for (int i = 0; i < f->rowCount(); i++) {
        QLayoutItem* it = f->itemAt(i, QFormLayout::LabelRole);
        if (it && it->widget()) it->widget()->setMinimumWidth(116);
    }
}

static QWidget* section(const QString& title, QFormLayout* form) {
    QWidget* w = new QWidget;
    QVBoxLayout* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(10);
    QLabel* t = makeLabel(title.toUpper(), "faint");
    t->setStyleSheet("font-weight:600; letter-spacing:0.5px;");
    v->addWidget(t);
    v->addLayout(form);
    return w;
}

// ============================================================
//  Add / edit batch
// ============================================================
Medicine* runBatchDialog(QWidget* parent, AppState& st, Medicine* editing) {
    QDialog dlg(parent);
    dlg.setWindowTitle(editing ? "Edit batch" : "Add batch");
    dlg.setMinimumWidth(520);

    QComboBox* type = new QComboBox;
    type->addItems({ "Over-the-counter (OTC)", "Prescription (Rx)", "Controlled drug",
                     "Cold-chain medicine", "Biologic vaccine" });
    QLineEdit* name = new QLineEdit;
    name->setPlaceholderText("e.g. Paracetamol 500mg");
    QLineEdit* batch = new QLineEdit;
    batch->setPlaceholderText("e.g. P-101");
    QSpinBox* qty = new QSpinBox;
    qty->setRange(0, 1000000);
    qty->setValue(100);
    QDoubleSpinBox* cost = moneyBox(1.00);
    QDoubleSpinBox* price = moneyBox(2.00);
    QLabel* marginLbl = makeLabel("", "faint");
    QDateEdit* expiry = new QDateEdit(toQDate(st.today.addDays(365)));
    expiry->setCalendarPopup(true);
    expiry->setDisplayFormat("dd MMM yyyy");
    expiry->setDateRange(QDate(1900, 1, 1), QDate(2200, 12, 31));
    QLabel* expiryLbl = makeLabel("", "faint");

    QFormLayout* f1 = newForm();
    f1->addRow("Type", type);
    f1->addRow("Name", name);
    f1->addRow("Batch number", batch);
    QFormLayout* f2 = newForm();
    f2->addRow(editing ? "On hand" : "Quantity", qty);
    f2->addRow("Unit cost", cost);
    f2->addRow("Retail price", price);
    f2->addRow(" ", marginLbl);
    f2->addRow("Expiry date", expiry);
    f2->addRow(" ", expiryLbl);

    // ---- type-specific pages ----
    QStackedWidget* pages = new QStackedWidget;
    auto page = [&](QFormLayout*& f) {
        QWidget* w = new QWidget;
        f = newForm();
        f->setContentsMargins(0, 0, 0, 0);
        w->setLayout(f);
        pages->addWidget(w);
    };
    QFormLayout *fOtc, *fRx, *fCtrl, *fCold, *fVax;
    page(fOtc);
    QSpinBox* minAge = new QSpinBox;
    minAge->setRange(0, 99);
    minAge->setSpecialValueText("No limit");
    fOtc->addRow("Minimum age", minAge);

    page(fRx);
    QLineEdit* rxClass = new QLineEdit;
    rxClass->setPlaceholderText("e.g. Antibiotic");
    fRx->addRow("Drug class", rxClass);

    page(fCtrl);
    QLineEdit* ctrlClass = new QLineEdit;
    ctrlClass->setPlaceholderText("e.g. Opioid");
    QSpinBox* sched = new QSpinBox;
    sched->setRange(1, 5);
    sched->setValue(2);
    QSpinBox* maxQty = new QSpinBox;
    maxQty->setRange(1, 1000);
    maxQty->setValue(5);
    fCtrl->addRow("Drug class", ctrlClass);
    fCtrl->addRow("Schedule", sched);
    fCtrl->addRow("Max per sale", maxQty);

    page(fCold);
    QDoubleSpinBox* coldTemp = tempBox();
    QCheckBox* coldIntact = new QCheckBox("Cold chain intact");
    coldIntact->setChecked(true);
    fCold->addRow("Storage temp.", coldTemp);
    fCold->addRow(" ", coldIntact);

    page(fVax);
    QLineEdit* vaxClass = new QLineEdit("Vaccine");
    QDoubleSpinBox* vaxTemp = tempBox();
    QCheckBox* vaxIntact = new QCheckBox("Cold chain intact");
    vaxIntact->setChecked(true);
    QSpinBox* doses = new QSpinBox;
    doses->setRange(1, 100);
    fVax->addRow("Drug class", vaxClass);
    fVax->addRow("Storage temp.", vaxTemp);
    fVax->addRow(" ", vaxIntact);
    fVax->addRow("Doses per vial", doses);

    QObject::connect(type, QOverload<int>::of(&QComboBox::currentIndexChanged), pages, &QStackedWidget::setCurrentIndex);

    // ---- prefill for edit (dynamic_cast finds the real type) ----
    if (editing) {
        Medicine* m = editing;
        name->setText(qs(m->getName()));
        batch->setText(qs(m->getBatch()));
        qty->setValue(m->getQuantity());
        cost->setValue(m->getUnitCost());
        price->setValue(m->getRetailPrice());
        expiry->setDate(toQDate(m->getExpiry()));
        if (BiologicVaccine* v = dynamic_cast<BiologicVaccine*>(m)) {
            type->setCurrentIndex(4);
            vaxClass->setText(qs(v->getDrugClass()));
            vaxTemp->setValue(v->getStorageTemp());
            vaxIntact->setChecked(v->isColdChainIntact());
            doses->setValue(v->getDosesPerVial());
        }
        else if (ControlledMedicine* c = dynamic_cast<ControlledMedicine*>(m)) {
            type->setCurrentIndex(2);
            ctrlClass->setText(qs(c->getDrugClass()));
            sched->setValue(c->getSchedule());
            maxQty->setValue(c->getMaxPerSale());
        }
        else if (PrescriptionMedicine* p = dynamic_cast<PrescriptionMedicine*>(m)) {
            type->setCurrentIndex(1);
            rxClass->setText(qs(p->getDrugClass()));
        }
        else if (ColdChainMedicine* cc = dynamic_cast<ColdChainMedicine*>(m)) {
            type->setCurrentIndex(3);
            coldTemp->setValue(cc->getStorageTemp());
            coldIntact->setChecked(cc->isColdChainIntact());
        }
        else if (OTCMedicine* o = dynamic_cast<OTCMedicine*>(m)) {
            type->setCurrentIndex(0);
            minAge->setValue(o->getMinAge());
        }
        type->setEnabled(false);
        type->setToolTip("The type of an existing batch can't be changed.");
    }

    auto updateHints = [=, &st]() {
        double c = cost->value(), p = price->value();
        if (p < c) {
            marginLbl->setText("Price is below cost");
            marginLbl->setStyleSheet(QString("color:%1;").arg(Theme::Danger));
        }
        else {
            marginLbl->setText(QString("Margin %1%  ·  %2 profit per unit")
                .arg(QString::number((p - c) * 100 / p, 'f', 1)).arg(fmtMoney(p - c)));
            marginLbl->setStyleSheet("");
        }
        int days = toDate(expiry->date()).toDays() - st.today.toDays();
        if (days < 0) {
            expiryLbl->setText("Already expired, " + daysText(days));
            expiryLbl->setStyleSheet(QString("color:%1;").arg(Theme::Danger));
        }
        else {
            expiryLbl->setText("Expires " + daysText(days) + (days <= 30 ? ", clearance pricing applies" : ""));
            expiryLbl->setStyleSheet(days <= 30 ? QString("color:%1;").arg(Theme::Warn) : QString());
        }
    };
    QObject::connect(cost, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg, updateHints);
    QObject::connect(price, QOverload<double>::of(&QDoubleSpinBox::valueChanged), &dlg, updateHints);
    QObject::connect(expiry, &QDateEdit::dateChanged, &dlg, updateHints);
    updateHints();

    QLabel* error = makeLabel("", "noticeBad");
    error->setWordWrap(true);
    error->hide();

    QPushButton* cancel = makeButton("Cancel");
    QPushButton* ok = makeButton(editing ? "Save changes" : "Add batch", "primary");
    ok->setDefault(true);
    QHBoxLayout* buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(cancel);
    buttons->addWidget(ok);

    QVBoxLayout* root = new QVBoxLayout(&dlg);
    root->setContentsMargins(24, 22, 24, 20);
    root->setSpacing(18);
    root->addWidget(makeLabel(editing ? "Edit batch" : "New batch", "h1"));
    root->addWidget(section("Product", f1));
    root->addWidget(section("Stock, pricing and expiry", f2));
    QFormLayout* holder = newForm();
    holder->addRow(pages);
    root->addWidget(section("Type details", holder));
    root->addWidget(error);
    root->addLayout(buttons);

    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &dlg, [&]() {
        QString problem;
        QString n = name->text().trimmed(), b = batch->text().trimmed();
        int t = type->currentIndex();
        bool clash = false;
        for (Medicine* m : st.stock) {
            if (m == editing) continue;
            if (toLower(m->getName()) == n.toLower().toStdString() && toLower(m->getBatch()) == b.toLower().toStdString())
                clash = true;
        }
        if (n.isEmpty()) problem = "Enter the medicine name.";
        else if (b.isEmpty()) problem = "Enter the batch number.";
        else if (clash) problem = "A batch with this name and number already exists. Restock it instead.";
        else if (price->value() < cost->value()) problem = "The retail price must be at least the unit cost.";
        else if ((t == 1 && rxClass->text().trimmed().isEmpty()) || (t == 2 && ctrlClass->text().trimmed().isEmpty())
            || (t == 4 && vaxClass->text().trimmed().isEmpty()))
            problem = "Enter the drug class.";
        if (!problem.isEmpty()) {
            error->setText(problem);
            error->show();
            return;
        }
        dlg.accept();
    });

    for (QFormLayout* f : { f1, f2, fOtc, fRx, fCtrl, fCold, fVax }) alignLabels(f);
    if (dlg.exec() != QDialog::Accepted) return nullptr;

    std::string n = name->text().trimmed().toStdString();
    std::string b = batch->text().trimmed().toStdString();
    Date e = toDate(expiry->date());

    if (editing) {
        Medicine* m = editing;
        m->setName(n);
        m->setBatch(b);
        m->setQuantity(qty->value());
        m->setPricing(cost->value(), price->value());
        m->setExpiry(e);
        if (BiologicVaccine* v = dynamic_cast<BiologicVaccine*>(m)) {
            v->setDrugClass(vaxClass->text().trimmed().toStdString());
            v->setStorageTemp(vaxTemp->value());
            v->setColdChainIntact(vaxIntact->isChecked());
            v->setDosesPerVial(doses->value());
        }
        else if (ControlledMedicine* c = dynamic_cast<ControlledMedicine*>(m)) {
            c->setDrugClass(ctrlClass->text().trimmed().toStdString());
            c->setSchedule(sched->value());
            c->setMaxPerSale(maxQty->value());
        }
        else if (PrescriptionMedicine* p = dynamic_cast<PrescriptionMedicine*>(m)) {
            p->setDrugClass(rxClass->text().trimmed().toStdString());
        }
        else if (ColdChainMedicine* cc = dynamic_cast<ColdChainMedicine*>(m)) {
            cc->setStorageTemp(coldTemp->value());
            cc->setColdChainIntact(coldIntact->isChecked());
        }
        else if (OTCMedicine* o = dynamic_cast<OTCMedicine*>(m)) {
            o->setMinAge(minAge->value());
        }
        return m;
    }

    int id = nextFreeId(st.stock);
    int q = qty->value();
    double c = cost->value(), p = price->value();
    switch (type->currentIndex()) {
    case 0: return new OTCMedicine(id, n, b, q, c, p, e, minAge->value());
    case 1: return new PrescriptionMedicine(id, n, b, q, c, p, e, rxClass->text().trimmed().toStdString());
    case 2: return new ControlledMedicine(id, n, b, q, c, p, e, ctrlClass->text().trimmed().toStdString(),
                sched->value(), maxQty->value());
    case 3: return new ColdChainMedicine(id, n, b, q, c, p, e, coldTemp->value(), coldIntact->isChecked());
    default: return new BiologicVaccine(id, n, b, q, c, p, e, vaxClass->text().trimmed().toStdString(),
                vaxTemp->value(), vaxIntact->isChecked(), doses->value());
    }
}

// ============================================================
//  Restock (uses both overloads of restock)
// ============================================================
bool runRestockDialog(QWidget* parent, AppState& st, int preselectId) {
    if (st.stock.empty()) {
        QMessageBox::information(parent, "Restock", "The inventory is empty. Add a batch first.");
        return false;
    }
    QDialog dlg(parent);
    dlg.setWindowTitle("Restock");
    dlg.setMinimumWidth(440);

    QRadioButton* byId = new QRadioButton("By batch ID");
    QRadioButton* byName = new QRadioButton("By name");
    byId->setChecked(true);
    QComboBox* idBox = new QComboBox;
    for (Medicine* m : st.stock)
        idBox->addItem(QString("%1  ·  %2  ·  %3").arg(m->getId()).arg(qs(m->getName()), qs(m->getBatch())), m->getId());
    if (preselectId > 0) {
        int i = idBox->findData(preselectId);
        if (i >= 0) idBox->setCurrentIndex(i);
    }
    QComboBox* nameBox = new QComboBox;
    nameBox->setEditable(true);
    QSet<QString> seen;
    for (Medicine* m : st.stock) {
        QString n = qs(m->getName());
        if (!seen.contains(n.toLower())) { seen.insert(n.toLower()); nameBox->addItem(n); }
    }
    nameBox->setEnabled(false);
    QSpinBox* qty = new QSpinBox;
    qty->setRange(1, 1000000);
    qty->setValue(50);
    QLabel* preview = makeLabel("", "faint");
    preview->setWordWrap(true);

    auto update = [=, &st]() {
        idBox->setEnabled(byId->isChecked());
        nameBox->setEnabled(byName->isChecked());
        int idx = byId->isChecked() ? searchMedicine(st.stock, idBox->currentData().toInt())
                                    : searchMedicine(st.stock, nameBox->currentText().trimmed().toStdString());
        if (idx < 0) { preview->setText("No matching batch."); return; }
        Medicine* m = st.stock[idx];
        QString t = QString("%1, batch %2: %3 in stock, %4 after restock.")
            .arg(qs(m->getName()), qs(m->getBatch())).arg(m->getQuantity()).arg(m->getQuantity() + qty->value());
        if (byName->isChecked()) t += " (By name picks the batch with the latest expiry.)";
        if (m->isExpired(st.today)) t = "This batch has expired and can't be restocked.";
        preview->setText(t);
    };
    QObject::connect(byId, &QRadioButton::toggled, &dlg, update);
    QObject::connect(idBox, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, update);
    QObject::connect(nameBox, &QComboBox::currentTextChanged, &dlg, update);
    QObject::connect(qty, QOverload<int>::of(&QSpinBox::valueChanged), &dlg, update);
    update();

    QFormLayout* f = newForm();
    f->addRow(byId, idBox);
    f->addRow(byName, nameBox);
    f->addRow("Units received", qty);

    QPushButton* cancel = makeButton("Cancel");
    QPushButton* ok = makeButton("Restock", "primary");
    ok->setDefault(true);
    QHBoxLayout* buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(cancel);
    buttons->addWidget(ok);
    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);

    QVBoxLayout* root = new QVBoxLayout(&dlg);
    root->setContentsMargins(24, 22, 24, 20);
    root->setSpacing(16);
    root->addWidget(makeLabel("Restock", "h1"));
    root->addLayout(f);
    root->addWidget(preview);
    root->addLayout(buttons);

    if (dlg.exec() != QDialog::Accepted) return false;

    std::string msg;
    bool done;
    int idx;
    if (byId->isChecked()) {
        int id = idBox->currentData().toInt();
        done = restock(st.stock, st.today, id, qty->value(), msg);                 // overload (int)
        idx = searchMedicine(st.stock, id);
    }
    else {
        std::string n = nameBox->currentText().trimmed().toStdString();
        done = restock(st.stock, st.today, n, qty->value(), msg);                  // overload (string)
        idx = searchMedicine(st.stock, n);
    }
    if (!done) {
        QMessageBox::warning(parent, "Restock failed", qs(msg));
        return false;
    }
    Medicine* m = st.stock[idx];
    st.addLog("RESTOCK", m, qty->value(), m->getUnitCost(), qty->value() * m->getUnitCost(), 0,
        "Now " + std::to_string(m->getQuantity()) + " in stock");
    return true;
}

// ============================================================
//  Settings
// ============================================================
bool runSettingsDialog(QWidget* parent, Settings& s, const QString& dataFolder) {
    QDialog dlg(parent);
    dlg.setWindowTitle("Settings");
    dlg.setMinimumWidth(460);
    QLineEdit* name = new QLineEdit(s.pharmacyName);
    QLineEdit* cur = new QLineEdit(s.currency);
    cur->setPlaceholderText("e.g. Rs, $, EUR (leave empty for none)");
    QSpinBox* low = new QSpinBox;
    low->setRange(0, 100000);
    low->setValue(s.lowStock);
    low->setSuffix(" units");
    QCheckBox* autosave = new QCheckBox("Save automatically after every change");
    autosave->setChecked(s.autosave);
    QLabel* folder = makeLabel(dataFolder, "faint");
    folder->setWordWrap(true);
    folder->setTextInteractionFlags(Qt::TextSelectableByMouse);
    QPushButton* open = makeButton("Show in Finder");
#ifdef Q_OS_WIN
    open->setText("Show in Explorer");
#endif
    QObject::connect(open, &QPushButton::clicked, &dlg, [dataFolder]() {
        QDesktopServices::openUrl(QUrl::fromLocalFile(dataFolder));
    });

    QFormLayout* f1 = newForm();
    f1->addRow("Pharmacy name", name);
    f1->addRow("Currency", cur);
    QFormLayout* f2 = newForm();
    f2->addRow("Low stock at", low);
    f2->addRow("", autosave);
    QFormLayout* f3 = newForm();
    f3->addRow(folder);
    f3->addRow(open);

    QPushButton* cancel = makeButton("Cancel");
    QPushButton* ok = makeButton("Save", "primary");
    ok->setDefault(true);
    QHBoxLayout* buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(cancel);
    buttons->addWidget(ok);
    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);

    QVBoxLayout* root = new QVBoxLayout(&dlg);
    root->setContentsMargins(24, 22, 24, 20);
    root->setSpacing(18);
    root->addWidget(makeLabel("Settings", "h1"));
    root->addWidget(section("Receipts", f1));
    root->addWidget(section("Inventory", f2));
    root->addWidget(section("Data folder", f3));
    root->addLayout(buttons);

    if (dlg.exec() != QDialog::Accepted) return false;
    s.pharmacyName = name->text().trimmed().isEmpty() ? QString("MediTrack Pharmacy") : name->text().trimmed();
    s.currency = cur->text().trimmed();
    s.lowStock = low->value();
    s.autosave = autosave->isChecked();
    return true;
}

// ============================================================
//  Receipt & PDF
// ============================================================
static void printDocument(QTextDocument& doc, QPrinter& printer) {
    doc.print(&printer);
}

void exportPdf(QWidget* parent, const QString& suggestedName, const QString& content, bool plainText) {
    QString path = QFileDialog::getSaveFileName(parent, "Export PDF", suggestedName, "PDF files (*.pdf)");
    if (path.isEmpty()) return;
    if (!path.endsWith(".pdf", Qt::CaseInsensitive)) path += ".pdf";
    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(path);
    QTextDocument doc;
    if (plainText) {
        QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
        mono.setPointSize(8);
        doc.setDefaultFont(mono);
        doc.setPlainText(content);
    }
    else {
        doc.setHtml(content);
    }
    printDocument(doc, printer);
}

void showReceipt(QWidget* parent, const QString& html) {
    QDialog dlg(parent);
    dlg.setWindowTitle("Receipt");
    dlg.resize(420, 560);
    QTextBrowser* view = new QTextBrowser;
    view->setHtml(html);
    view->setStyleSheet("QTextBrowser { background:white; border:1px solid #E3E1DB; border-radius:6px; padding:14px; }");
    QPushButton* print = makeButton("Print...");
    QPushButton* pdf = makeButton("Save PDF...");
    QPushButton* done = makeButton("Done", "primary");
    done->setDefault(true);
    QHBoxLayout* buttons = new QHBoxLayout;
    buttons->addWidget(print);
    buttons->addWidget(pdf);
    buttons->addStretch();
    buttons->addWidget(done);
    QVBoxLayout* root = new QVBoxLayout(&dlg);
    root->setContentsMargins(18, 18, 18, 16);
    root->setSpacing(12);
    QLabel* ok = makeLabel("Sale completed", "noticeGood");
    root->addWidget(ok);
    root->addWidget(view, 1);
    root->addLayout(buttons);
    QObject::connect(done, &QPushButton::clicked, &dlg, &QDialog::accept);
    QObject::connect(pdf, &QPushButton::clicked, &dlg, [&]() { exportPdf(&dlg, "receipt.pdf", html, false); });
    QObject::connect(print, &QPushButton::clicked, &dlg, [&]() {
        QPrinter printer(QPrinter::HighResolution);
        QPrintDialog pd(&printer, &dlg);
        if (pd.exec() != QDialog::Accepted) return;
        QTextDocument doc;
        doc.setHtml(html);
        printDocument(doc, printer);
    });
    dlg.exec();
}
