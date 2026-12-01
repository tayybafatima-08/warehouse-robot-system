// Charging.h - MODULE 7: charging stations with slots and per-station FIFO waiting queues
#pragma once
#include "Robots.h"

struct RQNode { Robot* robot; RQNode* next; };
// FIFO queue: robots join at the rear and leave from the front, so the robot that waited longest charges first
class RobotQueue {                                  // FIFO queue of robots (linked list)
    RQNode* front; RQNode* rear; int sz;
    RobotQueue(const RobotQueue&) = delete;
    RobotQueue& operator=(const RobotQueue&) = delete;
public:
    RobotQueue() : front(nullptr), rear(nullptr), sz(0) {}
    ~RobotQueue() { while (front) { RQNode* n = front; front = n->next; delete n; } }
    int size() const { return sz; }
   
    bool contains(Robot* r) const { for (RQNode* n = front; n; n = n->next) if (n->robot == r) return true; return false; }
    // add at the rear so new robots wait behind the ones already in line
    void enqueue(Robot* r) {
        RQNode* n = new RQNode{ r, nullptr };
        if (rear) rear->next = n; else front = n;
        rear = n; sz++;
    }
     // take from the front, this is the robot that has waited the longest
    Robot* dequeue() {
        if (!front) return nullptr;
        RQNode* n = front; Robot* r = n->robot;
        front = n->next; if (!front) rear = nullptr;
        delete n; sz--; return r;
    }
    // remove a robot from anywhere in the queue; if it was the last node, rear has to move back to prev
    bool remove(Robot* r) {
        RQNode* prev = nullptr;
        for (RQNode* n = front; n; prev = n, n = n->next) {
            if (n->robot != r) continue;
            if (prev) prev->next = n->next; else front = n->next;
            if (n == rear) rear = prev;
            delete n; sz--; return true;
        }
        return false;
    }
    void print() const {
        cout << "Front";
        for (RQNode* n = front; n; n = n->next) cout << " -> " << n->robot->id;
        cout << " -> NULL";
    }
};

class ChargingStation {
    ChargingStation(const ChargingStation&) = delete;
    ChargingStation& operator=(const ChargingStation&) = delete;
public:
    string id, locId; int slots; Robot** slot;      // small bounded slot array
    RobotQueue queue; ChargingStation* next;
    ChargingStation(const string& i, const string& l, int s) : id(i), locId(l), slots(s), next(nullptr) {
        slot = new Robot*[s];
        for (int k = 0; k < s; k++) slot[k] = nullptr;
    }
    ~ChargingStation() { delete[] slot; }
    int freeSlots() const { int c = 0; for (int k = 0; k < slots; k++) if (!slot[k]) c++; return c; }
    bool occupy(Robot* r) { for (int k = 0; k < slots; k++) if (!slot[k]) { slot[k] = r; return true; } return false; }
    bool vacate(Robot* r) { for (int k = 0; k < slots; k++) if (slot[k] == r) { slot[k] = nullptr; return true; } return false; }
    bool holds(Robot* r) const { for (int k = 0; k < slots; k++) if (slot[k] == r) return true; return false; }
};

class ChargingManager {
    ChargingManager(const ChargingManager&) = delete;
    ChargingManager& operator=(const ChargingManager&) = delete;
public:
    ChargingStation* head;
    ChargingManager() : head(nullptr) {}
    ~ChargingManager() { while (head) { ChargingStation* s = head; head = s->next; delete s; } }
    ChargingStation* find(const string& id) const { for (ChargingStation* s = head; s; s = s->next) if (s->id == id) return s; return nullptr; }
    bool add(const string& id, const string& loc, int slots) {
        if (find(id) || slots <= 0) return false;
        ChargingStation* s = new ChargingStation(id, loc, slots);
        if (!head) head = s; else { ChargingStation* t = head; while (t->next) t = t->next; t->next = s; }
        return true;
    }
    ChargingStation* stationCharging(Robot* r) const { for (ChargingStation* s = head; s; s = s->next) if (s->holds(r)) return s; return nullptr; }
    ChargingStation* stationQueueing(Robot* r) const { for (ChargingStation* s = head; s; s = s->next) if (s->queue.contains(r)) return s; return nullptr; }
    // Op 1
    void display() const {
        cout << "\n----- CHARGING STATIONS -----\n";
        for (ChargingStation* s = head; s; s = s->next) {
            cout << s->id << " at " << s->locId << "  slots: " << s->slots << " total, " << s->freeSlots() << " free\n";
            cout << "    charging: ";
            bool any = false;
            for (int k = 0; k < s->slots; k++) if (s->slot[k]) { cout << s->slot[k]->id << " "; any = true; }
            if (!any) cout << "(none)";
            cout << "\n    queue: "; s->queue.print(); cout << "\n";
        }
        if (!head) cout << "(no charging stations)\n";
    }
};
