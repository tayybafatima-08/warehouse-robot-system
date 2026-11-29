// Graph.h - MODULE 1: warehouse layout as an undirected weighted graph (custom adjacency list)
// Contains: Location/Edge nodes, Path (route as linked list), Graph (BFS + Dijkstra), DistMap helper.
#pragma once
#include "Common.h"

enum LocType { RACK_LOC, PACKING_LOC, CHARGING_LOC };
inline string locTypeName(LocType t) { return t == RACK_LOC ? "RACK" : (t == PACKING_LOC ? "PACKING" : "CHARGING"); }
inline bool parseLocType(const string& s, LocType& t) {
    string u = toUpper(s);
    if (u == "RACK") { t = RACK_LOC; return true; }
    if (u == "PACKING") { t = PACKING_LOC; return true; }
    if (u == "CHARGING") { t = CHARGING_LOC; return true; }
    return false;
}

struct Location;
struct Edge {                 // one entry of an adjacency list
    Location* to; int dist; bool blocked; Edge* next;
};
struct Location {             // one graph node; owns its adjacency list
    string id; LocType type; string name;
    Edge* edges; Location* next; int index;   // index = position used by array based algorithms
};

// ---- a route: linked list of location IDs plus total distance ----
struct PathNode { string id; PathNode* next; };
class Path {
    PathNode* head; PathNode* tail;
    Path(const Path&) = delete;
    Path& operator=(const Path&) = delete;
public:
    int count; int distance;
    Path() : head(nullptr), tail(nullptr), count(0), distance(0) {}
    ~Path() { clear(); }
    void clear() {
        while (head) { PathNode* n = head; head = head->next; delete n; }
        tail = nullptr; count = 0; distance = 0;
    }
    void append(const string& id) {
        PathNode* n = new PathNode{ id, nullptr };
        if (tail) tail->next = n; else head = n;
        tail = n; count++;
    }
    void prepend(const string& id) {
        PathNode* n = new PathNode{ id, head };
        head = n; if (!tail) tail = n; count++;
    }
    const PathNode* first() const { return head; }
    string firstId() const { return head ? head->id : ""; }
    string lastId() const { return tail ? tail->id : ""; }
    string toString() const {
        string s;
        for (PathNode* n = head; n; n = n->next) { s += n->id; if (n->next) s += " -> "; }
        return s;
    }
};

class Graph {
    Location* head; Location* tail; int n;
    Graph(const Graph&) = delete;
    Graph& operator=(const Graph&) = delete;

    Edge* findEdge(Location* a, Location* b) {
        for (Edge* e = a->edges; e; e = e->next) if (e->to == b) return e;
        return nullptr;
    }
    void appendEdge(Location* a, Location* b, int d, bool blocked) {
        Edge* e = new Edge{ b, d, blocked, nullptr };
        if (!a->edges) { a->edges = e; return; }
        Edge* t = a->edges; while (t->next) t = t->next;
        t->next = e;
    }
    void unlinkEdge(Location* a, Location* b) {
        Edge** pp = &a->edges;
        while (*pp) {
            if ((*pp)->to == b) { Edge* d = *pp; *pp = d->next; delete d; return; }
            pp = &(*pp)->next;
        }
    }
    Location** buildIndex() {            // index -> Location* lookup table (caller deletes)
        Location** arr = new Location*[n > 0 ? n : 1];
        for (Location* l = head; l; l = l->next) arr[l->index] = l;
        return arr;
    }
public:
    Graph() : head(nullptr), tail(nullptr), n(0) {}
    ~Graph() {
        while (head) {
            Location* l = head; head = head->next;
            while (l->edges) { Edge* e = l->edges; l->edges = e->next; delete e; }
            delete l;
        }
    }
    int size() const { return n; }
    Location* firstLocation() const { return head; }

    // Op 7: search a location by ID
    Location* find(const string& id) const {
        for (Location* l = head; l; l = l->next) if (l->id == id) return l;
        return nullptr;
    }
    // Op 3: add a location (unique ID, valid type)
    bool addLocation(const string& id, LocType type, const string& name, string& err) {
        if (!validId(id, "L")) { err = "Location ID must be L followed by digits."; return false; }
        if (find(id)) { err = "Location " + id + " already exists."; return false; }
        Location* l = new Location{ id, type, name, nullptr, nullptr, n++ };
        if (tail) tail->next = l; else head = l;
        tail = l;
        return true;
    }
    // Op 4: add a pathway (both adjacency lists), distance > 0, no duplicates
    bool addPathway(const string& a, const string& b, int dist, bool blocked, string& err) {
        Location* x = find(a); Location* y = find(b);
        if (!x || !y) { err = "Both locations must exist."; return false; }
        if (x == y) { err = "A pathway cannot connect a location to itself."; return false; }
        if (dist <= 0) { err = "Distance must be greater than 0."; return false; }
        if (findEdge(x, y)) { err = "Pathway " + a + "-" + b + " already exists."; return false; }
        appendEdge(x, y, dist, blocked);
        appendEdge(y, x, dist, blocked);
        return true;
    }
    // Op 5a: remove a pathway completely (from both adjacency lists)
    bool removePathway(const string& a, const string& b, string& err) {
        Location* x = find(a); Location* y = find(b);
        if (!x || !y) { err = "Both locations must exist."; return false; }
        if (!findEdge(x, y)) { err = "No pathway between " + a + " and " + b + "."; return false; }
        unlinkEdge(x, y); unlinkEdge(y, x);
        return true;
    }
    // returns -1 = no pathway, 0 = OPEN, 1 = BLOCKED
    int pathwayStatus(const string& a, const string& b) {
        Location* x = find(a); Location* y = find(b);
        if (!x || !y) return -1;
        Edge* e = findEdge(x, y);
        if (!e) return -1;
        return e->blocked ? 1 : 0;
    }
    // Op 5b / 6: block (keep edge, status BLOCKED) or reopen a pathway
    bool setPathwayBlocked(const string& a, const string& b, bool blocked, string& err) {
        Location* x = find(a); Location* y = find(b);
        if (!x || !y) { err = "Both locations must exist."; return false; }
        Edge* e1 = findEdge(x, y); Edge* e2 = findEdge(y, x);
        if (!e1 || !e2) { err = "No pathway between " + a + " and " + b + "."; return false; }
        if (e1->blocked == blocked) { err = blocked ? "Pathway is already BLOCKED." : "Pathway is already OPEN."; return false; }
        e1->blocked = blocked; e2->blocked = blocked;
        return true;
    }
    // Op 2: display every location with its connections (blocked ones clearly marked)
    void display() {
        cout << "\n----- WAREHOUSE LAYOUT (" << n << " locations) -----\n";
        for (Location* l = head; l; l = l->next) {
            cout << l->id << " [" << locTypeName(l->type) << "] " << l->name << "\n";
            if (!l->edges) cout << "      (no pathways)\n";
            for (Edge* e = l->edges; e; e = e->next) {
                cout << "      -> " << e->to->id << "  distance " << e->dist;
                if (e->blocked) cout << "   *** BLOCKED ***";
                cout << "\n";
            }
        }
    }

    // ---- Dijkstra core: O(V^2) array version (no priority_queue allowed) ----
    // Tie-break: equal distance -> fewer locations (hops). If still equal, the predecessor
    // that was finalised first (smaller distance, then fewer hops, then lower node index) wins.
    // BLOCKED pathways are ignored.
    void runDijkstra(Location* src, int* dist, int* hops, int* prev) {
        Location** byIdx = buildIndex();
        bool* done = new bool[n];
        for (int i = 0; i < n; i++) { dist[i] = INF_DIST; hops[i] = INF_DIST; prev[i] = -1; done[i] = false; }
        dist[src->index] = 0; hops[src->index] = 0;
        for (int iter = 0; iter < n; iter++) {
            int u = -1;
            for (int i = 0; i < n; i++) {
                if (done[i] || dist[i] == INF_DIST) continue;
                if (u == -1 || dist[i] < dist[u] || (dist[i] == dist[u] && hops[i] < hops[u])) u = i;
            }
            if (u == -1) break;
            done[u] = true;
            for (Edge* e = byIdx[u]->edges; e; e = e->next) {
                if (e->blocked) continue;
                int v = e->to->index;
                if (done[v]) continue;
                int nd = dist[u] + e->dist, nh = hops[u] + 1;
                if (nd < dist[v] || (nd == dist[v] && nh < hops[v])) { dist[v] = nd; hops[v] = nh; prev[v] = u; }
            }
        }
        delete[] done; delete[] byIdx;
    }
    // Op 9/10: shortest route (fills 'out'); false when unreachable or a location is missing
    bool shortestPath(const string& a, const string& b, Path& out) {
        Location* s = find(a); Location* t = find(b);
        if (!s || !t) return false;
        int* dist = new int[n]; int* hops = new int[n]; int* prev = new int[n];
        runDijkstra(s, dist, hops, prev);
        bool ok = dist[t->index] != INF_DIST;
        if (ok) {
            Location** byIdx = buildIndex();
            out.clear();
            out.distance = dist[t->index];
            for (int cur = t->index; cur != -1; cur = prev[cur]) out.prepend(byIdx[cur]->id);
            delete[] byIdx;
        }
        delete[] dist; delete[] hops; delete[] prev;
        return ok;
    }
    // Op 8: connectivity using BFS (ignores BLOCKED pathways)
    bool connected(const string& a, const string& b) {
        Location* s = find(a); Location* t = find(b);
        if (!s || !t) return false;
        Location** byIdx = buildIndex();
        bool* seen = new bool[n];
        for (int i = 0; i < n; i++) seen[i] = false;
        IntQueue q; q.push(s->index); seen[s->index] = true;
        bool found = (s == t);
        while (!q.empty() && !found) {
            int u = q.pop();
            for (Edge* e = byIdx[u]->edges; e; e = e->next) {
                if (e->blocked || seen[e->to->index]) continue;
                seen[e->to->index] = true;
                if (e->to == t) { found = true; break; }
                q.push(e->to->index);
            }
        }
        delete[] seen; delete[] byIdx;
        return found;
    }
    // true when every consecutive pair of the route is still an existing OPEN pathway
    bool pathOpen(const Path& p) {
        const PathNode* a = p.first();
        while (a && a->next) {
            Location* x = find(a->id); Location* y = find(a->next->id);
            if (!x || !y) return false;
            Edge* e = findEdge(x, y);
            if (!e || e->blocked) return false;
            a = a->next;
        }
        return true;
    }
};

// Distances from one source to every location (one Dijkstra run, then O(V) lookups)
class DistMap {
    Graph& g; int* dist; bool valid;
    DistMap(const DistMap&) = delete;
    DistMap& operator=(const DistMap&) = delete;
public:
    DistMap(Graph& graph, const string& src) : g(graph), dist(nullptr), valid(false) {
        Location* s = g.find(src);
        if (!s) return;
        int n = g.size();
        dist = new int[n]; int* hops = new int[n]; int* prev = new int[n];
        g.runDijkstra(s, dist, hops, prev);
        delete[] hops; delete[] prev;
        valid = true;
    }
    ~DistMap() { delete[] dist; }
    int to(const string& id) const {          // -1 when unreachable or unknown
        if (!valid) return -1;
        Location* l = g.find(id);
        if (!l || dist[l->index] == INF_DIST) return -1;
        return dist[l->index];
    }
};
