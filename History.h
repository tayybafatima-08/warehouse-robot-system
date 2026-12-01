// History.h - MODULE 8: undo history (manually implemented stack, linked list)
#pragma once
#include "Robots.h"

enum OpType { OP_QTY_UPDATE, OP_BLOCK_PATH, OP_ROBOT_MAINT };
struct HistoryEntry {
    OpType type;
    string productId, rackId; int oldQty, newQty;     // quantity update
    string locA, locB; bool oldBlocked;               // pathway block
    string robotId; RobotStatus oldStatus;            // maintenance
    HistoryEntry* next;
};
class HistoryStack {
    HistoryEntry* topNode; int sz;
    HistoryStack(const HistoryStack&) = delete;
    HistoryStack& operator=(const HistoryStack&) = delete;
public:
    HistoryStack() : topNode(nullptr), sz(0) {}
    ~HistoryStack() { while (topNode) pop(); }
    int size() const { return sz; }
    bool empty() const { return topNode == nullptr; }
    HistoryEntry* top() const { return topNode; }
    void push(const HistoryEntry& e) { HistoryEntry* n = new HistoryEntry(e); n->next = topNode; topNode = n; sz++; }
    void pop() { if (!topNode) return; HistoryEntry* n = topNode; topNode = n->next; delete n; sz--; }
    static string describe(const HistoryEntry* e) {
        if (e->type == OP_QTY_UPDATE)
            return "Quantity update: " + e->productId + " in " + e->rackId + " changed " + to_string(e->oldQty) + " -> " + to_string(e->newQty);
        if (e->type == OP_BLOCK_PATH)
            return "Block pathway: " + e->locA + " - " + e->locB + " (was " + (e->oldBlocked ? "BLOCKED" : "OPEN") + ")";
        return "Robot maintenance change: " + e->robotId + " (old status " + robotStatusName(e->oldStatus) + ")";
    }
};
