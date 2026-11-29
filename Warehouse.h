// Warehouse.h - ties all modules together: file loading, planning (Module 5), execution (Module 6),
// charging logic (Module 7), undo logic (Module 8) and cross-module operations (cancel order, ...).
#pragma once
#include "Inventory.h"
#include "Orders.h"
#include "Charging.h"
#include "History.h"

class Warehouse {
public:
    bool orderFullyAvailable(Order* o, string& report);
private:
    Warehouse(const Warehouse&) = delete;
    Warehouse& operator=(const Warehouse&) = delete;

    // ---------- file helpers ----------
    static bool openFile(const string& name, ifstream& in) {
        in.open(name.c_str());
        if (!in) { cout << "  [!] Cannot open file '" << name << "'.\n"; return false; }
        return true;
    }
    static bool nextLine(ifstream& in, string& line) {        // skips blank lines and # comments
        while (getline(in, line)) { line = trim(line); if (!line.empty() && line[0] != '#') return true; }
        return false;
    }
    void reject(const string& file, const string& line, const string& why) { cout << "  [rejected] " << file << ": '" << line << "' - " << why << "\n"; }

    // ---------- planning helpers ----------
    struct Need { string rackId, locId, productId; int qty; double w; Need* next; };
    static void freeNeeds(Need* n) { while (n) { Need* x = n; n = n->next; delete x; } }

    double unitWeightOf(const string& pid) { ProductNode* p = products.search(pid); return p ? p->weight : 0; }
    double orderWeight(Order* o) {                              // weight still to deliver
        double w = 0;
        for (OrderItem* it = o->items; it; it = it->next) w += (it->qty - it->delivered) * unitWeightOf(it->productId);
        return w;
    }
    double maxUnitWeight(Order* o) {
        double m = 0;
        for (OrderItem* it = o->items; it; it = it->next)
            if (it->qty - it->delivered > 0 && unitWeightOf(it->productId) > m) m = unitWeightOf(it->productId);
        return m;
    }
    static double visitWeight(Visit* v) { double w = 0; for (Pick* p = v->picks; p; p = p->next) w += p->qty * p->unitWeight; return w; }

    // (Re)builds all routes of one trip with Dijkstra, computing distance and battery leg by leg.
    // choosePacking = true: pick the nearest packing station; false: keep the planned one.
    bool routeTrip(Trip* t, const string& startLoc, Robot* r, bool choosePacking, string& why) {
        for (Visit* v = t->visits; v; v = v->next) { delete v->route; v->route = nullptr; }
        delete t->toPacking; t->toPacking = nullptr;
        string pos = startLoc; double carried = 0; int dist = 0; double bat = 0;
        for (Visit* v = t->visits; v; v = v->next) {
            Path* p = new Path();
            if (!graph.shortestPath(pos, v->locId, *p)) { delete p; why = "Rack " + v->rackId + " (" + v->locId + ") is unreachable from " + pos + "."; return false; }
            v->route = p; dist += p->distance;
            bat += r->legConsumption(p->distance, carried);     // leg carries what was loaded so far
            carried += visitWeight(v); pos = v->locId;
        }
        if (choosePacking) {
            DistMap dm(graph, pos); int bd = -1; string bid;
            for (Location* l = graph.firstLocation(); l; l = l->next) {
                if (l->type != PACKING_LOC) continue;
                int d = dm.to(l->id);
                if (d < 0) continue;
                if (bd < 0 || d < bd || (d == bd && l->id < bid)) { bd = d; bid = l->id; }
            }
            if (bd < 0) { why = "No packing station reachable from " + pos + "."; return false; }
            t->packingId = bid;
        }
        Path* p = new Path();
        if (!graph.shortestPath(pos, t->packingId, *p)) { delete p; why = "Packing station " + t->packingId + " is unreachable from " + pos + "."; return false; }
        t->toPacking = p; dist += p->distance;
        bat += r->legConsumption(p->distance, carried);
        t->weight = carried; t->distance = dist; t->battery = bat;
        return true;
    }

    // Heuristic "nearest-reachable-rack". reason: 1 shortage, 2 capacity, 3 battery, 4 routing
    Plan* buildPlan(Order* o, Robot* r, bool partialOk, int& reason, string& why) {
        reason = 0;
        Need* needs = nullptr; Need** nt = &needs;
        bool fail = false; int totalRemaining = 0, totalPlanned = 0;
        // step 1: allocate stock to racks (Module 2 rule) for every product
        for (OrderItem* it = o->items; it && !fail; it = it->next) {
            int remaining = it->qty - it->delivered;
            if (remaining <= 0) continue;
            totalRemaining += remaining;
            ProductNode* p = products.search(it->productId);
            if (!p) { reason = 4; why = "Product " + it->productId + " not found."; fail = true; break; }
            AllocItem* al = nullptr;
            bool full = products.allocate(p, remaining, r->location, graph, racks, al);
            if (!full && !partialOk) { reason = 1; why = "Shortage of " + it->productId + "."; freeAlloc(al); fail = true; break; }
            for (AllocItem* a = al; a; a = a->next) {
                *nt = new Need{ a->rackId, racks.locationOf(a->rackId), it->productId, a->qty, p->weight, nullptr };
                nt = &(*nt)->next; totalPlanned += a->qty;
            }
            freeAlloc(al);
        }
        if (!fail && totalPlanned == 0) { reason = 1; why = "No stock can be allocated."; fail = true; }
        // step 2: visit sequence - repeatedly go to the nearest rack that still has planned collection
        if (!fail) {
            Need* sorted = nullptr; Need** st = &sorted; string pos = r->location;
            while (needs) {
                DistMap dm(graph, pos); Need* best = nullptr; int bd = 0;
                for (Need* x = needs; x; x = x->next) {
                    int d = dm.to(x->locId);
                    if (d < 0) { reason = 4; why = "Rack " + x->rackId + " unreachable."; fail = true; break; }
                    if (!best || d < bd || (d == bd && x->rackId < best->rackId)) { best = x; bd = d; }
                }
                if (fail) break;
                string rid = best->rackId; pos = best->locId;
                Need** pp = &needs;
                while (*pp) {
                    if ((*pp)->rackId == rid) { Need* x = *pp; *pp = x->next; x->next = nullptr; *st = x; st = &x->next; }
                    else pp = &(*pp)->next;
                }
            }
            *st = needs; needs = sorted;           // re-join so everything is freed later
        }
        Plan* plan = nullptr;
        if (!fail) {
            plan = new Plan(); plan->orderId = o->id; plan->robotId = r->id;
            plan->partial = totalPlanned < totalRemaining;
            // step 3: build trips respecting capacity (quantities split in whole units)
            Trip* cur = nullptr; Visit* curV = nullptr; double tw = 0;
            for (Need* n = needs; n && !fail; n = n->next) {
                int left = n->qty;
                while (left > 0) {
                    int fits = (int)floor((r->capacity - tw + 1e-9) / n->w);
                    if (fits <= 0) {
                        if (!cur) { reason = 2; why = "A single unit of " + n->productId + " exceeds the robot capacity."; fail = true; break; }
                        cur = nullptr; curV = nullptr; tw = 0; continue;     // trip is full, start the next one
                    }
                    if (!cur) { cur = plan->addTrip(); curV = nullptr; tw = 0; }
                    if (!curV || curV->rackId != n->rackId) curV = plan->addVisit(cur, n->rackId, n->locId);
                    int take = left < fits ? left : fits;
                    plan->addPick(curV, n->productId, take, n->w);
                    tw += take * n->w; left -= take;
                    if (left > 0) { cur = nullptr; curV = nullptr; tw = 0; }
                }
            }
            // steps 4-5: routes, distance and battery
            string pos = r->location;
            for (Trip* t = plan->trips; t && !fail; t = t->next) {
                if (!routeTrip(t, pos, r, true, why)) { reason = 4; fail = true; break; }
                pos = t->packingId;
            }
            if (!fail) {
                plan->recomputeTotals();
                if (r->battery < plan->totalBattery + SAFETY_RESERVE) {
                    reason = 3; fail = true;
                    ostringstream os; os << fixed << setprecision(1) << "Battery " << r->battery << "% < estimated " << plan->totalBattery << "% + " << SAFETY_RESERVE << "% reserve.";
                    why = os.str();
                }
            }
            if (fail) { delete plan; plan = nullptr; }
        }
        freeNeeds(needs);
        return plan;
    }

    // Robot Selection Rule: fewest trips, then smallest distance, then smallest robot ID
    Plan* findBestPlan(Order* o, bool partialOk, string& report) {
        double ow = orderWeight(o), mu = maxUnitWeight(o);
        Plan* best = nullptr; int noAvail = 0, notElig = 0, tooSmall = 0, battery = 0, other = 0;
        ostringstream det;
        for (Robot* r = robots.head; r; r = r->next) {
            if (r->status != R_AVAILABLE || !r->task.empty()) { noAvail++; continue; }
            if (!r->eligible(ow, mu)) { notElig++; det << "    " << r->id << ": not eligible (" << r->typeName() << " rule)\n"; continue; }
            if (r->capacity < mu) { tooSmall++; det << "    " << r->id << ": capacity below the heaviest single unit\n"; continue; }
            int reason; string why;
            Plan* p = buildPlan(o, r, partialOk, reason, why);
            if (!p) { if (reason == 3) battery++; else other++; det << "    " << r->id << ": " << why << "\n"; continue; }
            bool better = !best || p->tripCount < best->tripCount ||
                (p->tripCount == best->tripCount && (p->totalDistance < best->totalDistance ||
                (p->totalDistance == best->totalDistance && p->robotId < best->robotId)));
            if (better) { delete best; best = p; } else delete p;
        }
        if (!best) {
            ostringstream os;
            os << "  Reasons: available robots missing/busy: " << noAvail << ", eligibility: " << notElig << ", capacity: " << tooSmall
               << ", battery: " << battery << ", other: " << other << "\n" << det.str();
            if (battery > 0) os << "  Suggestion: charge low-battery robots (Charging menu) and try again.\n";
            report = os.str();
        }
        return best;
    }

    bool reservePlan(Order* o, Plan* plan) {                    // all-or-nothing
        for (Trip* t = plan->trips; t; t = t->next) for (Visit* v = t->visits; v; v = v->next)
            for (Pick* p = v->picks; p; p = p->next)
                if (!products.reserve(p->productId, v->rackId, o->id, p->qty)) { products.releaseOrder(o->id); return false; }
        return true;
    }
    bool orderFullyAvailableImpl(Order* o, string& report) {
        bool ok = true;
        for (OrderItem* it = o->items; it; it = it->next) {
            int rem = it->qty - it->delivered; if (rem <= 0) continue;
            ProductNode* p = products.search(it->productId);
            int av = p ? products.availableStock(p) : 0;
            if (av < rem) { ok = false; report += it->productId + " needs " + to_string(rem) + ", available " + to_string(av) + "; "; }
        }
        return ok;
    }
    bool anyAvailable(Order* o) {
        for (OrderItem* it = o->items; it; it = it->next) {
            ProductNode* p = products.search(it->productId);
            if (p && it->qty > it->delivered && products.availableStock(p) > 0) return true;
        }
        return false;
    }
    void freeRobotOf(Order* o) {
        Robot* r = robots.find(o->robotId);
        if (r) robots.release(r);
        o->robotId = "";
    }

public:
    Graph graph; RackMap racks; ProductTree products; OrderList orders; OrderQueue queue;
    RobotList robots; ChargingManager chargers; HistoryStack history;
    Warehouse() {}

    // ================= FILE LOADING =================
    int loadLocations(const string& file) {
        ifstream in; if (!openFile(file, in)) return 0;
        string line; int ok = 0;
        while (nextLine(in, line)) {
            istringstream ss(line); string id, type, name; ss >> id >> type; getline(ss, name);
            LocType t; string err;
            if (!parseLocType(type, t)) { reject(file, line, "invalid location type"); continue; }
            if (graph.addLocation(toUpper(id), t, underscoresToSpaces(trim(name)), err)) ok++; else reject(file, line, err);
        }
        cout << "  Loaded " << ok << " locations from " << file << "\n"; return ok;
    }
    int loadPathways(const string& file) {
        ifstream in; if (!openFile(file, in)) return 0;
        string line; int ok = 0;
        while (nextLine(in, line)) {
            istringstream ss(line); string a, b, d, st; ss >> a >> b >> d >> st;
            int dist; string err; st = toUpper(st);
            if (!parseInt(d, dist)) { reject(file, line, "distance is not a number"); continue; }
            if (!st.empty() && st != "OPEN" && st != "BLOCKED") { reject(file, line, "status must be OPEN or BLOCKED"); continue; }
            if (graph.addPathway(toUpper(a), toUpper(b), dist, st == "BLOCKED", err)) ok++; else reject(file, line, err);
        }
        cout << "  Loaded " << ok << " pathways from " << file << "\n"; return ok;
    }
    int loadRacks(const string& file) {
        ifstream in; if (!openFile(file, in)) return 0;
        string line; int ok = 0;
        while (nextLine(in, line)) {
            istringstream ss(line); string rk, loc; ss >> rk >> loc; rk = toUpper(rk); loc = toUpper(loc);
            Location* l = graph.find(loc);
            if (!validId(rk, "RK")) reject(file, line, "rack ID must be RK + digits");
            else if (!l || l->type != RACK_LOC) reject(file, line, "location missing or not of type RACK");
            else if (!racks.add(rk, loc)) reject(file, line, "duplicate rack");
            else ok++;
        }
        cout << "  Loaded " << ok << " racks from " << file << "\n"; return ok;
    }
    int loadChargers(const string& file) {
        ifstream in; if (!openFile(file, in)) return 0;
        string line; int ok = 0;
        while (nextLine(in, line)) {
            istringstream ss(line); string id, loc, sl; ss >> id >> loc >> sl; id = toUpper(id); loc = toUpper(loc);
            int slots; Location* l = graph.find(loc);
            if (!validId(id, "C")) reject(file, line, "charger ID must be C + digits");
            else if (!l || l->type != CHARGING_LOC) reject(file, line, "location missing or not of type CHARGING");
            else if (!parseInt(sl, slots) || slots <= 0 || slots > 20) reject(file, line, "invalid slot count");
            else if (!chargers.add(id, loc, slots)) reject(file, line, "duplicate charger");
            else ok++;
        }
        cout << "  Loaded " << ok << " charging stations from " << file << "\n"; return ok;
    }
    int loadProducts(const string& file) {
        ifstream in; if (!openFile(file, in)) return 0;
        string line; int ok = 0;
        while (nextLine(in, line)) {
            istringstream ss(line); string id, name, w, ro; ss >> id >> name >> w >> ro;
            double wt; int reorder; string err;
            if (!parseDouble(w, wt) || !parseInt(ro, reorder)) { reject(file, line, "bad weight or reorder level"); continue; }
            if (products.insert(toUpper(id), underscoresToSpaces(name), wt, reorder, err)) ok++; else reject(file, line, err);
        }
        cout << "  Loaded " << ok << " products from " << file << "\n"; return ok;
    }
    int loadInventory(const string& file) {
        ifstream in; if (!openFile(file, in)) return 0;
        string line; int ok = 0;
        while (nextLine(in, line)) {
            istringstream ss(line); string pid, rid, q; ss >> pid >> rid >> q; int qty; string err;
            if (!parseInt(q, qty)) { reject(file, line, "quantity is not a number"); continue; }
            if (products.addRack(toUpper(pid), toUpper(rid), qty, racks, err)) ok++; else reject(file, line, err);
        }
        cout << "  Loaded " << ok << " inventory records from " << file << "\n"; return ok;
    }
    int loadRobots(const string& file) {
        ifstream in; if (!openFile(file, in)) return 0;
        string line; int ok = 0;
        while (nextLine(in, line)) {
            istringstream ss(line); string id, type, loc, b, c; ss >> id >> type >> loc >> b >> c;
            double bat; int cap;
            if (!parseDouble(b, bat) || !parseInt(c, cap)) { reject(file, line, "bad battery or capacity"); continue; }
            loc = toUpper(loc);
            if (!graph.find(loc)) { reject(file, line, "location does not exist"); continue; }
            Robot* r = makeRobot(type, toUpper(id), loc, bat, cap);
            if (!r) { reject(file, line, "unknown robot type"); continue; }
            string err;
            if (robots.add(r, err)) ok++; else { delete r; reject(file, line, err); }
        }
        cout << "  Loaded " << ok << " robots from " << file << "\n"; return ok;
    }
    int loadOrders(const string& file) {
        ifstream in; if (!openFile(file, in)) return 0;
        string line; int ok = 0;
        while (nextLine(in, line)) {
            istringstream ss(line); string oid, cid, tok; ss >> oid >> cid; oid = toUpper(oid); cid = toUpper(cid);
            if (!validId(cid, "CU")) { reject(file, line, "customer ID must be CU + digits"); continue; }
            Order* o = new Order(oid, cid); string err; bool bad = false;
            while (ss >> tok) {
                size_t c = tok.find(':'); int q;
                if (c == string::npos || !parseInt(tok.substr(c + 1), q)) { err = "bad item '" + tok + "' (use P01:5)"; bad = true; break; }
                if (!addItemChecked(o, toUpper(tok.substr(0, c)), q, err)) { bad = true; break; }
            }
            if (bad || !orders.add(o, err)) { delete o; reject(file, line, err); continue; }
            queue.enqueue(o); ok++;                 // file order = arrival order
        }
        cout << "  Loaded " << ok << " orders from " << file << "\n"; return ok;
    }
    void loadAll() {
        cout << "Loading warehouse data...\n";
        loadLocations("locations.txt"); loadPathways("pathways.txt"); loadRacks("racks.txt");
        loadChargers("chargers.txt"); loadProducts("products.txt"); loadInventory("inventory.txt");
        loadRobots("robots.txt"); loadOrders("orders.txt");
    }

    // ================= ORDERS =================
    bool addItemChecked(Order* o, const string& pid, int qty, string& err) {
        if (o->status != O_PENDING) { err = "Items can be added only to a Pending order."; return false; }
        if (!products.search(pid)) { err = "Product " + pid + " does not exist."; return false; }
        if (qty <= 0) { err = "Quantity must be positive."; return false; }
        o->addItem(pid, qty);
        return true;
    }
    int enqueuePending() {
        int c = 0;
        for (Order* o = orders.first(); o; o = o->next)
            if (o->status == O_PENDING && !queue.contains(o)) { queue.enqueue(o); c++; }
        return c;
    }
    // Op 8: cancel according to the rules of Module 3
    bool cancelOrder(Order* o, string& msg) {
        switch (o->status) {
            case O_PENDING: queue.remove(o); o->status = O_CANCELLED; msg = "Pending order cancelled and removed from the queue."; return true;
            case O_RESERVED: case O_ASSIGNED:
                if (o->plan && o->plan->anyCollected()) { msg = "A trip has already started - cannot cancel."; return false; }
                products.releaseOrder(o->id);
                freeRobotOf(o);
                delete o->plan; o->plan = nullptr;
                o->status = O_CANCELLED; msg = "Order cancelled, reservations released and robot freed."; return true;
            case O_CANCELLED: msg = "Order is already cancelled."; return false;
            default: msg = "Partially Fulfilled or Completed orders cannot be cancelled."; return false;
        }
    }

    // ================= MODULE 5: planning =================
    void displayTrip(Plan* plan, Trip* t, const string& start) {
        cout << "Trip " << plan->tripNumber(t) << " of " << plan->tripCount << (t->done ? "  (completed)" : "") << ":\n";
        cout << "Start: " << start << "\n";
        for (Visit* v = t->visits; v; v = v->next) {
            cout << "Visit Rack " << v->rackId << "  [" << (v->route ? v->route->toString() : "?") << "]\n";
            for (Pick* p = v->picks; p; p = p->next) cout << "  Collect " << p->productId << ": " << p->qty << " units" << (p->collected ? " (collected)" : "") << "\n";
        }
        cout << "Destination: Packing Station " << t->packingId << "  [" << (t->toPacking ? t->toPacking->toString() : "?") << "]\n";
        cout << "Total Distance: " << t->distance << " units\nTotal Weight: " << t->weight << " kg\n";
        cout << "Estimated Battery Consumption: " << fixed << setprecision(1) << t->battery << "%\n";
    }
    void displayPlan(Plan* plan, Order* o, Robot* r) {
        cout << "\n=====================================\n PICKING PLAN\n=====================================\n";
        cout << "Order ID: " << o->id << (plan->partial ? "   (PARTIAL - stock shortage)" : "") << "\nAssigned Robot: " << r->id << " (" << r->typeName()
             << ", capacity " << r->capacity << " kg, battery " << fixed << setprecision(1) << r->battery << "%, at " << r->location << ")\n";
        string prevPack = r->location; Trip* next = plan->nextTrip();
        for (Trip* t = plan->trips; t; t = t->next) {
            cout << "\n";
            displayTrip(plan, t, t == next ? r->location : prevPack);
            prevPack = t->packingId;
        }
        cout << "\nPLAN TOTAL: " << plan->tripCount << " trip(s), distance " << plan->totalDistance << " units, weight " << plan->totalWeight
             << " kg, battery " << fixed << setprecision(1) << plan->totalBattery << "% (robot needs " << plan->totalBattery + SAFETY_RESERVE << "% incl. reserve)\n";
    }
    // Plan + confirm + reserve + assign. Used for queue orders and for partially fulfilled orders.
    void planAndAssign(Order* o, bool partialOk);   // defined below (needs executionMenu)
    void processNextOrder();
    void executionMenu(Order* o);

    // ================= MODULE 6: execution =================
    void updateOrderStatus(Order* o) {
        if (o->allDelivered()) o->status = O_COMPLETED;
        else if (o->anyDelivered()) o->status = O_PARTIAL;
    }
    // Validate first, apply later. Returns true when the trip was executed.
    bool executeTrip(Order* o, Robot* r) {
        Plan* plan = o->plan; Trip* t = plan->nextTrip();
        if (!t) return false;
        string problems;
        // 1. routes still OPEN and starting where the robot is
        for (Visit* v = t->visits; v; v = v->next)
            if (!v->route || !graph.pathOpen(*v->route)) { problems += "  - Route to " + v->rackId + " is blocked or no longer valid (recalculate route).\n"; }
        if (!t->toPacking || !graph.pathOpen(*t->toPacking)) problems += "  - Route to packing station is blocked or no longer valid (recalculate route).\n";
        if (t->visits && t->visits->route && t->visits->route->firstId() != r->location) problems += "  - Route does not start at the robot's current location (recalculate route).\n";
        // 2. battery (consumption + reserve) and 3. capacity
        if (r->battery < t->battery + SAFETY_RESERVE) {
            ostringstream os; os << fixed << setprecision(1) << "  - Battery " << r->battery << "% is below " << t->battery << "% + " << SAFETY_RESERVE << "% reserve.\n";
            problems += os.str();
        }
        if (t->weight > r->capacity + 1e-9) problems += "  - Trip weight exceeds robot capacity.\n";
        // 4. stock still reserved and present
        for (Visit* v = t->visits; v; v = v->next) for (Pick* p = v->picks; p; p = p->next)
            if (!p->collected && !products.canCollect(p->productId, v->rackId, o->id, p->qty))
                problems += "  - Stock/reservation for " + p->productId + " at " + v->rackId + " is not sufficient.\n";
        if (!problems.empty()) { cout << "Trip NOT executed. Nothing was changed:\n" << problems; return false; }
        // ---- apply ----
        for (Visit* v = t->visits; v; v = v->next) for (Pick* p = v->picks; p; p = p->next) {
            if (p->collected) continue;                         // never collect twice
            products.collect(p->productId, v->rackId, o->id, p->qty);
            p->collected = true;
            o->findItem(p->productId)->delivered += p->qty;    // delivered at the packing station
        }
        r->location = t->packingId;
        r->battery -= t->battery; if (r->battery < 0) r->battery = 0;
        t->done = true;
        updateOrderStatus(o);
        cout << "Trip " << plan->tripNumber(t) << " executed: delivered to packing station " << t->packingId << ". Robot " << r->id
             << " now at " << r->location << ", battery " << fixed << setprecision(1) << r->battery << "%.\n";
        if (!plan->nextTrip()) {                               // final trip finished
            robots.release(r);
            o->robotId = "";
            delete o->plan; o->plan = nullptr;
            if (o->status != O_COMPLETED && o->anyDelivered()) o->status = O_PARTIAL;
            cout << "All trips done. Order " << o->id << " is now " << orderStatusName(o->status) << ". Robot " << r->id << " released"
                 << (r->needsCharging ? " (needs charging)" : "") << ".\n";
        }
        return true;
    }
    // re-run Dijkstra between the same stops for all remaining trips
    bool recalcRoutes(Order* o, Robot* r) {
        string pos = r->location, why;
        for (Trip* t = o->plan->trips; t; t = t->next) {
            if (t->done) continue;
            if (!routeTrip(t, pos, r, false, why)) { cout << "Recalculation failed: " << why << "\n"; return false; }
            pos = t->packingId;
        }
        o->plan->recomputeTotals();
        cout << "Routes recalculated with the current pathway status.\n";
        return true;
    }
    // releases uncollected reservations, frees the robot, order returns to the FRONT of the queue
    void cancelAssignment(Order* o) {
        products.releaseOrder(o->id);
        freeRobotOf(o);
        delete o->plan; o->plan = nullptr;
        o->status = O_PENDING;
        if (!queue.contains(o)) queue.pushFront(o);
        cout << "Assignment cancelled. Order " << o->id << " is Pending again (front of the queue); delivered items stay delivered.\n";
    }

    // ================= MODULE 7: charging =================
    bool chooseStation(Robot* r, ChargingStation*& st, bool& hasFree) {
        DistMap dm(graph, r->location);
        ChargingStation* bestFree = nullptr; int dFree = 0; ChargingStation* bestAny = nullptr; int dAny = 0;
        for (ChargingStation* s = chargers.head; s; s = s->next) {
            int d = dm.to(s->locId);
            if (d < 0 || r->legConsumption(d, 0) > r->battery) continue;      // unreachable or not enough battery
            if (!bestAny || d < dAny || (d == dAny && s->id < bestAny->id)) { bestAny = s; dAny = d; }
            if (s->freeSlots() > 0 && (!bestFree || d < dFree || (d == dFree && s->id < bestFree->id))) { bestFree = s; dFree = d; }
        }
        if (bestFree) { st = bestFree; hasFree = true; return true; }
        if (bestAny) { st = bestAny; hasFree = false; return true; }
        return false;
    }
    void startCharging(ChargingStation* st, Robot* r) {
        DistMap dm(graph, r->location); int d = dm.to(st->locId);
        if (d > 0) { r->battery -= r->legConsumption(d, 0); if (r->battery < 0) r->battery = 0; }
        st->occupy(r); r->status = R_CHARGING; r->location = st->locId; r->task = "";
        cout << "  " << r->id << " is now CHARGING at " << st->id << " (" << st->locId << ").\n";
    }
    void requestCharging(Robot* r) {
        if (r->status == R_ASSIGNED) { cout << "  Robot has an active task and cannot be charged.\n"; return; }
        if (r->status == R_CHARGING) { cout << "  Robot is already charging.\n"; return; }
        if (r->status == R_UNAVAILABLE) { cout << "  Robot is Unavailable (maintenance). Return it first.\n"; return; }
        if (r->status == R_WAITING) { cout << "  Robot is already waiting in a charging queue.\n"; return; }
        if (r->battery >= LOW_BATTERY && !readYesNo("  Battery is above 20% (no charge needed). Charge anyway? (y/n): ")) return;
        ChargingStation* st = nullptr; bool hasFree = false;
        if (!chooseStation(r, st, hasFree)) {
            cout << "  No charging station is reachable with the remaining battery. Handle manually.\n";
            if (readYesNo("  Set robot Unavailable? (y/n): ")) { r->status = R_UNAVAILABLE; cout << "  Robot set Unavailable.\n"; }
            return;
        }
        if (hasFree) startCharging(st, r);
        else { st->queue.enqueue(r); r->status = R_WAITING; cout << "  All slots busy. " << r->id << " joined the queue of " << st->id << ".\n"; }
    }
    void completeCharging(Robot* r) {
        ChargingStation* st = chargers.stationCharging(r);
        if (!st || r->status != R_CHARGING) { cout << "  Robot is not charging.\n"; return; }
        st->vacate(r); r->battery = 100.0; r->status = R_AVAILABLE; r->needsCharging = false; r->location = st->locId;
        cout << "  " << r->id << " fully charged (100%) and Available at " << st->locId << ".\n";
        Robot* nx = st->queue.dequeue();                       // FIFO: next waiting robot starts
        if (nx) startCharging(st, nx);
    }
    void removeFromChargeQueue(Robot* r) {
        ChargingStation* st = chargers.stationQueueing(r);
        if (!st) { cout << "  Robot is not in any charging queue.\n"; return; }
        st->queue.remove(r); r->status = R_AVAILABLE;
        cout << "  " << r->id << " removed from the queue of " << st->id << " and is Available.\n";
    }

    // ================= MODULE 4 extra / MODULE 8 =================
    bool toggleMaintenance(Robot* r, string& msg) {
        if (!r->task.empty() || r->status == R_ASSIGNED) { msg = "Robot has an active task."; return false; }
        if (r->status == R_CHARGING || r->status == R_WAITING) { msg = "Robot is charging or waiting for a charger."; return false; }
        HistoryEntry e; e.type = OP_ROBOT_MAINT; e.robotId = r->id; e.oldStatus = r->status; e.next = nullptr;
        e.oldQty = e.newQty = 0; e.oldBlocked = false;
        history.push(e);
        r->status = (r->status == R_AVAILABLE) ? R_UNAVAILABLE : R_AVAILABLE;
        msg = "Robot " + r->id + " is now " + robotStatusName(r->status) + ".";
        return true;
    }
    // Op 3-5 of Module 8: undo the newest entry, or reject (entry stays, state unchanged)
    bool undoLast(string& msg) {
        if (history.empty()) { msg = "History is empty."; return false; }
        HistoryEntry* e = history.top();
        if (e->type == OP_QTY_UPDATE) {
            ProductNode* p = products.search(e->productId);
            RackEntry* r = products.findRack(p, e->rackId);
            if (!p || !r) { msg = "Undo rejected: product or rack entry no longer exists."; return false; }
            if (e->oldQty < r->reserved) { msg = "Undo rejected: restored quantity " + to_string(e->oldQty) + " would be below reserved " + to_string(r->reserved) + "."; return false; }
            r->total = e->oldQty;
            msg = "Restored " + e->productId + " in " + e->rackId + " to " + to_string(e->oldQty) + ".";
        } else if (e->type == OP_BLOCK_PATH) {
            string err;
            if (graph.pathwayStatus(e->locA, e->locB) < 0) { msg = "Undo rejected: pathway no longer exists."; return false; }
            if (graph.pathwayStatus(e->locA, e->locB) != (e->oldBlocked ? 1 : 0) && !graph.setPathwayBlocked(e->locA, e->locB, e->oldBlocked, err)) { msg = "Undo rejected: " + err; return false; }
            msg = "Pathway " + e->locA + " - " + e->locB + " restored to " + (e->oldBlocked ? "BLOCKED" : "OPEN") + ".";
        } else {
            Robot* r = robots.find(e->robotId);
            if (!r) { msg = "Undo rejected: robot no longer exists."; return false; }
            if (r->status == R_ASSIGNED || r->status == R_CHARGING || r->status == R_WAITING || !r->task.empty()) { msg = "Undo rejected: robot has an active task or is charging."; return false; }
            r->status = e->oldStatus;
            msg = "Robot " + r->id + " restored to " + robotStatusName(r->status) + ".";
        }
        history.pop();
        return true;
    }
};

// ---------- planning flow (interactive) ----------
inline void Warehouse::planAndAssign(Order* o, bool partialOk) {
    string report;
    Plan* plan = findBestPlan(o, partialOk, report);
    if (!plan) { cout << "\nNo feasible plan for " << o->id << ". Order stays as it is.\n" << report; return; }
    Robot* r = robots.find(plan->robotId);
    displayPlan(plan, o, r);
    if (!readYesNo("\nConfirm this plan and reserve the stock? (y/n): ")) { delete plan; cout << "Plan discarded. Nothing was changed.\n"; return; }
    if (!reservePlan(o, plan)) { delete plan; cout << "Reservation failed - nothing was reserved.\n"; return; }
    queue.remove(o);                                          // leaves the queue only now
    o->status = O_RESERVED;
    r->status = R_ASSIGNED; r->task = o->id; o->robotId = r->id; o->plan = plan;
    o->status = O_ASSIGNED;
    cout << "Stock reserved. Order " << o->id << " is Assigned to " << r->id << ".\n";
    if (readYesNo("Execute the task now? (y/n): ")) executionMenu(o);
    else cout << "Assigned but not executed. Use the Execution menu later.\n";
}
inline void Warehouse::processNextOrder() {
    if (queue.size() == 0) { cout << "The order queue is empty.\n"; return; }
    Order* chosen = nullptr;
    for (QueueNode* q = queue.first(); q; q = q->next) {       // oldest eligible order; skipped ones keep their place
        string rep;
        if (orderFullyAvailable(q->order, rep)) { chosen = q->order; break; }
        cout << "Order " << q->order->id << " skipped (shortage): " << rep << "\n";
    }
    bool partialOk = false;
    if (!chosen) {
        Order* cand = nullptr;
        for (QueueNode* q = queue.first(); q && !cand; q = q->next) if (anyAvailable(q->order)) cand = q->order;
        if (!cand) { cout << "No pending order can be served - no stock is available for any of them.\n"; return; }
        if (!readYesNo("No order can be fully reserved. Reserve only the available quantity of " + cand->id + "? (y/n): ")) return;
        chosen = cand; partialOk = true;
    }
    cout << "\nProcessing order " << chosen->id << "\n";
    planAndAssign(chosen, partialOk);
}
inline void Warehouse::executionMenu(Order* o) {
    while (true) {
        if (!o->plan) return;
        Robot* r = robots.find(o->robotId);
        Trip* t = o->plan->nextTrip();
        if (!r || !t) return;
        cout << "\n=====================================\n EXECUTE PICKING TASK\n=====================================\n";
        cout << "Order ID: " << o->id << "   Assigned Robot: " << r->id << " (battery " << fixed << setprecision(1) << r->battery << "%)\n\n";
        displayTrip(o->plan, t, r->location);
        cout << "\n1. Execute Trip\n2. Recalculate Route\n3. Cancel Assignment\n4. Assign but not execute now\n";
        int c = readInt("Choice: ", 1, 4);
        if (c == 1) executeTrip(o, r);
        else if (c == 2) {
            if (!recalcRoutes(o, r)) {
                cout << "A planned rack is unreachable.\n";
                if (readYesNo("Cancel assignment so the order can be replanned? (y/n): ")) { cancelAssignment(o); return; }
            }
        } else if (c == 3) { cancelAssignment(o); return; }
        else return;
    }
}

inline bool Warehouse::orderFullyAvailable(Order* o, string& report) { return orderFullyAvailableImpl(o, report); }
