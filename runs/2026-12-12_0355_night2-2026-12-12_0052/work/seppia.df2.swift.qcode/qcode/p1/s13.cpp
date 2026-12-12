#include <algorithm>
#include <cassert>
#include <vector>
#include <iostream>
#include <cstdint>
using namespace std;

struct Interval {
    int64_t lo, hi;
};

struct Result {
    vector<Interval> ivs;
    bool operator==(const vector<Interval>& o) const { return ivs == o; }
};

class IntervalTree {
    struct Node {
        int64_t max_end;
        Interval iv;
        vector<int> children;
    };
    vector<Node> nodes;
    int root;

    int newNode(const Interval& iv, vector<int>& ch) {
        int id = nodes.size();
        nodes.push_back({iv.hi, iv, std::move(ch)});
        return id;
    }

    void pull(int u) {
        int64_t mx = nodes[u].iv.hi;
        for (int c : nodes[u].children)
            mx = max(mx, nodes[c].max_end);
        nodes[u].max_end = mx;
    }

    bool overlaps(const Interval& a, const Interval& b) {
        return a.lo <= b.hi && b.lo <= a.hi;
    }

    int addChild(int u, const Interval& iv, vector<int>& ch) {
        int c = newNode(iv, {});
        ch.push_back(c);
        pull(u);
        return c;
    }

    void collect(int u, int64_t pt, vector<Interval>& out) const {
        if (nodes[u].max_end < pt) return;
        if (overlaps(nodes[u].iv, {pt, pt}))
            out.push_back(nodes[u].iv);
        for (int c : nodes[u].children)
            collect(c, pt, out);
    }

    bool doErase(int u, const Interval& target, vector<int>& ch) {
        if (nodes[u].iv == target) {
            for (int i = 0; i < (int)ch.size(); i++) {
                if (nodes[ch[i]] == target) {
                    ch.erase(ch.begin() + i);
                    pull(u);
                    return true;
                }
            }
            for (int c : ch) {
                for (int& i : nodes[c].children) {
                    if (nodes[i] == target) {
                        for (int j = 0; j < (int)nodes[c].children.size(); j++)
                            ch.push_back(nodes[c].children[j]);
                        nodes[c].children.clear();
                        ch.erase(ch.begin() + i);
                        pull(u);
                        return true;
                    }
                }
            }
            for (int c : ch)
                if (doErase(c, target, nodes[c].children)) return true;
            return false;
        }
        for (int c : ch)
            if (doErase(c, target, nodes[c].children)) {
                pull(u);
                return true;
            }
        return false;
    }

public:
    IntervalTree() : root(-1) {}

    void insert(Interval iv) {
        if (root == -1) {
            root = newNode(iv, {});
            return;
        }
        vector<int> tmp;
        insertHelper(root, iv, tmp);
        if (root == -1) return;
        pull(root);
    }

    bool erase(const Interval& target) {
        if (root == -1) return false;
        vector<int> tmp;
        bool ok = doErase(root, target, tmp);
        if (ok) pull(root);
        return ok;
    }

    vector<Interval> query(int64_t pt) const {
        vector<Interval> out;
        if (root != -1) collect(root, pt, out);
        sort(out.begin(), out.end());
        return out;
    }

private:
    void insertHelper(int u, const Interval& iv, vector<int>& ch) {
        if (overlaps(nodes[u].iv, iv)) {
            addChild(u, iv, ch);
        } else {
            bool placed = false;
            for (int& c : nodes[u].children) {
                if (!placed) {
                    int sz = ch.size();
                    insertHelper(c, iv, ch);
                    if (ch.size() > sz) placed = true;
                }
            }
            if (!placed) {
                ch.push_back(u);
                addChild(u, iv, ch);
            }
        }
    }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.query(0).empty());
        assert(t.query(100).empty());
        assert(!t.erase({0, 10}));
    }

    // Basic overlap query
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 15});
        t.insert({20, 25});
        auto r = t.query(4);
        sort(r.begin(), r.end());
        assert(r == vector<Interval>{{1,5},{3,8}});
        r = t.query(12);
        sort(r.begin(), r.end());
        assert(r == vector<Interval>{{10,15}});
        r = t.query(100);
        assert(r.empty());
    }

    // Touching endpoints
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 10});
        t.insert({10, 15});
        auto r = t.query(5);
        sort(r.begin(), r.end());
        assert(r == vector<Interval>{{1,5},{5,10}});
        r = t.query(10);
        sort(r.begin(), r.end());
        assert(r == vector<Interval>{{5,10},{10,15}});
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({3, 8});
        t.insert({10, 15});
        assert(t.erase({3, 8}));
        auto r = t.query(4);
        sort(r.begin(), r.end());
        assert(r == vector<Interval>{{1,5}});
        r = t.query(7);
        assert(r.empty());
        assert(!t.erase({99, 100}));
        assert(t.erase({1, 5}));
        assert(t.erase({10, 15}));
        assert(t.query(0).empty());
    }

    // Duplicate intervals
    {
        IntervalTree t;
        t.insert({2, 6});
        t.insert({2, 6});
        auto r = t.query(4);
        assert(r.size() == 2);
        assert(t.erase({2, 6}));
        r = t.query(4);
        assert(r.size() == 1);
    }

    cout << "All tests passed.\n";
}
