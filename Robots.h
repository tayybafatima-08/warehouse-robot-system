// Robots.h - MODULE 4: robot fleet (base class Robot, derived Picker / Carrier / HeavyDuty) in a linked list
#pragma once
#include "Common.h"

enum RobotStatus { R_AVAILABLE, R_ASSIGNED, R_WAITING, R_CHARGING, R_UNAVAILABLE };
inline string robotStatusName(RobotStatus s) {
    switch (s) {
        case R_AVAILABLE: return "Available";
        case R_ASSIGNED: return "Assigned";
        case R_WAITING: return "Waiting for Charging";
        case R_CHARGING: return "Charging";
        default: return "Unavailable";
    }
}

class Robot {
public:
    string id, location, task;          // task = order ID or task ID, empty if none
    double battery; int capacity; RobotStatus status; bool needsCharging; Robot* next;
    Robot(const string& i, const string& loc, double b, int cap)
        : id(i), location(loc), task(""), battery(b), capacity(cap), status(R_AVAILABLE), needsCharging(false), next(nullptr) {}
    virtual ~Robot() {}
    virtual string typeName() const = 0;
    virtual double rate() const = 0;                          // battery % per distance unit
    virtual bool capacityOk(int cap) const = 0;               // type limit on capacity
    virtual string limitText() const = 0;

    virtual bool eligible(double orderWeight, double maxUnitWeight) const = 0;   // eligibility rule of the type
    // distance x rate x (1 + 0.5 x carried / maxCapacity)
    double legConsumption(int dist, double carried) const { return dist * rate() * (1.0 + 0.5 * carried / capacity); }
};
class Picker : public Robot {
public:
    Picker(const string& i, const string& l, double b, int c) : Robot(i, l, b, c) {}
    string typeName() const { return "Picker"; }
    double rate() const { return 0.20; }
    bool capacityOk(int c) const { return c >= 1 && c <= 15; }
    string limitText() const { return "1-15 kg"; }
     // Picker handles light work only: eligible if the heaviest single unit is 5 kg or less
    bool eligible(double, double maxUnit) const { return maxUnit <= 5.0; }          // no unit above 5 kg
};
class Carrier : public Robot {
public:
    Carrier(const string& i, const string& l, double b, int c) : Robot(i, l, b, c) {}
    string typeName() const { return "Carrier"; }
    double rate() const { return 0.25; }
    bool capacityOk(int c) const { return c >= 15 && c <= 30; }
    string limitText() const { return "15-30 kg"; }
    // Carrier is the all-rounder, so it is eligible for every order
    bool eligible(double, double) const { return true; }
};
class HeavyDuty : public Robot {
public:
    HeavyDuty(const string& i, const string& l, double b, int c) : Robot(i, l, b, c) {}
    string typeName() const { return "Heavy-duty"; }
    double rate() const { return 0.35; }
    bool capacityOk(int c) const { return c >= 30 && c <= 60; }     // documented: above the carrier range, up to 60 kg
    string limitText() const { return "30-60 kg"; }
    // Heavy-duty is kept for big jobs: eligible if the whole order is over 15 kg or one unit is over 10 kg
    bool eligible(double orderWeight, double maxUnit) const { return orderWeight > 15.0 || maxUnit > 10.0; }
};

inline Robot* makeRobot(const string& type, const string& id, const string& loc, double bat, int cap) {
    string t = toUpper(type);
    if (t == "PICKER") return new Picker(id, loc, bat, cap);
    if (t == "CARRIER") return new Carrier(id, loc, bat, cap);
    if (t == "HEAVYDUTY" || t == "HEAVY-DUTY" || t == "HEAVY") return new HeavyDuty(id, loc, bat, cap);
    return nullptr;
}

class RobotList {
    RobotList(const RobotList&) = delete;
    RobotList& operator=(const RobotList&) = delete;
public:
    Robot* head;
    RobotList() : head(nullptr) {}
    ~RobotList() { while (head) { Robot* r = head; head = r->next; delete r; } }
    Robot* find(const string& id) const { for (Robot* r = head; r; r = r->next) if (r->id == id) return r; return nullptr; }
    // takes ownership of r when it returns true; appended at the tail (file order)
    bool add(Robot* r, string& err) {
        if (!validId(r->id, "RB")) { err = "Robot ID must be RB followed by digits."; return false; }
        if (find(r->id)) { err = "Robot " + r->id + " already exists."; return false; }
        if (!r->capacityOk(r->capacity)) { err = r->typeName() + " capacity must be " + r->limitText() + "."; return false; }
        if (r->battery < 0 || r->battery > 100) { err = "Battery must be 0-100."; return false; }
        if (!head) head = r; else { Robot* t = head; while (t->next) t = t->next; t->next = r; }
        return true;
    }
    static void printRow(Robot* r) {
        cout << "  " << left << setw(6) << r->id << setw(11) << r->typeName() << setw(6) << r->location
             << right << setw(7) << fixed << setprecision(1) << r->battery << "%" << setw(6) << r->capacity << "kg  "
             << left << setw(22) << robotStatusName(r->status) << " task: " << (r->task.empty() ? "-" : r->task)
             << (r->needsCharging || r->battery < LOW_BATTERY ? "  [NEEDS CHARGING]" : "") << "\n";
    }
    void display(bool onlyAvailable) const {
        cout << "\n  " << left << setw(6) << "ID" << setw(11) << "Type" << setw(6) << "Loc" << right << setw(8) << "Battery" << setw(8) << "Cap" << "  Status\n";
        int c = 0;
        for (Robot* r = head; r; r = r->next) if (!onlyAvailable || r->status == R_AVAILABLE) { printRow(r); c++; }
        if (!c) cout << "  (none)\n";
    }
    // Op 8: release after task completion; flag for charging when battery < 20
    void release(Robot* r) {
        r->status = R_AVAILABLE; r->task = "";
        r->needsCharging = r->battery < LOW_BATTERY;
    }
};
