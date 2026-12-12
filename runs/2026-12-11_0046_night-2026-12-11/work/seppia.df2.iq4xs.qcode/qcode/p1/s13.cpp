#include <algorithm>
#include <cassert>
#include <iostream>
#include <optional>
#include <vector>

struct Interval {
    int lo, hi;
};

struct Node {
    Interval iv;
    int maxHi;
    Node* left = nullptr;
    Node* right = nullptr;
    int sz = 1;
};

class IntervalTree {
    Node* root_ = nullptr;

    static int sz(Node* n) { return n ? n->sz : 0; }
    static int maxHi(Node* n) { return n ? n->maxHi : -1'000'000'000; }

    void upd(Node* n) {
        n->sz = 1 + sz(n->left) + sz(n->right);
        n->maxHi = std::max({n->iv.hi, maxHi(n->left), maxHi(n->right)});
    }

    Node* insert(Node* n, Interval iv) {
        if (!n) return new Node{iv, iv.hi};
        if (iv.lo <= n->iv.lo) {
            n->left = insert(n->left, iv);
        } else {
            n->right = insert(n->right, iv);
        }
        upd(n);
        return n;
    }

    Node* minNode(Node* n) {
        while (n && n->left) n = n->left;
        return n;
    }

    Node* erase(Node* n, Interval iv) {
        if (!n) return nullptr;
        if (iv.lo == n->iv.lo && iv.hi == n->iv.hi) {
            if (!n->left) { auto r = n->right; delete n; return r; }
            Node* m = minNode(n->right);
            n->iv = m->iv;
            n->right = erase(n->right, m->iv);
            upd(n);
            return n;
        }
        if (iv.lo <= n->iv.lo) {
            n->left = erase(n->left, iv);
        } else {
            n->right = erase(n->right, iv);
        }
        upd(n);
        return n;
    }

    void queryHelper(Node* n, int pt, std::vector<Interval>& out) const {
        if (!n) return;
        if (maxHi(n) < pt) return;
        if (n->iv.lo <= pt && pt <= n->iv.hi)
            out.push_back(n->iv);
        if (n->left && maxHi(n->left) >= pt)
            queryHelper(n->left, pt, out);
        queryHelper(n->right, pt, out);
    }

    void clear(Node* n) {
        if (!n) return;
        clear(n->left);
        clear(n->right);
        delete n;
    }

public:
    IntervalTree() = default;
    ~IntervalTree() { clear(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(Interval iv) { root_ = insert(root_, iv); }
    void erase(Interval iv) { root_ = erase(root_, iv); }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> out;
        queryHelper(root_, pt, out);
        std::sort(out.begin(), out.end(), [](const Interval& a, const Interval& b) {
            return std::tie(a.lo, a.hi) < std::tie(b.lo, b.hi);
        });
        return out;
    }

    int size() const { return sz(root_); }
    bool empty() const { return root_ == nullptr; }
};

int main() {
    // Empty tree
    {
        IntervalTree t;
        assert(t.empty());
        assert(t.size() == 0);
        assert(t.query(5).empty());
        t.erase({1, 3}); // erase on empty tree should not crash
        assert(t.empty());
    }

    // Basic overlaps
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({5, 15});
        t.insert({12, 20});
        assert(t.size() == 3);

        auto q = t.query(7);
        assert(q.size() == 2);
        assert(q[0] == Interval{1, 10});
        assert(q[1] == Interval{5, 15});

        q = t.query(15);
        assert(q.size() == 2);
        assert(q[0] == Interval{5, 15});
        assert(q[1] == Interval{12, 20});

        q = t.query(25);
        assert(q.empty());

        q = t.query(0);
        assert(q.empty());
    }

    // Touching endpoints (inclusive)
    {
        IntervalTree t;
        t.insert({1, 5});
        t.insert({5, 10});
        t.insert({10, 15});

        // Point 5 overlaps both [1,5] and [5,10]
        auto q = t.query(5);
        assert(q.size() == 2);

        // Point 10 overlaps [5,10] and [10,15]
        q = t.query(10);
        assert(q.size() == 2);

        // Point 1 is endpoint of first interval
        q = t.query(1);
        assert(q.size() == 1);
    }

    // Single point intervals
    {
        IntervalTree t;
        t.insert({3, 3});
        t.insert({3, 3}); // duplicate
        t.insert({7, 7});
        assert(t.size() == 3);

        auto q = t.query(3);
        assert(q.size() == 2);
        assert(q.empty() == false);

        q = t.query(7);
        assert(q.size() == 1);
        assert(q[0] == Interval{7, 7});
    }

    // Erase
    {
        IntervalTree t;
        t.insert({1, 10});
        t.insert({5, 15});
        t.insert({12, 20});
        t.insert({8, 9});

        t.erase({5, 15});
        assert(t.size() == 3);
        auto q = t.query(7);
        assert(q.size() == 2);

        t.erase({1, 10});
        assert(t.size() == 2);
        q = t.query(7);
        // [8,9] and [12,20] remain; only [8,9] covers 7
        assert(q.size() == 1);
        assert(q[0] == Interval{8, 9});

        t.erase({12, 20});
        assert(t.size() == 1);
        t.erase({8, 9});
        assert(t.empty());
        assert(t.query(5).empty());
    }

    // Non-overlapping query intervals
    {
        IntervalTree t;
        t.insert({1, 3});
        t.insert({10, 20});
        t.insert({30, 40});
        t.insert({50, 60});

        auto q = t.query(2);
        assert(q.size() == 1);
        assert(q[0] == Interval{1, 3});

        q = t.query(25);
        assert(q.empty());

        q = t.query(40);
        assert(q.size() == 1);
        assert(q[0] == Interval{30, 40});
    }

    // Larger set with many intervals
    {
        IntervalTree t;
        for (int i = 0; i < 20; ++i) {
            t.insert({i * 2, i * 2 + 5});
        }
        assert(t.size() == 20);

        // Point 10 should overlap [6,11], [8,13], [10,15], [4,9], [2,7], [0,5], etc.
        auto q = t.query(10);
        for (auto& iv : q) {
            assert(iv.lo <= 10 && 10 <= iv.hi);
        }

        // Verify count: intervals where lo <= 10 and hi >= 10
        // lo=2k, hi=2k+5 => 2k <= 10 and 2k+5 >= 10 => k <= 5 and k >= 2.5 => k in {3,4,5}
        // Actually k can be 0..5 for lo<=10, and k>=3 for hi>=10
        // k in {3,4,5} => 3 intervals? Let's recheck.
        // k=3: [6,11] yes. k=4: [8,13] yes. k=5: [10,15] yes.
        // k=2: [4,9] hi=9 < 10, no. k=6: [12,17] lo=12>10, no.
        assert(q.size() == 3);
    }

    std::cout << "All tests passed.\n";
    return 0;
}
