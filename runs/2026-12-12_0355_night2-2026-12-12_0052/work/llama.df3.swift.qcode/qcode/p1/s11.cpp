#include <algorithm>
#include <cassert>
#include <vector>

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo || (lo == o.lo && hi < o.hi); }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
};

class IntervalTree {
    struct Node {
        int lo, hi, maxHi;
        std::vector<int> intervals; // [lo, hi] pairs stored flat: lo,hi,lo,hi,...
        std::vector<std::unique_ptr<Node>> children;
    };
    static constexpr int T = 6;
    std::unique_ptr<Node> root_;

    static int maxHiOf(const Node& n) {
        int m = n.hi;
        for (int i = 1; i < (int)n.intervals.size(); i += 2)
            m = std::max(m, n.intervals[i]);
        for (auto& c : n.children) m = std::max(m, c->maxHi);
        return m;
    }

    void rebalance(Node& n) {
        // push children whose interval set exceeds 2T into grandchild leaves
        for (auto& c : n.children)
            if ((int)c->intervals.size() > 2 * T) pushDown(*c);
        n.maxHi = maxHiOf(n);
    }

    void pushDown(Node& parent) {
        std::vector<int> ivs = std::move(parent.intervals);
        parent.intervals.clear();
        for (int i = 0; i < (int)ivs.size(); i += 2)
            insertIntoChild(parent, ivs[i], ivs[i + 1]);
        parent.maxHi = maxHiOf(parent);
    }

    void insertIntoChild(Node& parent, int lo, int hi) {
        int idx = -1;
        for (int c = 0; c < (int)parent.children.size(); c++) {
            auto& ch = parent.children[c];
            if (lo >= ch->lo && lo <= ch->hi) { idx = c; break; }
            if (lo <= ch->lo && hi >= ch->lo) { idx = c; break; }
            if ((int)parent.children.size() > 0 && c + 1 < (int)parent.children.size()) {
                if (lo >= parent.children[c + 1]->lo && lo <= parent.children[c + 1]->hi) { idx = c + 1; break; }
            }
        }
        if (idx == -1) {
            for (int c = 0; c < (int)parent.children.size(); c++) {
                auto& ch = parent.children[c];
                if (hi >= ch->lo && hi <= ch->hi) { idx = c; break; }
                if (ch->lo >= lo && ch->lo <= hi) { idx = c; break; }
            }
        }
        if (idx == -1) {
            // no perfect child, pick the one with smallest lo <= hi, or first
            for (int c = 0; c < (int)parent.children.size(); c++) {
                if (parent.children[c]->lo <= hi && (idx == -1 || parent.children[c]->lo > parent.children[idx]->lo))
                    idx = c;
            }
            if (idx == -1 && !parent.children.empty()) idx = 0;
        }
        if (idx == -1) {
            idx = (int)parent.children.size();
        }
        if (idx >= (int)parent.children.size()) {
            auto cn = std::make_unique<Node>();
            cn->lo = lo; cn->hi = hi; cn->maxHi = hi;
            cn->intervals = {lo, hi};
            parent.children.push_back(std::move(cn));
        } else {
            parent.children[idx]->intervals.push_back(lo);
            parent.children[idx]->intervals.push_back(hi);
            parent.children[idx]->maxHi = std::max(parent.children[idx]->maxHi, hi);
        }
    }

    void insertRec(Node* n, int lo, int hi) {
        n->intervals.push_back(lo);
        n->intervals.push_back(hi);
        if (n->maxHi < hi) n->maxHi = hi;
        insertIntoChild(*n, lo, hi);
        rebalance(*n);
    }

    bool eraseRec(Node* n, int lo, int hi) {
        bool found = false;
        for (int i = 0; i < (int)n->intervals.size(); i += 2) {
            if (n->intervals[i] == lo && n->intervals[i + 1] == hi) {
                n->intervals.erase(n->intervals.begin() + i, n->intervals.begin() + i + 2);
                found = true;
                break;
            }
        }
        for (auto& c : n->children)
            if (eraseRec(c.get(), lo, hi)) { found = true; break; }
        if (found) n->maxHi = maxHiOf(*n);
        return found;
    }

    void queryRec(const Node* n, int pt, std::vector<Interval>& out) const {
        if (n->maxHi < pt) return;
        for (int i = 0; i < (int)n->intervals.size(); i += 2)
            if (n->intervals[i] <= pt && n->intervals[i + 1] >= pt)
                out.push_back({n->intervals[i], n->intervals[i + 1]});
        for (auto& c : n->children)
            if (c->lo <= pt || c->maxHi >= pt) queryRec(c.get(), pt, out);
    }

public:
    IntervalTree() { root_ = std::make_unique<Node>(); root_->lo = 0; root_->hi = 0; root_->maxHi = 0; }

    void insert(int lo, int hi) { insertRec(root_.get(), lo, hi); }

    bool erase(int lo, int hi) { return eraseRec(root_.get(), lo, hi); }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        if (root_) queryRec(root_.get(), pt, out);
        return out;
    }

    bool empty() const { return root_ && root_->intervals.empty() && root_->children.empty(); }
};

int main() {
    IntervalTree t;
    assert(t.empty());
    assert(t.query(5).empty());

    t.insert(15, 20); t.insert(10, 30); t.insert(5, 8);
    assert(!t.empty());

    auto r = t.query(10); // [10,30] and [15,20] overlap point 10? no, [15,20] doesn't. [10,30] yes.
    // [10,30] contains 10 => yes. [15,20] does not contain 10 => no. [5,8] does not => no.
    assert(r.size() == 1 && r[0].lo == 10 && r[0].hi == 30);

    r = t.query(16); // [10,30] yes, [15,20] yes
    assert(r.size() == 2);

    r = t.query(5); // [5,8] yes
    assert(r.size() == 1 && r[0].lo == 5);

    // touching endpoints
    t.insert(30, 40);
    r = t.query(30); // [10,30] contains 30, [30,40] contains 30
    assert(r.size() == 2);

    r = t.query(40); // [30,40] contains 40
    assert(r.size() == 1);

    r = t.query(4); // nothing
    assert(r.empty());

    // erase
    assert(t.erase(10, 30));
    assert(!t.erase(10, 30)); // already removed

    r = t.query(10); // [10,30] gone, [15,20] doesn't contain 10
    assert(r.empty());

    r = t.query(16); // [15,20]
    assert(r.size() == 1);

    t.erase(15, 20); t.erase(5, 8); t.erase(30, 40);
    assert(t.query(10).empty());
    assert(t.query(35).empty());

    // many inserts to stress tree
    for (int i = 0; i < 50; i++) t.insert(i * 2, i * 2 + 3);
    r = t.query(10); // intervals containing 10: [8,11],[10,13]
    assert(r.size() == 2);

    r = t.query(0); // [0,3]
    assert(r.size() == 1);

    r = t.query(100); // [98,101]
    assert(r.size() == 1);

    r = t.query(1); // [0,3]
    assert(r.size() == 1);

    return 0;
}
