// Interval tree over closed integer intervals: insert, erase, query(point).
// A BST keyed by (lo, hi) augmented with the maximum hi of each subtree, so a
// point query prunes any subtree whose intervals all end before the point.
#include <algorithm>
#include <cassert>
#include <climits>
#include <cstdint>
#include <iostream>
#include <vector>

struct Interval { long long lo = 0, hi = 0; };
inline bool operator<(const Interval& a, const Interval& b) {
    return a.lo != b.lo ? a.lo < b.lo : a.hi < b.hi;
}
inline bool operator==(const Interval& a, const Interval& b) { return !(a < b) && !(b < a); }
std::ostream& operator<<(std::ostream& os, const Interval& v) {
    return os << "[" << v.lo << "," << v.hi << "]";
}

class IntervalTree {
 public:
    IntervalTree() = default;
    ~IntervalTree() { clear(); }
    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    bool insert(Interval v) {  // false if malformed (lo > hi) or already stored
        if (v.lo > v.hi) return false;
        bool added = false;
        root_ = insertRec(root_, v, added);
        return added;
    }
    bool erase(Interval v) {  // false if v is not stored
        bool removed = false;
        root_ = eraseRec(root_, v, removed);
        return removed;
    }
    std::vector<Interval> query(long long p) const {  // all intervals with lo <= p <= hi
        std::vector<Interval> out;
        queryRec(root_, p, out);
        std::sort(out.begin(), out.end());
        return out;
    }
    std::size_t size() const { return n_; }
    bool empty() const { return n_ == 0; }
    void clear() { destroy(root_); root_ = nullptr; n_ = 0; }

 private:
    struct Node {
        Interval iv;
        long long maxHi;  // maximum hi over this subtree
        Node *left = nullptr, *right = nullptr;
        explicit Node(Interval i) : iv(i), maxHi(i.hi) {}
    };
    Node* root_ = nullptr;
    std::size_t n_ = 0;

    static long long maxHi(const Node* t) { return t ? t->maxHi : LLONG_MIN; }
    static void pull(Node* t) { t->maxHi = std::max(t->iv.hi, std::max(maxHi(t->left), maxHi(t->right))); }
    static void destroy(Node* t) { if (t) { destroy(t->left); destroy(t->right); delete t; } }

    Node* insertRec(Node* t, Interval v, bool& added) {
        if (!t) { t = new Node(v); ++n_; added = true; return t; }
        if (v == t->iv) return t;
        if (v < t->iv) t->left = insertRec(t->left, v, added);
        else t->right = insertRec(t->right, v, added);
        pull(t);
        return t;
    }
    static Node* unlinkMin(Node* t) {  // remove smallest node of subtree rooted at t
        if (!t->left) { Node* r = t->right; delete t; return r; }
        t->left = unlinkMin(t->left);
        pull(t);
        return t;
    }
    Node* eraseRec(Node* t, Interval v, bool& removed) {
        if (!t) return nullptr;
        if (v < t->iv) t->left = eraseRec(t->left, v, removed);
        else if (t->iv < v) t->right = eraseRec(t->right, v, removed);
        else {
            --n_; removed = true;
            if (!t->left) { Node* r = t->right; delete t; return r; }
            if (!t->right) { Node* l = t->left; delete t; return l; }
            Node* succ = t->right;  // two children: promote successor key, then unlink it
            while (succ->left) succ = succ->left;
            t->iv = succ->iv;
            t->right = unlinkMin(t->right);
        }
        pull(t);
        return t;
    }
    void queryRec(const Node* t, long long p, std::vector<Interval>& out) const {
        if (!t || t->maxHi < p) return;  // every hi in this subtree is < p
        queryRec(t->left, p, out);
        if (t->iv.lo <= p && p <= t->iv.hi) out.push_back(t->iv);
        if (t->iv.lo > p) return;  // every key to the right has lo > p
        queryRec(t->right, p, out);
    }
};

namespace {
Interval iv(long long lo, long long hi) { return Interval{lo, hi}; }
bool has(const std::vector<Interval>& v, Interval x) {
    return std::find(v.begin(), v.end(), x) != v.end();
}
using VI = std::vector<Interval>;

void testEmptyTree() {
    IntervalTree t;
    assert(t.empty() && t.size() == 0);
    assert(t.query(-1000).empty() && t.query(0).empty() && t.query(1000).empty());
    assert(!t.erase(iv(1, 2)));   // erase from an empty tree
    assert(!t.insert(iv(5, 4)));  // malformed interval is rejected
    t.clear();
    assert(t.empty() && t.size() == 0);
}

void testOverlapsAndTouching() {
    IntervalTree t;
    assert(t.insert(iv(1, 3)) && t.insert(iv(3, 7)) && t.insert(iv(7, 7)) && t.insert(iv(-10, -4)));
    assert(!t.insert(iv(1, 3)));  // duplicate rejected
    assert(t.size() == 4);
    VI at3 = t.query(3);  // touching endpoints: both closed intervals overlap
    assert(at3.size() == 2 && has(at3, iv(1, 3)) && has(at3, iv(3, 7)));
    std::cout << "point 3 overlaps " << at3[0] << " and " << at3[1] << "\n";
    assert(t.query(1) == VI{iv(1, 3)});
    assert(t.query(7) == VI{iv(3, 7), iv(7, 7)});
    assert(t.query(-4) == VI{iv(-10, -4)});
    assert(t.query(-11).empty() && t.query(0).empty() && t.query(8).empty());
}

void testErase() {
    // BST: root [10,20] with children [5,50] and [30,40]; leaves [1,3] and [60,70].
    IntervalTree t;
    for (Interval v : {iv(10, 20), iv(5, 50), iv(30, 40), iv(60, 70), iv(1, 3)}) assert(t.insert(v));
    assert(t.size() == 5);
    assert(t.query(15) == VI{iv(5, 50), iv(10, 20)});
    assert(t.query(35) == VI{iv(5, 50), iv(30, 40)});
    assert(t.query(65) == VI{iv(60, 70)});
    assert(t.erase(iv(1, 3)));  // leaf
    assert(t.size() == 4 && !t.erase(iv(1, 3)));
    assert(t.erase(iv(30, 40)));  // node with a single child
    assert(t.query(35) == VI{iv(5, 50)});
    assert(t.erase(iv(10, 20)));  // root with two children
    assert(t.size() == 2 && t.query(65) == VI{iv(60, 70)});
    assert(t.query(15) == VI{iv(5, 50)});
    assert(t.erase(iv(60, 70)));  // successor key was promoted into the old root
    assert(t.size() == 1 && !t.erase(iv(42, 43)));
    assert(t.erase(iv(5, 50)));
    assert(t.empty() && t.size() == 0 && t.query(15).empty());
}

void testStressAgainstBruteForce() {
    IntervalTree t;
    VI ref;
    std::uint64_t s = 0x9E3779B97F4A7C15ULL;
    auto rnd = [&]() { s = s * 6364136223846793005ULL + 1442695040888963407ULL; return (s >> 33) % 20; };
    for (int i = 0; i < 300; ++i) {
        long long lo = static_cast<long long>(rnd()), hi = lo + static_cast<long long>(rnd());
        if (t.insert(iv(lo, hi))) ref.push_back(iv(lo, hi));
    }
    assert(t.size() == ref.size());
    const auto check = [&]() {
        for (long long p = -5; p <= 45; ++p) {
            VI brute;
            for (const Interval& x : ref) if (x.lo <= p && p <= x.hi) brute.push_back(x);
            std::sort(brute.begin(), brute.end());
            assert(t.query(p) == brute);
        }
    };
    check();
    VI keep;
    for (std::size_t i = 0; i < ref.size(); ++i) {
        if (i % 2 == 0) assert(t.erase(ref[i]));
        else keep.push_back(ref[i]);
    }
    assert(!t.erase(iv(-100, -50)));
    ref.swap(keep);
    assert(t.size() == ref.size());
    check();
    t.clear();
    assert(t.empty() && t.query(10).empty());
}
}  // namespace

int main() {
    testEmptyTree();
    testOverlapsAndTouching();
    testErase();
    testStressAgainstBruteForce();
    std::cout << "all tests passed\n";
    return 0;
}
