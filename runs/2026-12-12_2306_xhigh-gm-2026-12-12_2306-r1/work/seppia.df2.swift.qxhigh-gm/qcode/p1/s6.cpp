// Interval tree = treap ordered by interval low end, augmented with the
// maximum high end of each subtree: insert / erase / query(point) in O(log n + k).
#include <algorithm>
#include <cassert>
#include <climits>
#include <initializer_list>
#include <memory>
#include <random>
#include <set>
#include <utility>
#include <vector>

struct Interval {
    int lo = 0, hi = 0, count = 1;   // count = multiplicity of identical intervals
    bool operator<(const Interval& o) const { return lo != o.lo ? lo < o.lo : hi < o.hi; }
    bool operator==(const Interval& o) const { return lo == o.lo && hi == o.hi; }
    bool overlaps(int p) const { return lo <= p && p <= hi; }
};

class IntervalTree {
  public:
    IntervalTree() : rng_(0x5eedu) {}
    void insert(int lo, int hi) {
        assert(lo <= hi);
        root_ = insertRec(std::move(root_), Interval{lo, hi, 1});
    }
    bool erase(int lo, int hi) { return eraseRec(root_, Interval{lo, hi, 1}); }
    std::vector<Interval> query(int p) const {
        std::vector<Interval> out;
        queryRec(root_.get(), p, out);
        return out;
    }
    bool empty() const { return root_ == nullptr; }
    int size() const { return size_; }

  private:
    struct Node {
        Interval iv;
        int maxHi;
        unsigned pri;
        std::unique_ptr<Node> l, r;
        Node(Interval i, unsigned p) : iv(std::move(i)), pri(p) { maxHi = iv.hi; }
    };
    static int hiOf(const std::unique_ptr<Node>& t) { return t ? t->maxHi : INT_MIN; }
    static void pull(Node* t) { t->maxHi = std::max({t->iv.hi, hiOf(t->l), hiOf(t->r)}); }
    static std::unique_ptr<Node> rotR(std::unique_ptr<Node> y) {
        std::unique_ptr<Node> x = std::move(y->l);
        y->l = std::move(x->r);
        x->r = std::move(y);
        pull(x->r.get()); pull(x.get());
        return x;
    }
    static std::unique_ptr<Node> rotL(std::unique_ptr<Node> x) {
        std::unique_ptr<Node> y = std::move(x->r);
        x->r = std::move(y->l);
        y->l = std::move(x);
        pull(y->l.get()); pull(y.get());
        return y;
    }
    std::unique_ptr<Node> insertRec(std::unique_ptr<Node> t, Interval iv) {
        if (!t) { ++size_; return std::make_unique<Node>(std::move(iv), rng_()); }
        if (iv < t->iv) {
            t->l = insertRec(std::move(t->l), std::move(iv));
            if (t->l->pri > t->pri) return rotR(std::move(t));
        } else if (t->iv < iv) {
            t->r = insertRec(std::move(t->r), std::move(iv));
            if (t->r->pri > t->pri) return rotL(std::move(t));
        } else { ++t->iv.count; ++size_; }
        pull(t.get());
        return t;
    }
    static bool eraseRec(std::unique_ptr<Node>& t, const Interval& iv) {
        if (!t) return false;
        if (iv < t->iv) { bool ok = eraseRec(t->l, iv); if (ok) pull(t.get()); return ok; }
        if (t->iv < iv) { bool ok = eraseRec(t->r, iv); if (ok) pull(t.get()); return ok; }
        if (t->iv.count > 1) { --t->iv.count; return true; }
        if (!t->l) { t = std::move(t->r); return true; }
        if (!t->r) { t = std::move(t->l); return true; }
        bool goRight = t->l->pri > t->r->pri;
        std::unique_ptr<Node> nt = goRight ? rotR(std::move(t)) : rotL(std::move(t));
        bool ok = eraseRec(goRight ? nt->r : nt->l, iv);
        assert(ok);
        pull(nt.get());
        t = std::move(nt);
        return true;
    }
    static void queryRec(const Node* t, int p, std::vector<Interval>& out) {
        if (!t || t->maxHi < p) return;            // subtree ends before p
        queryRec(t->l.get(), p, out);
        if (t->iv.overlaps(p)) out.push_back(t->iv);
        if (t->iv.lo <= p) queryRec(t->r.get(), p, out);
    }
    std::unique_ptr<Node> root_;
    int size_ = 0;
    std::mt19937 rng_;
};

static void check(const IntervalTree& t, int p, std::initializer_list<std::pair<int, int>> want) {
    std::vector<Interval> got = t.query(p);
    assert(got.size() == want.size());
    size_t i = 0;
    for (auto e : want) {
        assert(got[i].lo == e.first && got[i].hi == e.second);
        ++i;
    }
}

int main() {
    IntervalTree t;                                // empty tree
    assert(t.empty() && t.size() == 0);
    check(t, 0, {});
    assert(!t.erase(1, 2));
    assert(t.empty() && t.size() == 0);

    t.insert(1, 5); t.insert(2, 3); t.insert(6, 9); t.insert(0, 0); t.insert(5, 5);
    assert(!t.empty() && t.size() == 5);
    check(t, -1, {});
    check(t, 0, {{0, 0}});
    check(t, 2, {{1, 5}, {2, 3}});                // several overlapping, sorted by lo
    check(t, 4, {{1, 5}, {2, 3}});
    check(t, 5, {{1, 5}, {5, 5}});                // touching endpoints count as overlap
    check(t, 6, {{6, 9}});
    check(t, 9, {{6, 9}});
    check(t, 10, {});

    t.insert(3, 4); t.insert(3, 4);               // duplicates
    assert(t.size() == 7);
    check(t, 3, {{1, 5}, {2, 3}, {3, 4}});
    bool ok = t.erase(3, 4);
    assert(ok && t.size() == 6);
    check(t, 3, {{1, 5}, {2, 3}, {3, 4}});        // one copy left
    ok = t.erase(3, 4);
    assert(ok && t.size() == 5);
    check(t, 3, {{1, 5}, {2, 3}});
    assert(!t.erase(3, 4) && !t.erase(42, 43));

    ok = t.erase(1, 5);                           // erase inside: aggregates must update
    assert(ok);
    check(t, 2, {{2, 3}});
    check(t, 4, {});
    assert(t.erase(5, 5));
    assert(t.erase(0, 0));
    assert(t.erase(6, 9));
    assert(t.empty() && t.size() == 0);
    check(t, 5, {});

    // Randomised cross-check against a brute-force scan.
    std::mt19937 g(7);
    std::set<std::pair<int, int>> seen;
    std::vector<Interval> ref;
    for (int i = 0; i < 400; ++i) {
        int a = static_cast<int>(g() % 40);
        int b = a + static_cast<int>(g() % 10);
        if (seen.insert({a, b}).second) ref.push_back(Interval{a, b, 1});
    }
    IntervalTree big;
    for (const auto& iv : ref) big.insert(iv.lo, iv.hi);
    assert(big.size() == static_cast<int>(ref.size()));
    auto brute = [](const std::vector<Interval>& v, int p) {
        std::vector<Interval> w;
        for (const auto& iv : v) if (iv.overlaps(p)) w.push_back(iv);
        std::sort(w.begin(), w.end());
        return w;
    };
    for (int p = -5; p <= 55; ++p) assert(big.query(p) == brute(ref, p));

    std::vector<Interval> keep;
    for (size_t i = 0; i < ref.size(); ++i) {
        if (i % 3 != 0) { keep.push_back(ref[i]); continue; }
        ok = big.erase(ref[i].lo, ref[i].hi);
        assert(ok);
    }
    assert(big.size() == static_cast<int>(keep.size()));
    for (int p = -5; p <= 55; ++p) assert(big.query(p) == brute(keep, p));
    for (const auto& iv : keep) {
        ok = big.erase(iv.lo, iv.hi);
        assert(ok);
    }
    assert(big.empty() && big.size() == 0);
    check(big, 20, {});
    return 0;
}
