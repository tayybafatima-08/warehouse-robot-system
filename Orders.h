// Orders.h - MODULE 3: customer orders (linked list, each with a linked list of items)
// plus the first-come-first-served queue of pending orders (linked list with front/rear pointers).
#pragma once
#include "Plan.h"

enum OrderStatus { O_PENDING, O_RESERVED, O_ASSIGNED, O_PARTIAL, O_COMPLETED, O_CANCELLED };
inline string orderStatusName(OrderStatus s) {
    switch (s) {
        case O_PENDING: return "Pending";
        case O_RESERVED: return "Reserved";
        case O_ASSIGNED: return "Assigned";
        case O_PARTIAL: return "Partially Fulfilled";
        case O_COMPLETED: return "Completed";
        default: return "Cancelled";
    }
}

struct OrderItem { string productId; int qty; int delivered; OrderItem* next; };
struct Order {
    string id, customerId; OrderItem* items; OrderStatus status; string robotId;
    Plan* plan; Order* next;
    Order(const string& i, const string& c) : id(i), customerId(c), items(nullptr), status(O_PENDING), robotId(""), plan(nullptr), next(nullptr) {}
    ~Order() { while (items) { OrderItem* x = items; items = x->next; delete x; } delete plan; }
    OrderItem* findItem(const string& pid) const { for (OrderItem* x = items; x; x = x->next) if (x->productId == pid) return x; return nullptr; }
    // same product twice -> quantities are merged
    void addItem(const string& pid, int qty) {
        OrderItem* x = findItem(pid);
        if (x) { x->qty += qty; return; }
        x = new OrderItem{ pid, qty, 0, nullptr };
        if (!items) items = x; else { OrderItem* t = items; while (t->next) t = t->next; t->next = x; }
    }
    bool allDelivered() const { for (OrderItem* x = items; x; x = x->next) if (x->delivered < x->qty) return false; return true; }
    bool anyDelivered() const { for (OrderItem* x = items; x; x = x->next) if (x->delivered > 0) return true; return false; }
    void print() const {
        cout << "  " << id << "  customer " << customerId << "  status: " << orderStatusName(status)
             << (robotId.empty() ? "" : "  robot " + robotId) << "\n";
        for (OrderItem* x = items; x; x = x->next)
            cout << "        " << x->productId << " x " << x->qty << "  (delivered " << x->delivered << ")\n";
    }
};

class OrderList {
    Order* head; int cnt;
    OrderList(const OrderList&) = delete;
    OrderList& operator=(const OrderList&) = delete;
public:
    OrderList() : head(nullptr), cnt(0) {}
    ~OrderList() { while (head) { Order* o = head; head = o->next; delete o; } }
    Order* first() const { return head; }
    int count() const { return cnt; }
    Order* find(const string& id) const { for (Order* o = head; o; o = o->next) if (o->id == id) return o; return nullptr; }
    // Op 12: duplicates rejected. Takes ownership on success.
    bool add(Order* o, string& err) {
        if (!validId(o->id, "O")) { err = "Order ID must be O followed by digits."; return false; }
        if (find(o->id)) { err = "Order " + o->id + " already exists."; return false; }
        if (!o->items) { err = "An order needs at least one item."; return false; }
        if (!head) head = o; else { Order* t = head; while (t->next) t = t->next; t->next = o; }
        cnt++;
        return true;
    }
    void displayAll() const { cout << "\nAll orders:\n"; if (!head) cout << "  (none)\n"; for (Order* o = head; o; o = o->next) o->print(); }
    // Op 11: completed and pending orders
    void displayCompletedAndPending() const {
        cout << "\nCompleted orders:\n"; int c = 0;
        for (Order* o = head; o; o = o->next) if (o->status == O_COMPLETED) { o->print(); c++; }
        if (!c) cout << "  (none)\n";
        cout << "\nPending orders:\n"; c = 0;
        for (Order* o = head; o; o = o->next) if (o->status == O_PENDING) { o->print(); c++; }
        if (!c) cout << "  (none)\n";
    }
};

// ---- FCFS queue of pending orders (front = oldest) ----
struct QueueNode { Order* order; QueueNode* next; };
class OrderQueue {
    QueueNode* front; QueueNode* rear; int sz;
    OrderQueue(const OrderQueue&) = delete;
    OrderQueue& operator=(const OrderQueue&) = delete;
public:
    OrderQueue() : front(nullptr), rear(nullptr), sz(0) {}
    ~OrderQueue() { while (front) { QueueNode* n = front; front = n->next; delete n; } }
    QueueNode* first() const { return front; }
    int size() const { return sz; }
    bool contains(Order* o) const { for (QueueNode* n = front; n; n = n->next) if (n->order == o) return true; return false; }
    void enqueue(Order* o) {                       // joins at the rear
        QueueNode* n = new QueueNode{ o, nullptr };
        if (rear) rear->next = n; else front = n;
        rear = n; sz++;
    }
    void pushFront(Order* o) {                     // used when an assignment is cancelled
        QueueNode* n = new QueueNode{ o, front };
        front = n; if (!rear) rear = n; sz++;
    }
    Order* peek() const { return front ? front->order : nullptr; }
    // remove from anywhere in the queue: linear scan, O(n)
    bool remove(Order* o) {
        QueueNode* prev = nullptr;
        for (QueueNode* n = front; n; prev = n, n = n->next) {
            if (n->order != o) continue;
            if (prev) prev->next = n->next; else front = n->next;
            if (n == rear) rear = prev;
            delete n; sz--; return true;
        }
        return false;
    }
    // Op 9: drop every cancelled order still sitting in the queue
    int purgeCancelled() {
        int removed = 0; QueueNode* n = front;
        while (n) { QueueNode* nx = n->next; if (n->order->status == O_CANCELLED) { remove(n->order); removed++; } n = nx; }
        return removed;
    }
    void display() const {                         // front -> rear, does not remove anything
        cout << "\nPending order queue (front -> rear), size " << sz << ":\n";
        if (!front) { cout << "  (empty)\n"; return; }
        int i = 1;
        for (QueueNode* n = front; n; n = n->next, i++) {
            cout << "  " << i << ". " << n->order->id << " (customer " << n->order->customerId << ") items:";
            for (OrderItem* x = n->order->items; x; x = x->next) cout << " " << x->productId << "x" << x->qty;
            cout << "\n";
        }
    }
};
