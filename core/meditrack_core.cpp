#include "meditrack_core.h"

#include <cctype>
#include <cstdlib>
#include <iomanip>
#include <sstream>

using namespace std;

// ============================================================
//  Helpers
// ============================================================
string toLower(string s) {
    for (int i = 0; i < (int)s.size(); i++) s[i] = (char)tolower((unsigned char)s[i]);
    return s;
}

bool isLeapYear(int y) {
    return (y % 4 == 0 && y % 100 != 0) || (y % 400 == 0);
}

int daysInMonth(int m, int y) {
    int d[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (m == 2 && isLeapYear(y)) return 29;
    return d[m - 1];
}

bool isValidDate(int d, int m, int y) {
    if (y < 1900 || y > 2200) return false;
    if (m < 1 || m > 12) return false;
    if (d < 1 || d > daysInMonth(m, y)) return false;
    return true;
}

string money(double v) {
    ostringstream s;
    s << fixed << setprecision(2) << v;
    return s.str();
}

// ============================================================
//  Date
// ============================================================
Date Date::addDays(int n) const {
    Date r = *this;
    while (n > 0) {
        r.day++;
        if (r.day > daysInMonth(r.month, r.year)) {
            r.day = 1;
            r.month++;
            if (r.month > 12) { r.month = 1; r.year++; }
        }
        n--;
    }
    while (n < 0) {
        r.day--;
        if (r.day < 1) {
            r.month--;
            if (r.month < 1) { r.month = 12; r.year--; }
            r.day = daysInMonth(r.month, r.year);
        }
        n++;
    }
    return r;
}

string Date::toString() const {
    string s = "";
    if (day < 10) s += "0";
    s += to_string(day) + "-";
    if (month < 10) s += "0";
    s += to_string(month) + "-" + to_string(year);
    return s;
}

// ============================================================
//  Medicine::canSell (base checks, reused by derived classes)
// ============================================================
bool Medicine::canSell(int qty, Date today, bool rxShown, string& msg) const {
    (void)rxShown;
    msg = "";
    if (qty <= 0) {
        msg = "SALE BLOCKED: quantity must be at least 1.";
        return false;
    }
    if (isExpired(today)) {
        msg = "SALE BLOCKED: " + name + " (batch " + batch + ") EXPIRED on " +
            expiry.toString() + ". Selling expired medicine is not allowed.";
        return false;
    }
    if (qty > quantity) {
        msg = "SALE BLOCKED: only " + to_string(quantity) + " unit(s) in stock.";
        return false;
    }
    if (isNearExpiry(today)) {
        msg = "WARNING: this batch expires in " + to_string(daysLeft(today)) + " day(s). ";
        if (getDiscountPercent() > 0)
            msg += "Clearance discount of " + to_string((int)getDiscountPercent()) + "% applied.";
        else
            msg += "No discount for this category.";
    }
    return true;
}

// ============================================================
//  FRIEND CLASS report
// ============================================================
void ExpiryAndLossAuditor::report(ostream& out, vector<Medicine*>& stock, Date today,
    double writtenOff) {
    int n = (int)stock.size();
    double totalCost = 0, totalRetail = 0;
    double expiredLoss = 0, expiredRetail = 0;
    double nearCost = 0, nearRevenue = 0;
    int expiredCount = 0, nearCount = 0;

    out << fixed << setprecision(2);
    out << "=========== EXPIRY & FINANCIAL LOSS AUDIT REPORT ===========\n";
    out << "Audit date: " << today.toString() << "\n";

    // ---- Expired stock ----
    out << "\n--- EXPIRED STOCK (sale blocked) ---\n";
    for (int i = 0; i < n; i++) {
        Medicine* m = stock[i];
        totalCost += m->quantity * m->unitCost;          // private access (friend)
        totalRetail += m->quantity * m->retailPrice;
        int days = m->expiry.toDays() - today.toDays();
        if (m->quantity > 0 && days < 0) {
            double loss = m->quantity * m->unitCost;
            out << "ID " << m->id << " | " << m->name << " | batch " << m->batch
                << " | qty " << m->quantity << " | expired " << (-days)
                << " day(s) ago | loss at cost: " << loss << "\n";
            expiredCount++;
            expiredLoss += loss;
            expiredRetail += m->quantity * m->retailPrice;
        }
    }
    if (expiredCount == 0) out << "No expired stock on the shelves.\n";

    // ---- Near-expiry stock ----
    out << "\n--- NEAR-EXPIRY ALERTS (expire within 30 days) ---\n";
    for (int i = 0; i < n; i++) {
        Medicine* m = stock[i];
        int days = m->expiry.toDays() - today.toDays();
        if (m->quantity > 0 && days >= 0 && days <= 30) {
            double rate = m->getDiscountPercent();       // virtual function
            double clearPrice = m->retailPrice * (1.0 - rate / 100.0);
            double cost = m->quantity * m->unitCost;
            double revenue = m->quantity * clearPrice;
            string action;
            if (rate > 0) action = "Sell at " + to_string((int)rate) + "% discount";
            else action = "Dispense first / return to supplier";
            out << "ID " << m->id << " | " << m->name << " | batch " << m->batch
                << " | qty " << m->quantity << " | " << days << " day(s) left\n"
                << "     cost at risk: " << cost << " | clearance price: " << clearPrice
                << " | recoverable revenue: " << revenue << " | action: " << action << "\n";
            nearCount++;
            nearCost += cost;
            nearRevenue += revenue;
        }
    }
    if (nearCount == 0) out << "No stock is expiring within 30 days.\n";

    // ---- Summary ----
    out << "\n--- SUMMARY ---\n";
    out << "Total stock value (cost)   : " << totalCost << "\n";
    out << "Total stock value (retail) : " << totalRetail << "\n";
    out << "Expired batches            : " << expiredCount << "\n";
    out << "LOSS on expired stock      : " << expiredLoss << " (at cost)\n";
    out << "Retail value lost          : " << expiredRetail << "\n";
    if (totalCost > 0)
        out << "Expired % of stock value   : " << (expiredLoss * 100.0 / totalCost) << "%\n";
    out << "Loss already written off   : " << writtenOff << "\n";
    out << "Near-expiry batches        : " << nearCount << "\n";
    out << "Cost at risk (near expiry) : " << nearCost << "\n";
    out << "Revenue recoverable if cleared now: " << nearRevenue << "\n";
    out << "Projected loss if no action: " << (expiredLoss + nearCost) << "\n";
    out << "Projected loss if cleared  : " << expiredLoss << "\n";

    out << "\n--- RECOMMENDATIONS ---\n";
    if (expiredCount > 0)
        out << "* Remove expired stock (\"Write off expired\") and ask suppliers about returns.\n";
    if (nearCount > 0)
        out << "* Put near-expiry batches at the front and apply the discounts to save about "
            << nearRevenue << " in revenue.\n";
    if (expiredCount == 0 && nearCount == 0)
        out << "* No action needed right now.\n";
    out << "=============================================================\n";
}

// ============================================================
//  Inventory functions
// ============================================================
void freeAll(vector<Medicine*>& stock) {
    for (int i = 0; i < (int)stock.size(); i++) delete stock[i];   // virtual destructor
    stock.clear();
}

int nextFreeId(vector<Medicine*>& stock) {
    int maxId = 0;
    for (int i = 0; i < (int)stock.size(); i++)
        if (stock[i]->getId() > maxId) maxId = stock[i]->getId();
    return maxId + 1;
}

bool batchExists(vector<Medicine*>& stock, string name, string batch) {
    for (int i = 0; i < (int)stock.size(); i++) {
        if (toLower(stock[i]->getName()) == toLower(name) &&
            toLower(stock[i]->getBatch()) == toLower(batch)) return true;
    }
    return false;
}

int searchMedicine(vector<Medicine*>& stock, int id) {
    for (int i = 0; i < (int)stock.size(); i++)
        if (stock[i]->getId() == id) return i;
    return -1;
}

// If several batches have the same name, returns the one with the LATEST expiry.
int searchMedicine(vector<Medicine*>& stock, string name) {
    int best = -1;
    for (int i = 0; i < (int)stock.size(); i++) {
        if (toLower(stock[i]->getName()) == toLower(name)) {
            if (best == -1 || stock[i]->getExpiry().toDays() > stock[best]->getExpiry().toDays())
                best = i;
        }
    }
    return best;
}

static bool doRestock(Medicine* m, Date today, int qty, string& msg) {
    if (qty <= 0) {
        msg = "Quantity must be at least 1.";
        return false;
    }
    if (m->isExpired(today)) {
        msg = "Batch " + m->getBatch() + " is expired. Cannot add stock to it.\n"
            "Add a new batch with a fresh expiry date instead.";
        return false;
    }
    m->addStock(qty);
    msg = "Restocked " + m->getName() + " (batch " + m->getBatch() + ") by " + to_string(qty) +
        ". New quantity: " + to_string(m->getQuantity());
    return true;
}

bool restock(vector<Medicine*>& stock, Date today, int id, int qty, string& msg) {
    int idx = searchMedicine(stock, id);
    if (idx < 0) { msg = "No medicine with ID " + to_string(id) + "."; return false; }
    return doRestock(stock[idx], today, qty, msg);
}

bool restock(vector<Medicine*>& stock, Date today, string name, int qty, string& msg) {
    int idx = searchMedicine(stock, name);
    if (idx < 0) { msg = "No medicine named \"" + name + "\"."; return false; }
    return doRestock(stock[idx], today, qty, msg);
}

bool sellMedicine(vector<Medicine*>& stock, int id, int qty, bool rxShown, Date today,
    Metrics& metrics, string& msg) {
    int idx = searchMedicine(stock, id);
    if (idx < 0) { msg = "No medicine with that ID."; return false; }
    Medicine* m = stock[idx];

    if (!m->requiresPrescription() || m->isExpired(today)) rxShown = true;

    string warn;
    if (!m->canSell(qty, today, rxShown, warn)) {      // RUNTIME POLYMORPHISM
        msg = warn;
        if (m->isExpired(today)) {
            metrics.blockedTries++;
            metrics.blockedValue += qty * m->getRetailPrice();
        }
        return false;
    }

    double unitPrice = m->getCurrentPrice(today);
    double total = unitPrice * qty;
    m->reduceStock(qty);
    metrics.revenue += total;
    metrics.costOfSold += qty * m->getUnitCost();
    metrics.discountGiven += (m->getRetailPrice() - unitPrice) * qty;
    metrics.sales++;

    msg = "Sold " + to_string(qty) + " x " + m->getName() + " at " + money(unitPrice) +
        " each = " + money(total) + ".\nRemaining stock: " + to_string(m->getQuantity());
    if (warn != "") msg += "\n\n" + warn;
    return true;
}

bool removeBatch(vector<Medicine*>& stock, int id) {
    int idx = searchMedicine(stock, id);
    if (idx < 0) return false;
    delete stock[idx];
    stock.erase(stock.begin() + idx);
    return true;
}

double writeOffExpired(vector<Medicine*>& stock, Date today, Metrics& metrics, int& removed) {
    removed = 0;
    double loss = 0;
    int i = 0;
    while (i < (int)stock.size()) {
        if (stock[i]->isExpired(today)) {
            loss += stock[i]->getQuantity() * stock[i]->getUnitCost();
            delete stock[i];
            stock.erase(stock.begin() + i);
            removed++;
        }
        else {
            i++;
        }
    }
    metrics.writtenOff += loss;
    return loss;
}

// ============================================================
//  File handling (fstream)
// ============================================================
bool saveAll(const string& path, vector<Medicine*>& stock, Metrics& m) {
    ofstream out(path.c_str());
    if (!out) return false;
    out << fixed << setprecision(2);
    out << stock.size() << "\n";
    out << m.revenue << "\n" << m.costOfSold << "\n" << m.discountGiven << "\n"
        << m.blockedValue << "\n" << m.writtenOff << "\n" << m.sales << "\n"
        << m.blockedTries << "\n";
    for (int i = 0; i < (int)stock.size(); i++)
        stock[i]->saveToFile(out);        // each class saves itself (polymorphism)
    out.close();
    return !out.fail();
}

static string nextLine(ifstream& in) {
    string s = "";
    getline(in, s);
    if (!s.empty() && s[s.size() - 1] == '\r') s.erase(s.size() - 1);   // Windows line endings
    return s;
}

// Returns number of batches loaded, or -1 if the file could not be opened.
int loadAll(const string& path, vector<Medicine*>& stock, Metrics& metrics) {
    ifstream in(path.c_str());
    if (!in) return -1;

    int numRecords = atoi(nextLine(in).c_str());
    Metrics m;
    m.revenue = atof(nextLine(in).c_str());
    m.costOfSold = atof(nextLine(in).c_str());
    m.discountGiven = atof(nextLine(in).c_str());
    m.blockedValue = atof(nextLine(in).c_str());
    m.writtenOff = atof(nextLine(in).c_str());
    m.sales = atoi(nextLine(in).c_str());
    m.blockedTries = atoi(nextLine(in).c_str());

    vector<Medicine*> temp;
    for (int k = 0; k < numRecords; k++) {
        string type = nextLine(in);
        int id = atoi(nextLine(in).c_str());
        string name = nextLine(in);
        string batch = nextLine(in);
        int qty = atoi(nextLine(in).c_str());
        double cost = atof(nextLine(in).c_str());
        double price = atof(nextLine(in).c_str());
        int d = atoi(nextLine(in).c_str());
        int mo = atoi(nextLine(in).c_str());
        int y = atoi(nextLine(in).c_str());
        if (!isValidDate(d, mo, y)) break;
        Date exp(d, mo, y);

        Medicine* med = 0;
        if (type == "OTC") {
            int age = atoi(nextLine(in).c_str());
            med = new OTCMedicine(id, name, batch, qty, cost, price, exp, age);
        }
        else if (type == "RX") {
            string dc = nextLine(in);
            med = new PrescriptionMedicine(id, name, batch, qty, cost, price, exp, dc);
        }
        else if (type == "CTRL") {
            string dc = nextLine(in);
            int sched = atoi(nextLine(in).c_str());
            int maxQty = atoi(nextLine(in).c_str());
            med = new ControlledMedicine(id, name, batch, qty, cost, price, exp, dc, sched, maxQty);
        }
        else if (type == "COLD") {
            double temp2 = atof(nextLine(in).c_str());
            bool intact = (nextLine(in) == "1");
            med = new ColdChainMedicine(id, name, batch, qty, cost, price, exp, temp2, intact);
        }
        else if (type == "VAX") {
            string dc = nextLine(in);
            double temp2 = atof(nextLine(in).c_str());
            bool intact = (nextLine(in) == "1");
            int doses = atoi(nextLine(in).c_str());
            med = new BiologicVaccine(id, name, batch, qty, cost, price, exp, dc, temp2, intact, doses);
        }
        else {
            break;     // unknown record, stop reading
        }
        temp.push_back(med);
    }
    in.close();

    freeAll(stock);        // delete old data first (no memory leak)
    stock = temp;
    metrics = m;
    return (int)stock.size();
}

// ============================================================
//  Sample data
// ============================================================
static int addIfNew(vector<Medicine*>& stock, Medicine* m) {
    if (batchExists(stock, m->getName(), m->getBatch())) { delete m; return 0; }
    stock.push_back(m);
    return 1;
}

int loadSampleData(vector<Medicine*>& stock, Date t) {
    int n = 0;
    n += addIfNew(stock, new OTCMedicine(nextFreeId(stock), "Paracetamol 500mg", "P-101", 200, 1.50, 3.00, t.addDays(200), 0));
    n += addIfNew(stock, new OTCMedicine(nextFreeId(stock), "Cough Syrup", "CS-22", 40, 80.00, 150.00, t.addDays(12), 0));
    n += addIfNew(stock, new OTCMedicine(nextFreeId(stock), "Vitamin C 1000mg", "VC-03", 75, 5.00, 9.00, t.addDays(-40), 0));
    n += addIfNew(stock, new PrescriptionMedicine(nextFreeId(stock), "Amoxicillin 500mg", "AMX-07", 120, 12.00, 20.00, t.addDays(-15), "Antibiotic"));
    n += addIfNew(stock, new PrescriptionMedicine(nextFreeId(stock), "Azithromycin 250mg", "AZ-31", 60, 35.00, 55.00, t.addDays(25), "Antibiotic"));
    n += addIfNew(stock, new ControlledMedicine(nextFreeId(stock), "Morphine 10mg", "MOR-05", 30, 120.00, 200.00, t.addDays(90), "Opioid", 2, 5));
    n += addIfNew(stock, new ColdChainMedicine(nextFreeId(stock), "Insulin Glargine", "INS-88", 25, 900.00, 1200.00, t.addDays(20), 5.0, true));
    n += addIfNew(stock, new BiologicVaccine(nextFreeId(stock), "Hepatitis B Vaccine", "HBV-14", 50, 600.00, 850.00, t.addDays(-3), "Vaccine", 5.0, true, 10));
    n += addIfNew(stock, new BiologicVaccine(nextFreeId(stock), "Typhoid Vaccine", "TY-09", 40, 500.00, 700.00, t.addDays(60), "Vaccine", 5.0, true, 1));
    return n;
}

// ============================================================
//  Activity log file: one entry per line, fields separated by TAB
// ============================================================
static string clean(string s) {
    for (int i = 0; i < (int)s.size(); i++)
        if (s[i] == '\t' || s[i] == '\n' || s[i] == '\r') s[i] = ' ';
    return s;
}

static vector<string> splitTabs(const string& line) {
    vector<string> parts;
    string cur;
    for (int i = 0; i < (int)line.size(); i++) {
        if (line[i] == '\t') { parts.push_back(cur); cur = ""; }
        else if (line[i] != '\r') cur += line[i];
    }
    parts.push_back(cur);
    return parts;
}

bool saveLog(const string& path, const vector<LogEntry>& log) {
    ofstream out(path.c_str());
    if (!out) return false;
    out << fixed << setprecision(2);
    for (int i = 0; i < (int)log.size(); i++) {
        const LogEntry& e = log[i];
        out << clean(e.stamp) << "\t" << e.date.getDay() << "\t" << e.date.getMonth() << "\t"
            << e.date.getYear() << "\t" << clean(e.type) << "\t" << e.medId << "\t"
            << clean(e.name) << "\t" << clean(e.batch) << "\t" << e.qty << "\t"
            << e.unitPrice << "\t" << e.amount << "\t" << e.cost << "\t" << e.receipt << "\t"
            << clean(e.note) << "\n";
    }
    out.close();
    return !out.fail();
}

int loadLog(const string& path, vector<LogEntry>& log) {
    ifstream in(path.c_str());
    if (!in) return -1;
    vector<LogEntry> temp;
    string line;
    while (getline(in, line)) {
        vector<string> f = splitTabs(line);
        if (f.size() < 14) continue;
        LogEntry e;
        e.stamp = f[0];
        int d = atoi(f[1].c_str()), m = atoi(f[2].c_str()), y = atoi(f[3].c_str());
        if (!isValidDate(d, m, y)) continue;
        e.date = Date(d, m, y);
        e.type = f[4];
        e.medId = atoi(f[5].c_str());
        e.name = f[6];
        e.batch = f[7];
        e.qty = atoi(f[8].c_str());
        e.unitPrice = atof(f[9].c_str());
        e.amount = atof(f[10].c_str());
        e.cost = atof(f[11].c_str());
        e.receipt = atoi(f[12].c_str());
        e.note = f[13];
        temp.push_back(e);
    }
    log = temp;
    return (int)log.size();
}
