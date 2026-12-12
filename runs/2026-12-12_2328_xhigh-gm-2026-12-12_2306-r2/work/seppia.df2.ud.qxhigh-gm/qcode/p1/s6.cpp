// Interval tree: augmented BST storing CLOSED intervals [lo, hi].
// Supports insert, erase (removes one occurrence) and query(p), which returns
// every interval with lo <= p <= hi -- so intervals that merely *touch* p
// ([3,7] and p == 3 or p == 7) do overlap.
// Build & run: g++ -std=c++17 -O2 -Wall tree.cpp && ./a.out
#include <algorithm>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <utility>
#include <vector>

class IntervalTree {
public:
    using Interval = std::pair<long long, long long>;   // closed [lo, hi]

    IntervalTree() = default;
    ~IntervalTree() { destroy(root_); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    void insert(Interval iv) {                          // duplicates allowed
        assert(iv.first <= iv.second);
        root_ = insertRec(root_, iv);
        ++size_;
    }

    bool erase(Interval iv) {                           // remove ONE occurrence
        bool done = false;
        root_ = eraseRec(root_, iv, done);
        if (done) --size_;
        return done;
    }

    std::vector<Interval> query(long long p) const {    // all intervals covering p
        std::vector<Interval> out;                      // returned sorted ascending
        collect(root_, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }

    std::size_t size() const noexcept { return size_; }
    bool empty() const noexcept { return size_ == 0; }

private:
    struct Node {
        Interval iv;
        long long maxHi;                                // max hi inside subtree
        Node *lo, *hi;
        explicit Node(Interval v) : iv(v), maxHi(v.second), lo(nullptr), hi(nullptr) {}
    };

    static void pull(Node* n) {
        long long m = n->iv.second;
        if (n->lo) m = std::max(m, n->lo->maxHi);
        if (n->hi) m = std::max(m, n->hi->maxHi);
        n->maxHi = m;
    }

    static Node* insertRec(Node* n, Interval iv) {
        if (!n) return new Node(iv);
        if (iv < n->iv) n->lo = insertRec(n->lo, iv);
        else            n->hi = insertRec(n->hi, iv);   // equal keys go right
        pull(n);
        return n;
    }

    static Node* eraseMin(Node* n) {                    // splice out subtree min
        if (!n->lo) { Node* r = n->hi; delete n; return r; }
        n->lo = eraseMin(n->lo);
        pull(n);
        return n;
    }

    static Node* eraseRec(Node* n, Interval key, bool& done) {
        if (!n) return nullptr;
        if (key < n->iv)      n->lo = eraseRec(n->lo, key, done);
        else if (n->iv < key) n->hi = eraseRec(n->hi, key, done);
        else if (!done) {
            done = true;
            if (!n->lo || !n->hi) {                     // 0 or 1 child: splice out
                Node* only = n->lo ? n->lo : n->hi;
                delete n;
                return only;
            }
            Node* s = n->hi;                            // 2 children: promote the
            while (s->lo) s = s->lo;                    // in-order successor ...
            n->iv = s->iv;
            n->hi = eraseMin(n->hi);                    // ... and delete that node
        }
        else n->hi = eraseRec(n->hi, key, done);        // duplicate: keep going right
        pull(n);
        return n;
    }

    static void collect(const Node* n, long long p, std::vector<Interval>& out) {
        if (!n || n->maxHi < p) return;                 // whole subtree ends before p
        collect(n->lo, p, out);
        if (n->iv.first <= p && p <= n->iv.second) out.push_back(n->iv);
        if (p >= n->iv.first) collect(n->hi, p, out);  // right subtree keys >= n->iv
    }

    static void destroy(Node* n) {
        if (!n) return;
        destroy(n->lo); destroy(n->hi); delete n;
    }

    Node* root_ = nullptr;
    std::size_t size_ = 0;
};

using IV = IntervalTree::Interval;
using Vec = std::vector<IV>;

static Vec brute(const Vec& v, long long p) {
    Vec b;
    for (const IV& iv : v) if (iv.first <= p && p <= iv.second) b.push_back(iv);
    std::sort(b.begin(), b.end());
    return b;
}

int main() {
    // ---- empty tree ----
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.query(-1000).empty() && t.query(0).empty() && t.query(1000).empty());
    assert(!t.erase(IV{2, 5}));
    std::cout << "empty tree .......... ok\n";

    // ---- overlaps and touching endpoints ----
    t.insert(IV{1, 10});
    t.insert(IV{5, 6});
    t.insert(IV{10, 20});
    t.insert(IV{7, 7});        // degenerate point interval
    t.insert(IV{-3, 1});       // touches [1,10] at 1
    assert(t.size() == 5 && !t.empty());
    assert((t.query(-4) == Vec{}));
    assert((t.query(-3) == Vec{IV{-3, 1}}));
    assert((t.query(0)  == Vec{IV{-3, 1}}));
    assert((t.query(1)  == Vec{IV{-3, 1}, IV{1, 10}}));   // shared endpoint
    assert((t.query(2)  == Vec{IV{1, 10}}));
    assert((t.query(5)  == Vec{IV{1, 10}, IV{5, 6}}));
    assert((t.query(6)  == Vec{IV{1, 10}, IV{5, 6}}));
    assert((t.query(7)  == Vec{IV{1, 10}, IV{7, 7}}));
    assert((t.query(10) == Vec{IV{1, 10}, IV{10, 20}}));  // shared endpoint
    assert((t.query(20) == Vec{IV{10, 20}}));
    assert((t.query(21) == Vec{}));
    std::cout << "overlaps + endpoints  ok\n";

    // ---- erase ----
    assert(t.erase(IV{5, 6}) && t.size() == 4);
    assert(!t.erase(IV{5, 6}));                        // already gone
    assert(!t.erase(IV{100, 200}));                    // never inserted
    assert((t.query(5) == Vec{IV{1, 10}}) && (t.query(6) == Vec{IV{1, 10}}));
    t.insert(IV{4, 8});
    t.insert(IV{4, 8});                                // duplicates
    assert(t.size() == 6 && t.query(4).size() == 3);
    assert(t.erase(IV{4, 8}) && t.size() == 5 && t.query(4).size() == 2);
    assert(t.erase(IV{4, 8}) && t.size() == 4 && t.query(4).size() == 1);
    assert(t.erase(IV{1, 10}));                        // node with two children
    assert((t.query(0) == Vec{IV{-3, 1}}) && (t.query(7) == Vec{IV{7, 7}}));
    assert((t.query(10) == Vec{IV{10, 20}}) && (t.query(5) == Vec{}));
    assert(t.erase(IV{7, 7}) && t.erase(IV{-3, 1}) && t.erase(IV{10, 20}));
    assert(t.empty() && t.size() == 0 && t.query(5).empty());
    std::cout << "erase ................. ok\n";

    // ---- randomized cross-check against a brute-force reference ----
    unsigned st = 1234567u;
    auto rnd = [&st] { st = st * 1664525u + 1013904223u; return st >> 8; };
    IntervalTree big;
    Vec ref;
    for (int i = 0; i < 400; ++i) {
        long long a = static_cast<long long>(rnd() % 41) - 20;
        ref.push_back(IV{a, a + static_cast<long long>(rnd() % 9)});
        big.insert(ref.back());
    }
    assert(big.size() == ref.size());
    for (long long p = -25; p <= 35; ++p) assert(big.query(p) == brute(ref, p));
    Vec rest;                                          // erase every other interval
    for (std::size_t i = 0; i < ref.size(); ++i) {
        if (i % 2 == 0) assert(big.erase(ref[i]));
        else rest.push_back(ref[i]);
    }
    assert(big.size() == rest.size());
    for (long long p = -25; p <= 35; ++p) assert(big.query(p) == brute(rest, p));
    std::cout << "random cross-check ... ok\n";

    std::cout << "all tests passed\n";
    return 0;
}
