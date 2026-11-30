// Inventory.h - MODULE 2: AVL tree of products; each node owns a linked list of rack entries,
// each rack entry owns a linked list of reservation records.
#pragma once
#include "Graph.h"

// ---- rack -> location mapping (loaded from racks.txt), linked list ----
struct RackMapNode { string rackId, locId; RackMapNode* next; };
class RackMap {
    RackMapNode* head;
    RackMap(const RackMap&) = delete;
    RackMap& operator=(const RackMap&) = delete;
public:
    RackMap() : head(nullptr) {}
    ~RackMap() { while (head) { RackMapNode* n = head; head = n->next; delete n; } }
    bool add(const string& rack, const string& loc) {
        if (exists(rack)) return false;
        RackMapNode* n = new RackMapNode{ rack, loc, nullptr };
        if (!head) head = n; else { RackMapNode* t = head; while (t->next) t = t->next; t->next = n; }
        return true;
    }
    bool exists(const string& rack) const { return !locationOf(rack).empty(); }
    string locationOf(const string& rack) const {
        for (RackMapNode* n = head; n; n = n->next) if (n->rackId == rack) return n->locId;
        return "";
    }
};

struct Reservation { string orderId; int qty; Reservation* next; };
struct RackEntry {
    string rackId; int total; int reserved; Reservation* res; RackEntry* next;
    bool mark;                                   // temporary flag used by the allocation routine
};
struct ProductNode {
    string id, name; double weight; int reorder;
    RackEntry* racks; ProductNode* left; ProductNode* right; int height;
};
struct AllocItem { string rackId; int qty; AllocItem* next; };
inline void freeAlloc(AllocItem* a) { while (a) { AllocItem* n = a; a = a->next; delete n; } }

class ProductTree {
    ProductNode* root; int cnt;
    ProductTree(const ProductTree&) = delete;
    ProductTree& operator=(const ProductTree&) = delete;

    // ----- AVL helpers -----
    static int h(ProductNode* x) { return x ? x->height : 0; }
    static void upd(ProductNode* x) { int a = h(x->left), b = h(x->right); x->height = 1 + (a > b ? a : b); }
    static int bal(ProductNode* x) { return x ? h(x->left) - h(x->right) : 0; }
    static ProductNode* rotR(ProductNode* y) { ProductNode* x = y->left; y->left = x->right; x->right = y; upd(y); upd(x); return x; }
    static ProductNode* rotL(ProductNode* x) { ProductNode* y = x->right; x->right = y->left; y->left = x; upd(x); upd(y); return y; }
    static ProductNode* rebalance(ProductNode* x) {
        upd(x);
        int b = bal(x);
        if (b > 1)  { if (bal(x->left) < 0) x->left = rotL(x->left); return rotR(x); }
        if (b < -1) { if (bal(x->right) > 0) x->right = rotR(x->right); return rotL(x); }
        return x;
    }
    static void freeRacks(RackEntry* r) {
        while (r) {
            RackEntry* n = r; r = r->next;
            while (n->res) { Reservation* d = n->res; n->res = d->next; delete d; }
            delete n;
        }
    }
    static ProductNode* insertNode(ProductNode* x, ProductNode* nn) {
        if (!x) return nn;
        if (nn->id < x->id) x->left = insertNode(x->left, nn); else x->right = insertNode(x->right, nn);
        return rebalance(x);
    }
    static ProductNode* removeNode(ProductNode* x, const string& id) {
        if (!x) return x;
        if (id < x->id) x->left = removeNode(x->left, id);
        else if (id > x->id) x->right = removeNode(x->right, id);
        else {
            if (!x->left || !x->right) {                      // 0 or 1 child
                ProductNode* c = x->left ? x->left : x->right;
                freeRacks(x->racks); delete x; return c;
            }
            ProductNode* s = x->right; while (s->left) s = s->left;   // inorder successor
            freeRacks(x->racks);
            x->id = s->id; x->name = s->name; x->weight = s->weight; x->reorder = s->reorder;
            x->racks = s->racks; s->racks = nullptr;           // move rack list to this node
            x->right = removeNode(x->right, s->id);
        }
        return rebalance(x);
    }
    static void destroy(ProductNode* x) {
        if (!x) return;
        destroy(x->left); destroy(x->right);
        freeRacks(x->racks); delete x;
    }
    static bool hasReservation(ProductNode* p) {
        for (RackEntry* r = p->racks; r; r = r->next) if (r->reserved > 0) return true;
        return false;
    }
    static void inorder(ProductNode* x, void (*fn)(ProductNode*)) { if (!x) return; inorder(x->left, fn); fn(x); inorder(x->right, fn); }
    static void releaseRec(ProductNode* x, const string& oid) {
        if (!x) return;
        releaseRec(x->left, oid);
        for (RackEntry* r = x->racks; r; r = r->next) {
            Reservation** pp = &r->res;
            while (*pp) {
                if ((*pp)->orderId == oid) { Reservation* d = *pp; r->reserved -= d->qty; *pp = d->next; delete d; }
                else pp = &(*pp)->next;
            }
        }
        releaseRec(x->right, oid);
    }
    static void printStructure(ProductNode* x, int depth) {   // sideways tree (right child on top)
        if (!x) return;
        printStructure(x->right, depth + 1);
        cout << string(depth * 6, ' ') << x->id << " (h" << x->height << ")\n";
        printStructure(x->left, depth + 1);
    }
    static void lowStockFn(ProductNode* p) {
        int av = 0; for (RackEntry* r = p->racks; r; r = r->next) av += r->total - r->reserved;
        if (av < p->reorder) cout << "  " << p->id << " " << p->name << "  available " << av << " < reorder level " << p->reorder << "\n";
    }
    static void listFn(ProductNode* p) {
        cout << "  " << p->id << "  " << left << setw(16) << p->name << right << " unit " << p->weight << " kg, reorder " << p->reorder << "\n";
    }
    static RackEntry* rackOf(ProductNode* p, const string& rid) {
        for (RackEntry* r = p->racks; r; r = r->next) if (r->rackId == rid) return r;
        return nullptr;
    }
public:
    ProductTree() : root(nullptr), cnt(0) {}
    ~ProductTree() { destroy(root); }
    int count() const { return cnt; }

    // Op 3: search by ID
    ProductNode* search(const string& id) const {
        ProductNode* x = root;
        while (x) { if (id == x->id) return x; x = (id < x->id) ? x->left : x->right; }
        return nullptr;
    }
    RackEntry* findRack(ProductNode* p, const string& rid) const { return p ? rackOf(p, rid) : nullptr; }

    // Op 1: insert (reject duplicates)
    bool insert(const string& id, const string& name, double w, int reorder, string& err) {
        if (!validId(id, "P")) { err = "Product ID must be P followed by digits."; return false; }
        if (search(id)) { err = "Product " + id + " already exists."; return false; }
        if (w <= 0) { err = "Unit weight must be positive."; return false; }
        if (reorder < 0) { err = "Reorder level cannot be negative."; return false; }
        root = insertNode(root, new ProductNode{ id, name, w, reorder, nullptr, nullptr, nullptr, 1 });
        cnt++;
        return true;
    }
    // Op 2 + 11: delete (balanced); refused when any rack holds a reservation
    bool remove(const string& id, string& err) {
        ProductNode* p = search(id);
        if (!p) { err = "Product not found."; return false; }
        if (hasReservation(p)) { err = "Product has reserved stock - it cannot be deleted."; return false; }
        root = removeNode(root, id); cnt--;
        return true;
    }
    // Op 4: add rack entry (rack must exist in racks.txt, no duplicate for the product)
    bool addRack(const string& pid, const string& rid, int qty, const RackMap& rm, string& err) {
        ProductNode* p = search(pid);
        if (!p) { err = "Product not found."; return false; }
        if (!rm.exists(rid)) { err = "Rack " + rid + " does not exist in racks.txt."; return false; }
        if (rackOf(p, rid)) { err = "Product already has an entry for rack " + rid + "."; return false; }
        if (qty < 0) { err = "Quantity cannot be negative."; return false; }
        RackEntry* e = new RackEntry{ rid, qty, 0, nullptr, nullptr, false };
        if (!p->racks) p->racks = e; else { RackEntry* t = p->racks; while (t->next) t = t->next; t->next = e; }
        return true;
    }
    // Op 5: manual quantity update (new total >= 0 and >= reserved)
    bool updateQty(const string& pid, const string& rid, int newTotal, int& oldTotal, string& err) {
        ProductNode* p = search(pid);
        if (!p) { err = "Product not found."; return false; }
        RackEntry* r = rackOf(p, rid);
        if (!r) { err = "Product has no entry in rack " + rid + "."; return false; }
        if (newTotal < 0) { err = "Quantity cannot be negative."; return false; }
        if (newTotal < r->reserved) { err = "New total is below the reserved quantity (" + to_string(r->reserved) + ")."; return false; }
        oldTotal = r->total; r->total = newTotal;
        return true;
    }
    // Op 6: remove rack entry only when total = 0 and reserved = 0
    bool removeRack(const string& pid, const string& rid, string& err) {
        ProductNode* p = search(pid);
        if (!p) { err = "Product not found."; return false; }
        RackEntry** pp = &p->racks;
        while (*pp && (*pp)->rackId != rid) pp = &(*pp)->next;
        if (!*pp) { err = "Product has no entry in rack " + rid + "."; return false; }
        if ((*pp)->total != 0 || (*pp)->reserved != 0) { err = "Rack entry can be removed only when total and reserved are both 0."; return false; }
        RackEntry* d = *pp; *pp = d->next; delete d;
        return true;
    }
    // Op 7: racks holding a product
    void displayRacks(const string& pid) const {
        ProductNode* p = search(pid);
        if (!p) { cout << "Product not found.\n"; return; }
        cout << "\n" << p->id << " " << p->name << " (" << p->weight << " kg/unit, reorder level " << p->reorder << ")\n";
        cout << "  " << left << setw(8) << "Rack" << right << setw(8) << "Total" << setw(10) << "Reserved" << setw(11) << "Available" << "\n";
        if (!p->racks) cout << "  (no racks)\n";
        for (RackEntry* r = p->racks; r; r = r->next)
            cout << "  " << left << setw(8) << r->rackId << right << setw(8) << r->total << setw(10) << r->reserved << setw(11) << r->total - r->reserved << "\n";
    }
    // Op 8 / 9
    int totalStock(ProductNode* p) const { int s = 0; for (RackEntry* r = p->racks; r; r = r->next) s += r->total; return s; }
    int availableStock(ProductNode* p) const { int s = 0; for (RackEntry* r = p->racks; r; r = r->next) s += r->total - r->reserved; return s; }
    // Op 10
    void displayLowStock() const { cout << "\nProducts below reorder level:\n"; inorder(root, lowStockFn); }
    void displayAll() const { cout << "\nProducts (sorted by ID):\n"; inorder(root, listFn); }
    void displayStructure() const { cout << "\nAVL structure (rotated 90 degrees, root at left):\n"; printStructure(root, 0); }

    // ---- reservations ----
    bool reserve(const string& pid, const string& rid, const string& oid, int qty) {
        ProductNode* p = search(pid); if (!p) return false;
        RackEntry* r = rackOf(p, rid);
        if (!r || qty <= 0 || r->total - r->reserved < qty) return false;
        r->reserved += qty;
        for (Reservation* x = r->res; x; x = x->next) if (x->orderId == oid) { x->qty += qty; return true; }
        r->res = new Reservation{ oid, qty, r->res };
        return true;
    }
    void releaseOrder(const string& oid) { releaseRec(root, oid); }   // gives back exactly what the order reserved
    bool canCollect(const string& pid, const string& rid, const string& oid, int qty) const {
        ProductNode* p = search(pid); if (!p) return false;
        RackEntry* r = rackOf(p, rid); if (!r) return false;
        if (r->total < qty || r->reserved < qty) return false;
        for (Reservation* x = r->res; x; x = x->next) if (x->orderId == oid) return x->qty >= qty;
        return false;
    }
    // total and reserved both drop; the matching reservation record is reduced
    bool collect(const string& pid, const string& rid, const string& oid, int qty) {
        if (!canCollect(pid, rid, oid, qty)) return false;
        RackEntry* r = rackOf(search(pid), rid);
        r->total -= qty; r->reserved -= qty;
        Reservation** pp = &r->res;
        while (*pp) {
            if ((*pp)->orderId == oid) {
                (*pp)->qty -= qty;
                if ((*pp)->qty == 0) { Reservation* d = *pp; *pp = d->next; delete d; }
                break;
            }
            pp = &(*pp)->next;
        }
        return true;
    }
    // ---- Rack allocation rule (deterministic). Reference location = robot's location.
    // returns true when the full quantity could be allocated; 'out' holds what was found.
    bool allocate(ProductNode* p, int qty, const string& refLoc, Graph& g, const RackMap& rm, AllocItem*& out) {
        out = nullptr; AllocItem** tail = &out;
        DistMap dm(g, refLoc);
        for (RackEntry* r = p->racks; r; r = r->next) r->mark = false;
        int remaining = qty;
        while (remaining > 0) {
            RackEntry* best = nullptr; int bestD = 0, bestAv = 0;
            for (int pass = 0; pass < 2 && !best; pass++) {   // pass 0: racks able to supply everything left
                for (RackEntry* r = p->racks; r; r = r->next) {
                    int av = r->total - r->reserved;
                    if (r->mark || av <= 0) continue;
                    if (pass == 0 && av < remaining) continue;
                    int d = dm.to(rm.locationOf(r->rackId));
                    if (d < 0) continue;                       // unreachable
                    if (!best || d < bestD || (d == bestD && av > bestAv) || (d == bestD && av == bestAv && r->rackId < best->rackId)) {
                        best = r; bestD = d; bestAv = av;
                    }
                }
            }
            if (!best) return false;                           // shortage
            int take = bestAv < remaining ? bestAv : remaining;
            *tail = new AllocItem{ best->rackId, take, nullptr }; tail = &(*tail)->next;
            best->mark = true; remaining -= take;
        }
        return true;
    }
};
