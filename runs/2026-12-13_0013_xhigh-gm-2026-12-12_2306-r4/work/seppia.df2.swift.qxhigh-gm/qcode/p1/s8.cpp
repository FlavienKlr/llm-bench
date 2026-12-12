#include <algorithm>
#include <cassert>
#include <memory>
#include <random>
#include <utility>
#include <vector>

// Center-based interval tree (C++17). Intervals are inclusive [lo, hi].
class IntervalTree {
public:
    using I = std::pair<long long, long long>;

    bool insert(I it) {
        assert(it.first <= it.second);
        if (!root) root = makeCentered({it});
        else insertRec(*root, it);
        return true;
    }

    bool erase(I it) {
        if (!root) return false;
        if (!eraseRec(*root, it)) return false;
        if (nodeEmpty(*root)) root.reset();
        return true;
    }

    std::vector<I> query(long long p) const {
        std::vector<I> out;
        collect(root.get(), p, out);
        return out;
    }

    bool empty() const { return size() == 0; }

    size_t size() const {
        auto f = [&](const auto& self, const Node* n) -> size_t {
            if (!n) return 0;
            return n->cont.size() + n->left.size() + n->right.size()
                 + self(self, n->lc.get()) + self(self, n->rc.get());
        };
        return f(f, root.get());
    }

private:
    struct Node {
        long long center;
        std::vector<I> cont, left, right;
        std::unique_ptr<Node> lc, rc;
        explicit Node(long long c) : center(c) {}
    };
    std::unique_ptr<Node> root;

    static long long centerOf(const std::vector<I>& v) {
        long long lo = v[0].first, hi = v[0].second;
        for (const auto& it : v) { lo = std::min(lo, it.first); hi = std::max(hi, it.second); }
        return (lo + hi) / 2;
    }

    static void place(Node& n, const I& it) {
        if (it.second < n.center) n.left.push_back(it);
        else if (it.first > n.center) n.right.push_back(it);
        else n.cont.push_back(it);
    }

    static std::unique_ptr<Node> makeCentered(std::vector<I> v) {
        auto n = std::make_unique<Node>(centerOf(v));
        for (const auto& it : v) place(*n, it);
        return n;
    }

    // Pull every interval of src (and its descendants) up into dst.
    static void drain(Node& src, Node& dst) {
        for (const auto& it : src.cont) place(dst, it);
        for (const auto& it : src.left) place(dst, it);
        for (const auto& it : src.right) place(dst, it);
        if (src.lc) drain(*src.lc, dst);
        if (src.rc) drain(*src.rc, dst);
    }

    static bool nodeEmpty(const Node& n) {
        return n.cont.empty() && n.left.empty() && n.right.empty() && !n.lc && !n.rc;
    }

    void insertRec(Node& n, const I& it) {
        if (it.second < n.center) {
            if (!n.lc) n.lc = makeCentered({it});
            else insertRec(*n.lc, it);
        } else if (it.first > n.center) {
            if (!n.rc) n.rc = makeCentered({it});
            else insertRec(*n.rc, it);
        } else {
            n.cont.push_back(it);
        }
    }

    static bool eraseRec(Node& n, const I& it) {
        int which;
        if (it.second < n.center) which = 1;
        else if (it.first > n.center) which = 2;
        else which = 0;
        std::vector<I>* buckets[3] = {&n.cont, &n.left, &n.right};
        auto& v = *buckets[which];
        auto pos = std::find(v.begin(), v.end(), it);
        if (pos == v.end()) return false;
        v.erase(pos);
        if (v.empty()) {
            if (which == 1 && n.lc) { drain(*n.lc, n); n.lc.reset(); }
            else if (which == 2 && n.rc) { drain(*n.rc, n); n.rc.reset(); }
        }
        return true;
    }

    void collect(const Node* n, long long p, std::vector<I>& out) const {
        if (!n) return;
        if (p < n.center) {
            for (const auto& it : n.cont) if (it.first <= p) out.push_back(it);
            for (const auto& it : n.left) if (it.second >= p) out.push_back(it);
            collect(n.lc.get(), p, out);
        } else {
            for (const auto& it : n.cont) out.push_back(it);
            for (const auto& it : n.left) if (it.second >= p) out.push_back(it);
            collect(n.rc.get(), p, out);
        }
    }
};

int main() {
    using I = IntervalTree::I;

    // Empty tree.
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());
    assert(!t.erase({1, 2}));

    t.insert({1, 10});
    t.insert({15, 20});
    t.insert({5, 7});
    t.insert({3, 5});
    t.insert({20, 25});
    assert(t.size() == 5);

    auto q = t.query(5);
    std::sort(q.begin(), q.end());
    assert((q == std::vector<I>({ {1, 10}, {3, 5}, {5, 7} })));
    assert(t.query(0).empty());          // before all starts
    assert(t.query(12).empty());         // in a gap
    assert(t.query(15) == std::vector<I>({ {15, 20} }));
    assert(t.query(25) == std::vector<I>({ {20, 25} }));

    // Touching endpoints count as overlapping.
    t.insert({100, 110});
    t.insert({110, 120});
    assert(t.query(110).size() == 2);
    assert(t.query(109).size() == 1);
    assert(t.query(121).empty());

    // Erase.
    assert(t.erase({1, 10}));
    q = t.query(5);
    std::sort(q.begin(), q.end());
    assert((q == std::vector<I>({ {3, 5}, {5, 7} })));
    assert(!t.erase({42, 43}));          // not present
    assert(t.erase({5, 7}));
    assert(t.query(5) == std::vector<I>({ {3, 5} }));

    // Erase everything.
    for (I iv : std::vector<I>({ {3, 5}, {15, 20}, {20, 25}, {100, 110}, {110, 120} }))
        assert(t.erase(iv));
    assert(t.empty());
    assert(t.query(50).empty());

    // Randomized cross-check against a brute-force vector.
    std::mt19937 rng(12345);
    IntervalTree rt;
    std::vector<I> naive;
    for (int i = 0; i < 3000; ++i) {
        I iv{static_cast<long long>(rng() % 50), static_cast<long long>(rng() % 50 + rng() % 20)};
        rt.insert(iv);
        naive.push_back(iv);
        if (i % 3 == 0 && !naive.empty()) {
            auto pos = naive.begin() + rng() % naive.size();
            assert(rt.erase(*pos));
            naive.erase(pos);
        }
        long long p = static_cast<long long>(rng() % 90);
        auto a = rt.query(p);
        std::vector<I> b;
        for (const auto& it : naive) if (it.first <= p && p <= it.second) b.push_back(it);
        std::sort(a.begin(), a.end());
        std::sort(b.begin(), b.end());
        assert(a == b);
    }
    return 0;
}
