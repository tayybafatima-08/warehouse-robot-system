// main.cpp - console menus for the Intelligent Warehouse Robot and Automated Order Fulfillment System
#include "Warehouse.h"

static Warehouse* W;   // single system object, created in main()

// ---------------- MODULE 1 menu ----------------
void layoutMenu() {
    while (true) {
        cout << "\n=== MODULE 1: WAREHOUSE LAYOUT ===\n1. Load locations/pathways from files\n2. Display all locations\n3. Add location\n"
                "4. Add pathway\n5. Remove pathway\n6. Block pathway\n7. Reopen blocked pathway\n8. Search location\n"
                "9. Check connectivity (BFS)\n10. Shortest route (Dijkstra)\n0. Back\n";
        int c = readInt("Choice: ", 0, 10); string err;
        if (c == 0) return;
        if (c == 1) {
            string f1 = readLine("Locations file (Enter = locations.txt): "); if (f1.empty()) f1 = "locations.txt";
            string f2 = readLine("Pathways file (Enter = pathways.txt): "); if (f2.empty()) f2 = "pathways.txt";
            W->loadLocations(f1); W->loadPathways(f2);
        } else if (c == 2) W->graph.display();
        else if (c == 3) {
            string id = readId("New location ID (e.g. L16): "), ty = readLine("Type (RACK/PACKING/CHARGING): "), name = readLine("Name: "); LocType t;
            if (!parseLocType(ty, t)) cout << "Invalid type.\n";
            else if (W->graph.addLocation(id, t, name, err)) cout << "Location added.\n"; else cout << err << "\n";
        } else if (c == 4) {
            string a = readId("From location: "), b = readId("To location: "); int d = readInt("Distance (> 0): ", 1, 100000);
            if (W->graph.addPathway(a, b, d, false, err)) cout << "Pathway added.\n"; else cout << err << "\n";
        } else if (c == 5) {
            string a = readId("Location A: "), b = readId("Location B: ");
            if (W->graph.removePathway(a, b, err)) cout << "Pathway removed from both adjacency lists.\n"; else cout << err << "\n";
        } else if (c == 6) {
            string a = readId("Location A: "), b = readId("Location B: ");
            int before = W->graph.pathwayStatus(a, b);
            if (W->graph.setPathwayBlocked(a, b, true, err)) {
                HistoryEntry e; e.type = OP_BLOCK_PATH; e.locA = a; e.locB = b; e.oldBlocked = (before == 1);
                e.oldQty = e.newQty = 0; e.oldStatus = R_AVAILABLE; e.next = nullptr; W->history.push(e);
                cout << "Pathway blocked (recorded for undo).\n";
            } else cout << err << "\n";
        } else if (c == 7) {
            string a = readId("Location A: "), b = readId("Location B: ");
            if (W->graph.setPathwayBlocked(a, b, false, err)) cout << "Pathway reopened.\n"; else cout << err << "\n";
        } else if (c == 8) {
            Location* l = W->graph.find(readId("Location ID: "));
            if (l) cout << "Found: " << l->id << " [" << locTypeName(l->type) << "] " << l->name << "\n"; else cout << "Location not found.\n";
        } else {
            string a = readId("Start location: "), b = readId("End location: ");
            if (!W->graph.find(a) || !W->graph.find(b)) { cout << "Start or end location does not exist.\n"; continue; }
            if (c == 9) cout << a << " and " << b << (W->graph.connected(a, b) ? " are connected.\n" : " are NOT connected.\n");
            else {
                Path p;
                if (W->graph.shortestPath(a, b, p)) cout << "Route: " << p.toString() << "\nTotal distance: " << p.distance << "\n";
                else cout << "No route exists between " << a << " and " << b << ".\n";
            }
        }
    }
}

// ---------------- MODULE 2 menu ----------------
void inventoryMenu() {
    while (true) {
        cout << "\n=== MODULE 2: INVENTORY ===\n1. Insert product\n2. Delete product\n3. Search product\n4. Add rack entry\n"
                "5. Update quantity in rack\n6. Remove rack entry\n7. Display racks of a product\n8. Total stock\n"
                "9. Available stock\n10. Products below reorder level\n11. List products / AVL structure\n0. Back\n";
        int c = readInt("Choice: ", 0, 11); string err;
        if (c == 0) return;
        ProductTree& T = W->products;
        if (c == 1) {
            string id = readId("Product ID: "), name = readLine("Name: ");
            double w = readDouble("Unit weight kg: ", 0.01, 1000); int ro = readInt("Reorder level: ", 0, 1000000);
            if (T.insert(id, name, w, ro, err)) cout << "Product inserted.\n"; else cout << err << "\n";
        } else if (c == 2) {
            if (T.remove(readId("Product ID: "), err)) cout << "Product deleted (tree rebalanced).\n"; else cout << err << "\n";
        } else if (c == 3) {
            ProductNode* p = T.search(readId("Product ID: "));
            if (p) cout << p->id << " " << p->name << ", " << p->weight << " kg, reorder " << p->reorder << "\n"; else cout << "Product not found.\n";
        } else if (c == 4) {
            string pid = readId("Product ID: "), rid = readId("Rack ID: "); int q = readInt("Quantity: ", 0, 1000000);
            if (T.addRack(pid, rid, q, W->racks, err)) cout << "Rack entry added.\n"; else cout << err << "\n";
        } else if (c == 5) {
            string pid = readId("Product ID: "), rid = readId("Rack ID: "); int q = readInt("New total quantity: ", 0, 1000000), old = 0;
            if (T.updateQty(pid, rid, q, old, err)) {
                HistoryEntry e; e.type = OP_QTY_UPDATE; e.productId = pid; e.rackId = rid; e.oldQty = old; e.newQty = q;
                e.oldBlocked = false; e.oldStatus = R_AVAILABLE; e.next = nullptr; W->history.push(e);
                cout << "Quantity updated " << old << " -> " << q << " (recorded for undo).\n";
            } else cout << err << "\n";
        } else if (c == 6) {
            string pid = readId("Product ID: "), rid = readId("Rack ID: ");
            if (T.removeRack(pid, rid, err)) cout << "Rack entry removed.\n"; else cout << err << "\n";
        } else if (c == 7) T.displayRacks(readId("Product ID: "));
        else if (c == 8 || c == 9) {
            ProductNode* p = T.search(readId("Product ID: "));
            if (!p) cout << "Product not found.\n";
            else cout << (c == 8 ? "Total stock: " : "Available stock: ") << (c == 8 ? T.totalStock(p) : T.availableStock(p)) << "\n";
        } else if (c == 10) T.displayLowStock();
        else { T.displayAll(); T.displayStructure(); }
    }
}

// ---------------- MODULE 3 menu ----------------
void ordersMenu() {
    while (true) {
        cout << "\n=== MODULE 3: ORDERS ===\n1. Load orders from file\n2. Add new order\n3. Add products to an order\n4. Search order\n"
                "5. Enqueue pending orders\n6. Display queue (front to rear)\n7. Peek front / queue size\n8. Cancel order\n"
                "9. Remove cancelled orders from queue\n10. Show order status details\n11. Completed and pending orders\n12. Display all orders\n0. Back\n";
        int c = readInt("Choice: ", 0, 12); string err, msg;
        if (c == 0) return;
        if (c == 1) {
            string f = readLine("File (Enter = orders.txt): "); if (f.empty()) f = "orders.txt";
            W->loadOrders(f);
        } else if (c == 2) {
            string oid = readId("Order ID: "), cid = readId("Customer ID: ");
            if (!validId(oid, "O")) { cout << "Order ID must be O + digits.\n"; continue; }
            if (W->orders.find(oid)) { cout << "Duplicate order ID.\n"; continue; }
            if (!validId(cid, "CU")) { cout << "Customer ID must be CU + digits.\n"; continue; }
            Order* o = new Order(oid, cid);
            while (true) {
                string pid = readId("Product ID (blank = finish): "); if (pid.empty()) break;
                int q = readInt("Quantity: ", -1000000, 1000000);
                if (!W->addItemChecked(o, pid, q, err)) cout << "  " << err << "\n";
            }
            if (W->orders.add(o, err)) { W->queue.enqueue(o); cout << "Order added and enqueued at the rear.\n"; }
            else { delete o; cout << err << "\n"; }
        } else if (c == 3) {
            Order* o = W->orders.find(readId("Order ID: "));
            if (!o) { cout << "Order not found.\n"; continue; }
            string pid = readId("Product ID: "); int q = readInt("Quantity: ", -1000000, 1000000);
            if (W->addItemChecked(o, pid, q, err)) cout << "Item added (merged if the product was already present).\n"; else cout << err << "\n";
        } else if (c == 4 || c == 10) {
            Order* o = W->orders.find(readId("Order ID: "));
            if (o) o->print(); else cout << "Order not found.\n";
        } else if (c == 5) cout << W->enqueuePending() << " order(s) enqueued.\n";
        else if (c == 6) W->queue.display();
        else if (c == 7) {
            Order* f = W->queue.peek();
            cout << "Front order: " << (f ? f->id : string("(none)")) << ", queue size: " << W->queue.size() << "\n";
        } else if (c == 8) {
            Order* o = W->orders.find(readId("Order ID: "));
            if (!o) { cout << "Order not found.\n"; continue; }
            W->cancelOrder(o, msg); cout << msg << "\n";
        } else if (c == 9) cout << W->queue.purgeCancelled() << " cancelled order(s) removed from the queue.\n";
        else if (c == 11) W->orders.displayCompletedAndPending();
        else W->orders.displayAll();
    }
}

// ---------------- MODULE 4 menu ----------------
void robotsMenu() {
    while (true) {
        cout << "\n=== MODULE 4: ROBOT FLEET ===\n1. Load robots from file\n2. Register robot\n3. Search robot\n4. Display all robots\n"
                "5. Display available robots\n6. Update battery\n7. Assign robot to a task ID\n8. Release robot\n"
                "9. Maintenance on/off\n0. Back\n";
        int c = readInt("Choice: ", 0, 9); string err, msg;
        if (c == 0) return;
        if (c == 1) { string f = readLine("File (Enter = robots.txt): "); if (f.empty()) f = "robots.txt"; W->loadRobots(f); }
        else if (c == 2) {
            string id = readId("Robot ID: "), ty = readLine("Type (PICKER/CARRIER/HEAVYDUTY): "), loc = readId("Location: ");
            double b = readDouble("Battery 0-100: ", 0, 100); int cap = readInt("Capacity kg: ", 1, 1000);
            if (!W->graph.find(loc)) { cout << "Location does not exist.\n"; continue; }
            Robot* r = makeRobot(ty, id, loc, b, cap);
            if (!r) { cout << "Unknown type.\n"; continue; }
            if (W->robots.add(r, err)) cout << "Robot registered.\n"; else { delete r; cout << err << "\n"; }
        } else if (c == 3) {
            Robot* r = W->robots.find(readId("Robot ID: "));
            if (r) RobotList::printRow(r); else cout << "Robot not found.\n";
        } else if (c == 4) W->robots.display(false);
        else if (c == 5) W->robots.display(true);
        else {
            Robot* r = W->robots.find(readId("Robot ID: "));
            if (!r) { cout << "Robot not found.\n"; continue; }
            if (c == 6) { r->battery = readDouble("New battery (0-100): ", 0, 100); r->needsCharging = r->battery < LOW_BATTERY; cout << "Battery updated.\n"; }
            else if (c == 7) {
                string t = readId("Task ID (T + digits): ");
                if (!validId(t, "T")) cout << "Task ID must be T + digits. (Orders are assigned by Module 5.)\n";
                else if (r->status != R_AVAILABLE || !r->task.empty()) cout << "Robot is not Available / already holds an assignment.\n";
                else { r->status = R_ASSIGNED; r->task = t; cout << "Robot assigned to " << t << ".\n"; }
            } else if (c == 8) {
                if (r->status != R_ASSIGNED) cout << "Robot has no active assignment.\n";
                else if (W->orders.find(r->task)) cout << "Robot works on an order: finish or cancel it in Module 6.\n";
                else { W->robots.release(r); cout << "Robot released" << (r->needsCharging ? " - flagged as needing charging.\n" : ".\n"); }
            } else { if (W->toggleMaintenance(r, msg)) cout << msg << "\n"; else cout << "Not allowed: " << msg << "\n"; }
        }
    }
}

// ---------------- MODULE 5 + 6 menus ----------------
void planningMenu() {
    while (true) {
        cout << "\n=== MODULE 5: ASSIGNMENT & PICKING PLAN ===\n1. Process next order from the queue\n"
                "2. Plan remaining items of a Partially Fulfilled order\n3. Show plan of an assigned order\n0. Back\n";
        int c = readInt("Choice: ", 0, 3);
        if (c == 0) return;
        if (c == 1) W->processNextOrder();
        else {
            Order* o = W->orders.find(readId("Order ID: "));
            if (!o) { cout << "Order not found.\n"; continue; }
            if (c == 3) {
                if (o->plan) W->displayPlan(o->plan, o, W->robots.find(o->robotId)); else cout << "Order has no active plan.\n";
            } else if (o->status != O_PARTIAL || o->plan) cout << "Only Partially Fulfilled orders without an active plan can be re-planned.\n";
            else {
                string rep; bool ok = W->orderFullyAvailable(o, rep);
                bool partialOk = false;
                if (!ok) { cout << "Shortage: " << rep << "\n"; if (!readYesNo("Reserve only the available quantity? (y/n): ")) continue; partialOk = true; }
                W->planAndAssign(o, partialOk);
            }
        }
    }
}
void executionMenuTop() {
    string id = readId("Order ID to execute: ");
    Order* o = W->orders.find(id);
    if (!o) { cout << "Order not found.\n"; return; }
    if (!o->plan) { cout << "Order has no assigned plan (status " << orderStatusName(o->status) << ").\n"; return; }
    W->executionMenu(o);
}

// ---------------- MODULE 7 menu ----------------
void chargingMenu() {
    while (true) {
        cout << "\n=== MODULE 7: BATTERY & CHARGING ===\n1. Display charging stations\n2. Robots requiring charging\n3. Find reachable station for a robot\n"
                "4. Check slot availability\n5. Request charging (start or join queue)\n6. Add robot to waiting queue only\n"
                "7. Complete charging\n8. Update robot battery\n9. Remove robot from queue\n10. Return charged robot to Available\n0. Back\n";
        int c = readInt("Choice: ", 0, 10);
        if (c == 0) return;
        if (c == 1) { W->chargers.display(); continue; }
        if (c == 2) {
            cout << "Robots with battery below 20%:\n"; int n = 0;
            for (Robot* r = W->robots.head; r; r = r->next) if (r->battery < LOW_BATTERY) { RobotList::printRow(r); n++; }
            if (!n) cout << "  (none)\n";
            continue;
        }
        if (c == 4) {
            for (ChargingStation* s = W->chargers.head; s; s = s->next) cout << s->id << ": " << s->freeSlots() << " of " << s->slots << " slots free\n";
            continue;
        }
        Robot* r = W->robots.find(readId("Robot ID: "));
        if (!r) { cout << "Robot not found.\n"; continue; }
        ChargingStation* st = nullptr; bool fr = false;
        if (c == 3) {
            if (W->chooseStation(r, st, fr)) cout << "Chosen station: " << st->id << " at " << st->locId << (fr ? " (free slot)\n" : " (no free slot - would queue)\n");
            else cout << "No station reachable with the current battery.\n";
        } else if (c == 5) W->requestCharging(r);
        else if (c == 6) {
            if (r->status != R_AVAILABLE) { cout << "Only Available robots can join a queue.\n"; continue; }
            if (!W->chooseStation(r, st, fr)) { cout << "No station reachable.\n"; continue; }
            st->queue.enqueue(r); r->status = R_WAITING; cout << r->id << " queued at " << st->id << ".\n";
        } else if (c == 7) W->completeCharging(r);
        else if (c == 8) { r->battery = readDouble("New battery (0-100): ", 0, 100); cout << "Battery updated.\n"; }
        else if (c == 9) W->removeFromChargeQueue(r);
        else {
            if (r->status == R_CHARGING && r->battery >= 100.0) W->completeCharging(r);
            else cout << "Robot is not a fully charged robot in a slot (use option 7 to finish charging).\n";
        }
    }
}

// ---------------- MODULE 8 menu ----------------
void historyMenu() {
    while (true) {
        cout << "\n=== MODULE 8: HISTORY & UNDO ===\n1. Show most recent operation\n2. Undo most recent operation\n3. Discard top entry\n4. History size\n0. Back\n";
        int c = readInt("Choice: ", 0, 4); string msg;
        if (c == 0) return;
        if (c == 1) cout << (W->history.empty() ? string("History is empty.") : HistoryStack::describe(W->history.top())) << "\n";
        else if (c == 2) cout << (W->undoLast(msg) ? "Undone: " : "") << msg << "\n";
        else if (c == 3) { if (W->history.empty()) cout << "History is empty.\n"; else { W->history.pop(); cout << "Top entry discarded.\n"; } }
        else cout << "Entries on the stack: " << W->history.size() << "\n";
    }
}

int main() {
    W = new Warehouse();
    cout << "==== INTELLIGENT WAREHOUSE ROBOT & ORDER FULFILLMENT SYSTEM ====\n";
    W->loadAll();
    while (true) {
        cout << "\n########## MAIN MENU ##########\n1. Warehouse layout & pathways\n2. Inventory & racks\n3. Customer orders\n4. Robot fleet\n"
                "5. Robot assignment & picking plan\n6. Execute picking / delivery\n7. Battery & charging\n8. History & undo\n0. Exit\n";
        int c = readInt("Choice: ", 0, 8);
        if (c == 0) break;
        switch (c) {
            case 1: layoutMenu(); break;
            case 2: inventoryMenu(); break;
            case 3: ordersMenu(); break;
            case 4: robotsMenu(); break;
            case 5: planningMenu(); break;
            case 6: executionMenuTop(); break;
            case 7: chargingMenu(); break;
            default: historyMenu(); break;
        }
    }
    delete W;   // destructors free every manually allocated structure
    cout << "Goodbye.\n";
    return 0;
}
