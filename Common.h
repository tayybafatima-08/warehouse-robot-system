// Common.h - shared constants, input validation helpers and a small integer queue (used by BFS)
#pragma once
#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <string>
#include <cctype>
#include <cstdlib>
#include <climits>
#include <cmath>
using namespace std;

const double SAFETY_RESERVE = 10.0;   // a plan may start only if battery >= consumption + 10
const double LOW_BATTERY    = 20.0;   // robot "needs charging" below this level
const int    INF_DIST       = INT_MAX; // "unreachable" marker used by Dijkstra

// ---------- string helpers ----------
inline string trim(const string& s) {
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) a++;
    while (b > a && isspace((unsigned char)s[b - 1])) b--;
    return s.substr(a, b - a);
}
inline string toUpper(string s) {
    for (size_t i = 0; i < s.size(); i++) s[i] = (char)toupper((unsigned char)s[i]);
    return s;
}
// true when id = prefix followed by one or more digits (e.g. validId("RK04","RK"))
inline bool validId(const string& id, const string& prefix) {
    if (id.size() <= prefix.size()) return false;
    if (id.compare(0, prefix.size(), prefix) != 0) return false;
    for (size_t i = prefix.size(); i < id.size(); i++)
        if (!isdigit((unsigned char)id[i])) return false;
    return true;
}
inline string underscoresToSpaces(string s) {
    for (size_t i = 0; i < s.size(); i++) if (s[i] == '_') s[i] = ' ';
    return s;
}

// ---------- number parsing (never throws) ----------
inline bool parseInt(const string& s, int& out) {
    if (s.empty() || s.size() > 9) return false;
    size_t i = 0; bool neg = false;
    if (s[0] == '-') { neg = true; i = 1; if (s.size() == 1) return false; }
    long v = 0;
    for (; i < s.size(); i++) {
        if (!isdigit((unsigned char)s[i])) return false;
        v = v * 10 + (s[i] - '0');
    }
    out = (int)(neg ? -v : v);
    return true;
}
inline bool parseDouble(const string& s, double& out) {
    if (s.empty()) return false;
    istringstream in(s);
    in >> out;
    return !in.fail() && in.eof();
}

// ---------- validated console input ----------
inline string readLine(const string& prompt) {
    cout << prompt;
    string s;
    if (!getline(cin, s)) { cout << "\n[Input closed - exiting]\n"; exit(0); }
    return trim(s);
}
inline int readInt(const string& prompt, int lo, int hi) {
    while (true) {
        string s = readLine(prompt);
        int v;
        if (parseInt(s, v) && v >= lo && v <= hi) return v;
        cout << "  Invalid input. Enter a whole number between " << lo << " and " << hi << ".\n";
    }
}
inline double readDouble(const string& prompt, double lo, double hi) {
    while (true) {
        string s = readLine(prompt);
        double v;
        if (parseDouble(s, v) && v >= lo && v <= hi) return v;
        cout << "  Invalid input. Enter a number between " << lo << " and " << hi << ".\n";
    }
}
inline bool readYesNo(const string& prompt) {
    while (true) {
        string s = toUpper(readLine(prompt));
        if (s == "Y" || s == "YES") return true;
        if (s == "N" || s == "NO") return false;
        cout << "  Please answer y or n.\n";
    }
}
inline string readId(const string& prompt) { return toUpper(readLine(prompt)); }

// ---------- manual FIFO queue of ints (linked list) used by BFS ----------
struct IntNode { int value; IntNode* next; };
class IntQueue {
    IntNode* front; IntNode* rear;
    IntQueue(const IntQueue&) = delete;
    IntQueue& operator=(const IntQueue&) = delete;
public:
    IntQueue() : front(nullptr), rear(nullptr) {}
    ~IntQueue() { while (!empty()) pop(); }
    bool empty() const { return front == nullptr; }
    void push(int v) {
        IntNode* n = new IntNode{ v, nullptr };
        if (rear) rear->next = n; else front = n;
        rear = n;
    }
    int pop() {
        IntNode* n = front; int v = n->value;
        front = n->next; if (!front) rear = nullptr;
        delete n; return v;
    }
};
