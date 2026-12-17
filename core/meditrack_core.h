// ============================================================
//  MediTrack - core logic (no console input/output)
//  This file holds the same classes as the console version:
//  Date, the Medicine hierarchy, the friend auditor, Metrics,
//  and the inventory / file functions. The GUI calls into it.
// ============================================================
#ifndef MEDITRACK_CORE_H
#define MEDITRACK_CORE_H

#include <fstream>
#include <ostream>
#include <string>
#include <vector>

// ============================================================
//  PART 1: Helpers
// ============================================================
std::string toLower(std::string s);
bool isLeapYear(int y);
int daysInMonth(int m, int y);
bool isValidDate(int d, int m, int y);
std::string money(double v);   // formats a number with 2 decimals

// ============================================================
//  PART 2: Date class
// ============================================================
class Date {
private:
    int day, month, year;
public:
    Date() { day = 1; month = 1; year = 2000; }
    Date(int d, int m, int y) {
        day = 1; month = 1; year = 2000;
        setDate(d, m, y);
    }
    bool setDate(int d, int m, int y) {
        if (!isValidDate(d, m, y)) return false;
        day = d; month = m; year = y;
        return true;
    }
    int getDay() const { return day; }
    int getMonth() const { return month; }
    int getYear() const { return year; }

    // Converts the date into a single day number so two dates can be subtracted.
    int toDays() const {
        int cum[12] = { 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334 };
        int total = year * 365 + (year - 1) / 4 - (year - 1) / 100 + (year - 1) / 400
            + cum[month - 1] + day;
        if (month > 2 && isLeapYear(year)) total++;
        return total;
    }

    // Returns a new date that is n days later (or earlier if n is negative).
    Date addDays(int n) const;
    std::string toString() const;
};

// ============================================================
//  PART 3: Medicine class hierarchy
// ============================================================
class ExpiryAndLossAuditor;   // forward declaration (needed for friend)

// ------------------------------------------------------------
//  BASE CLASS (abstract: contains pure virtual functions)
//  Concepts: Encapsulation, Pure virtual, Virtual functions,
//            Virtual destructor, Friend class
// ------------------------------------------------------------
class Medicine {
    friend class ExpiryAndLossAuditor;   // FRIEND CLASS

private:   // ENCAPSULATION
    int id;
    std::string name;
    std::string batch;
    int quantity;
    double unitCost;
    double retailPrice;
    Date expiry;

protected:
    // Writes the common fields to the file (one field per line)
    void saveCommon(std::ofstream& out) const {
        out << id << "\n" << name << "\n" << batch << "\n" << quantity << "\n"
            << unitCost << "\n" << retailPrice << "\n"
            << expiry.getDay() << "\n" << expiry.getMonth() << "\n" << expiry.getYear() << "\n";
    }

public:
    Medicine(int i, std::string n, std::string b, int q, double c, double p, Date e) {
        id = 1; name = "Unknown"; batch = "N/A";
        quantity = 0; unitCost = 0; retailPrice = 0;
        expiry = e;
        setId(i);
        setName(n);
        setBatch(b);
        setQuantity(q);
        setUnitCost(c);        // cost first, then price
        setRetailPrice(p);
    }

    virtual ~Medicine() {}     // VIRTUAL DESTRUCTOR

    // ---- Getters ----
    int getId() const { return id; }
    std::string getName() const { return name; }
    std::string getBatch() const { return batch; }
    int getQuantity() const { return quantity; }
    double getUnitCost() const { return unitCost; }
    double getRetailPrice() const { return retailPrice; }
    Date getExpiry() const { return expiry; }

    // ---- Setters with validation ----
    bool setId(int i) { if (i <= 0) return false; id = i; return true; }
    bool setName(std::string n) { if (n.size() == 0) return false; name = n; return true; }
    bool setBatch(std::string b) { if (b.size() == 0) return false; batch = b; return true; }
    bool setQuantity(int q) { if (q < 0) return false; quantity = q; return true; }
    bool setUnitCost(double c) {
        if (c <= 0) return false;
        if (retailPrice > 0 && c > retailPrice) return false;
        unitCost = c;
        return true;
    }
    bool setRetailPrice(double p) {
        if (p <= 0) return false;
        if (p < unitCost) return false;
        retailPrice = p;
        return true;
    }
    void setExpiry(Date e) { expiry = e; }
    // Sets cost and price together (used when editing a batch).
    bool setPricing(double c, double p) {
        if (c <= 0 || p < c) return false;
        unitCost = c;
        retailPrice = p;
        return true;
    }

    // ---- Stock functions ----
    void addStock(int q) { if (q > 0) quantity += q; }
    bool reduceStock(int q) {
        if (q > 0 && q <= quantity) { quantity -= q; return true; }
        return false;
    }

    // ---- Expiry functions (expired only AFTER the expiry date has passed) ----
    int daysLeft(Date today) const { return expiry.toDays() - today.toDays(); }
    bool isExpired(Date today) const { return daysLeft(today) < 0; }
    bool isNearExpiry(Date today) const {
        int d = daysLeft(today);
        return d >= 0 && d <= 30;
    }
    std::string getStatus(Date today) const {
        if (isExpired(today)) return "EXPIRED";
        if (isNearExpiry(today)) return "EXPIRING SOON";
        return "VALID";
    }

    // Price after clearance discount (discount only if near expiry).
    double getCurrentPrice(Date today) const {
        double price = retailPrice;
        if (isNearExpiry(today))
            price = retailPrice * (1.0 - getDiscountPercent() / 100.0);   // virtual call
        return (int)(price * 100 + 0.5) / 100.0;
    }

    // ---- PURE VIRTUAL functions ----
    virtual std::string getCategory() const = 0;
    virtual double getDiscountPercent() const = 0;
    virtual void saveToFile(std::ofstream& out) const = 0;

    // ---- VIRTUAL functions ----
    // Extra, type-specific information shown in the "Details" column.
    virtual std::string getDetails() const { return ""; }
    virtual bool requiresPrescription() const { return false; }

    // Checks whether a sale is allowed. Returns false (and sets msg) if blocked.
    virtual bool canSell(int qty, Date today, bool rxShown, std::string& msg) const;
};

// ------------------------------------------------------------
//  SINGLE INHERITANCE:  Medicine -> OTCMedicine
// ------------------------------------------------------------
class OTCMedicine : public Medicine {
private:
    int minAge;
public:
    OTCMedicine(int i, std::string n, std::string b, int q, double c, double p, Date e, int age)
        : Medicine(i, n, b, q, c, p, e) { minAge = age; }
    int getMinAge() const { return minAge; }
    void setMinAge(int a) { if (a >= 0) minAge = a; }
    std::string getCategory() const { return "Over-The-Counter"; }
    double getDiscountPercent() const { return 30; }
    std::string getDetails() const {
        return "Min age: " + (minAge > 0 ? std::to_string(minAge) : std::string("none"));
    }
    void saveToFile(std::ofstream& out) const {
        out << "OTC\n";
        saveCommon(out);
        out << minAge << "\n";
    }
};

// ------------------------------------------------------------
//  HYBRID INHERITANCE (part 1): virtual inheritance from Medicine
//  MULTILEVEL INHERITANCE: Medicine -> PrescriptionMedicine -> ControlledMedicine
// ------------------------------------------------------------
class PrescriptionMedicine : virtual public Medicine {
protected:
    std::string drugClass;
public:
    PrescriptionMedicine(int i, std::string n, std::string b, int q, double c, double p, Date e,
        std::string dc)
        : Medicine(i, n, b, q, c, p, e) { drugClass = dc; }
    std::string getDrugClass() const { return drugClass; }
    void setDrugClass(std::string dc) { if (dc.size() > 0) drugClass = dc; }
    std::string getCategory() const { return "Prescription (Rx)"; }
    double getDiscountPercent() const { return 15; }
    bool requiresPrescription() const { return true; }
    std::string getDetails() const {
        return "Drug class: " + drugClass + " | Prescription required";
    }
    bool canSell(int qty, Date today, bool rxShown, std::string& msg) const {
        if (!Medicine::canSell(qty, today, rxShown, msg)) return false;   // reuse base checks
        if (!rxShown) {
            msg = "SALE BLOCKED: a valid prescription is required.";
            return false;
        }
        return true;
    }
    void saveToFile(std::ofstream& out) const {
        out << "RX\n";
        saveCommon(out);
        out << drugClass << "\n";
    }
};

// MULTILEVEL: third level
class ControlledMedicine : public PrescriptionMedicine {
private:
    int schedule;
    int maxPerSale;
public:
    ControlledMedicine(int i, std::string n, std::string b, int q, double c, double p, Date e,
        std::string dc, int sched, int maxQty)
        : Medicine(i, n, b, q, c, p, e), PrescriptionMedicine(i, n, b, q, c, p, e, dc) {
        schedule = sched;
        maxPerSale = maxQty;
    }
    int getSchedule() const { return schedule; }
    int getMaxPerSale() const { return maxPerSale; }
    void setSchedule(int s) { if (s >= 1 && s <= 5) schedule = s; }
    void setMaxPerSale(int q) { if (q >= 1) maxPerSale = q; }
    std::string getCategory() const { return "Controlled Drug"; }
    double getDiscountPercent() const { return 0; }   // never discounted
    std::string getDetails() const {
        return "Drug class: " + drugClass + " | Schedule " + std::to_string(schedule) +
            " | Max per sale: " + std::to_string(maxPerSale);
    }
    bool canSell(int qty, Date today, bool rxShown, std::string& msg) const {
        if (!PrescriptionMedicine::canSell(qty, today, rxShown, msg)) return false;
        if (qty > maxPerSale) {
            msg = "SALE BLOCKED: limit is " + std::to_string(maxPerSale) +
                " unit(s) per sale for controlled drugs.";
            return false;
        }
        return true;
    }
    void saveToFile(std::ofstream& out) const {
        out << "CTRL\n";
        saveCommon(out);
        out << drugClass << "\n" << schedule << "\n" << maxPerSale << "\n";
    }
};

// ------------------------------------------------------------
//  HYBRID INHERITANCE (part 2): ColdChainMedicine also uses virtual inheritance
// ------------------------------------------------------------
class ColdChainMedicine : virtual public Medicine {
protected:
    double storageTemp;
    bool coldChainIntact;
public:
    ColdChainMedicine(int i, std::string n, std::string b, int q, double c, double p, Date e,
        double temp, bool intact)
        : Medicine(i, n, b, q, c, p, e) {
        storageTemp = temp;
        coldChainIntact = intact;
    }
    double getStorageTemp() const { return storageTemp; }
    bool isColdChainIntact() const { return coldChainIntact; }
    void setStorageTemp(double t) { storageTemp = t; }
    void setColdChainIntact(bool b) { coldChainIntact = b; }
    std::string getCategory() const { return "Cold-Chain Medicine"; }
    double getDiscountPercent() const { return 10; }
    std::string getDetails() const {
        return "Storage: " + money(storageTemp) + " C | Cold chain: " +
            (coldChainIntact ? "INTACT" : "BROKEN");
    }
    bool canSell(int qty, Date today, bool rxShown, std::string& msg) const {
        if (!Medicine::canSell(qty, today, rxShown, msg)) return false;
        if (!coldChainIntact) {
            msg = "SALE BLOCKED: cold chain was broken, potency cannot be guaranteed.";
            return false;
        }
        return true;
    }
    void saveToFile(std::ofstream& out) const {
        out << "COLD\n";
        saveCommon(out);
        out << storageTemp << "\n" << (coldChainIntact ? 1 : 0) << "\n";
    }
};

// ------------------------------------------------------------
//  HYBRID INHERITANCE (combined): BiologicVaccine has TWO parents.
//  Because both inherit Medicine as VIRTUAL, only ONE copy exists.
// ------------------------------------------------------------
class BiologicVaccine : public PrescriptionMedicine, public ColdChainMedicine {
private:
    int dosesPerVial;
public:
    BiologicVaccine(int i, std::string n, std::string b, int q, double c, double p, Date e,
        std::string dc, double temp, bool intact, int doses)
        : Medicine(i, n, b, q, c, p, e),
        PrescriptionMedicine(i, n, b, q, c, p, e, dc),
        ColdChainMedicine(i, n, b, q, c, p, e, temp, intact) {
        dosesPerVial = doses;
    }
    int getDosesPerVial() const { return dosesPerVial; }
    void setDosesPerVial(int d) { if (d >= 1) dosesPerVial = d; }

    // Both parents define these, so the child must define them as well.
    std::string getCategory() const { return "Biologic Vaccine"; }
    double getDiscountPercent() const { return 0; }
    bool requiresPrescription() const { return true; }
    std::string getDetails() const {
        return "Drug class: " + drugClass + " | Storage: " + money(storageTemp) +
            " C | Cold chain: " + (coldChainIntact ? "INTACT" : "BROKEN") +
            " | Doses/vial: " + std::to_string(dosesPerVial);
    }
    bool canSell(int qty, Date today, bool rxShown, std::string& msg) const {
        if (!PrescriptionMedicine::canSell(qty, today, rxShown, msg)) return false;
        if (!coldChainIntact) {
            msg = "SALE BLOCKED: cold chain was broken, potency cannot be guaranteed.";
            return false;
        }
        return true;
    }
    void saveToFile(std::ofstream& out) const {
        out << "VAX\n";
        saveCommon(out);
        out << drugClass << "\n" << storageTemp << "\n" << (coldChainIntact ? 1 : 0) << "\n"
            << dosesPerVial << "\n";
    }
};

// ============================================================
//  PART 4: FRIEND CLASS - Expiry and Loss Auditor
//  Reads PRIVATE members of Medicine directly. Writes the report
//  to any output stream (the GUI passes a string stream).
// ============================================================
class ExpiryAndLossAuditor {
public:
    void report(std::ostream& out, std::vector<Medicine*>& stock, Date today, double writtenOff);
};

// ============================================================
//  PART 5: Sales metrics + inventory functions
// ============================================================
struct Metrics {
    double revenue;
    double costOfSold;
    double discountGiven;
    double blockedValue;
    double writtenOff;
    int sales;
    int blockedTries;
    Metrics() {
        revenue = 0; costOfSold = 0; discountGiven = 0;
        blockedValue = 0; writtenOff = 0; sales = 0; blockedTries = 0;
    }
};

void freeAll(std::vector<Medicine*>& stock);
int nextFreeId(std::vector<Medicine*>& stock);
bool batchExists(std::vector<Medicine*>& stock, std::string name, std::string batch);

// FUNCTION OVERLOADING (search)
int searchMedicine(std::vector<Medicine*>& stock, int id);
int searchMedicine(std::vector<Medicine*>& stock, std::string name);

// FUNCTION OVERLOADING (restock). Return true on success; msg explains the result.
bool restock(std::vector<Medicine*>& stock, Date today, int id, int qty, std::string& msg);
bool restock(std::vector<Medicine*>& stock, Date today, std::string name, int qty, std::string& msg);

// Sells qty units of the batch with this ID. Returns true if sold; msg explains.
bool sellMedicine(std::vector<Medicine*>& stock, int id, int qty, bool rxShown, Date today,
    Metrics& metrics, std::string& msg);

// Removes one batch by ID. Returns false if the ID does not exist.
bool removeBatch(std::vector<Medicine*>& stock, int id);

// Removes all expired batches. Returns the loss (at cost); removed gets the count.
double writeOffExpired(std::vector<Medicine*>& stock, Date today, Metrics& metrics, int& removed);

// File handling (fstream)
bool saveAll(const std::string& path, std::vector<Medicine*>& stock, Metrics& m);
int loadAll(const std::string& path, std::vector<Medicine*>& stock, Metrics& metrics);

// Adds the demo batches (dates relative to today). Returns how many were added.
int loadSampleData(std::vector<Medicine*>& stock, Date t);

// ============================================================
//  Activity log (sales, restocks, edits, write-offs ...)
// ============================================================
struct LogEntry {
    std::string stamp;      // clock time, "yyyy-MM-dd HH:mm"
    Date date;              // working date of the pharmacy
    std::string type;       // SALE, BLOCKED, RESTOCK, ADD, EDIT, REMOVE, WRITEOFF
    int medId;
    std::string name;
    std::string batch;
    int qty;
    double unitPrice;
    double amount;
    double cost;
    int receipt;
    std::string note;
    LogEntry() { medId = 0; qty = 0; unitPrice = 0; amount = 0; cost = 0; receipt = 0; }
};

bool saveLog(const std::string& path, const std::vector<LogEntry>& log);
int loadLog(const std::string& path, std::vector<LogEntry>& log);

#endif
