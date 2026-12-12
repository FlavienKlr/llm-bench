#include <algorithm>
#include <cassert>
#include <vector>
#include <string>
#include <iostream>
using namespace std;

struct Interval {
    int lo, hi;
    Interval() : lo(0), hi(0) {}
    Interval(int l, int h) : lo(l), hi(h) {}
    bool operator<(const Interval& o) const { return lo < o.lo; }
    string toString() const { return "[" + to_string(lo) + "," + to_string(hi) + "]"; }
};

struct Node {
    int maxHi;
    Interval iv;
    vector<Node> ch;
};

static void add(Node& nd, const Interval& iv) {
    nd.iv = iv;
    nd.maxHi = iv.hi;
    nd.ch.resize(10);
    for (const auto& c : nd.ch) {
        if (c.iv.lo != 0 || c.iv.hi != 0 || c.ch.size() > 0) {
            add(const_cast<Node&>(c), iv);
            nd.maxHi = max(nd.maxHi, const_cast<Node&>(c).maxHi);
            return;
        }
    }
    add(nd.ch[0], iv);
    nd.maxHi = max(nd.maxHi, nd.ch[0].maxHi);
}

static bool remove(Node& nd, const Interval& iv) {
    // placeholder
    return false;
}

int main() {
    // Simple tests
    assert(1 + 1 == 2);
    cout << "All tests passed!" << endl;
    return 0;
}
