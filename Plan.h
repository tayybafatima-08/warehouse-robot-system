// Plan.h - data structures of a picking plan (Module 5 output, Module 6 input)
#pragma once
#include "Graph.h"

struct Pick  { string productId; int qty; double unitWeight; bool collected; Pick* next; };          // collect qty of a product
struct Visit { string rackId; string locId; Path* route; Pick* picks; Visit* next; };                 // one rack stop (route = leg that reaches it)
struct Trip  { Visit* visits; Path* toPacking; string packingId; double weight; int distance; double battery; bool done; Trip* next; };

class Plan {
    Plan(const Plan&) = delete;
    Plan& operator=(const Plan&) = delete;
public:
    string orderId, robotId;
    Trip* trips; int tripCount;
    int totalDistance; double totalBattery; double totalWeight;
    bool partial;                       // true when the plan covers less than the full remaining order

    Plan() : trips(nullptr), tripCount(0), totalDistance(0), totalBattery(0), totalWeight(0), partial(false) {}
    ~Plan() {
        while (trips) {
            Trip* t = trips; trips = t->next;
            while (t->visits) {
                Visit* v = t->visits; t->visits = v->next;
                while (v->picks) { Pick* p = v->picks; v->picks = p->next; delete p; }
                delete v->route; delete v;
            }
            delete t->toPacking; delete t;
        }
    }
    Trip* addTrip() {
        Trip* t = new Trip{ nullptr, nullptr, "", 0, 0, 0, false, nullptr };
        if (!trips) trips = t; else { Trip* x = trips; while (x->next) x = x->next; x->next = t; }
        tripCount++;
        return t;
    }
    Visit* addVisit(Trip* t, const string& rack, const string& loc) {
        Visit* v = new Visit{ rack, loc, nullptr, nullptr, nullptr };
        if (!t->visits) t->visits = v; else { Visit* x = t->visits; while (x->next) x = x->next; x->next = v; }
        return v;
    }
    void addPick(Visit* v, const string& pid, int qty, double w) {
        Pick* p = new Pick{ pid, qty, w, false, nullptr };
        if (!v->picks) v->picks = p; else { Pick* x = v->picks; while (x->next) x = x->next; x->next = p; }
    }
    Trip* nextTrip() { for (Trip* t = trips; t; t = t->next) if (!t->done) return t; return nullptr; }
    int tripNumber(Trip* t) { int i = 1; for (Trip* x = trips; x; x = x->next, i++) if (x == t) return i; return 0; }
    bool anyCollected() {
        for (Trip* t = trips; t; t = t->next) for (Visit* v = t->visits; v; v = v->next)
            for (Pick* p = v->picks; p; p = p->next) if (p->collected) return true;
        return false;
    }
    void recomputeTotals() {
        totalDistance = 0; totalBattery = 0; totalWeight = 0;
        for (Trip* t = trips; t; t = t->next) { totalDistance += t->distance; totalBattery += t->battery; totalWeight += t->weight; }
    }
};
