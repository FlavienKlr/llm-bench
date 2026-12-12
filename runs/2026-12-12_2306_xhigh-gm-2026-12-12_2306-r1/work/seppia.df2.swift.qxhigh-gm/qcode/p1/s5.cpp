#include <cassert>
#include <algorithm>
#include <memory>
#include <vector>

struct Interval {
    int l, r;  // closed interval [l, r]; overlaps point x iff l <= x <= r
    bool operator==(const Interval& o) const { return l == o.l && r == o.r; }
};

namespace {

struct Node {
    Interval iv;
    int maxR;                       // max right endpoint in this subtree
    std::unique_ptr<Node> L, R;
    explicit Node(Interval i) : iv(i), maxR(i.r) {}
};

void pull(Node* n) {
    n->maxR = n->iv.r;
    if (n->L) n->maxR = std::max(n->maxR, n->L->maxR);
    if (n->R) n->maxR = std::max(n->R->maxR ? n->maxR : n->maxR, n->R->maxR);
}

bool lessKey(const Interval& a, const Interval& b) {
    return a.l != b.l ? a.l < b.l : a.r < b.r;
}

std::unique_ptr<Node> insertNode(std::unique_ptr<Node> n, Interval iv) {
    if (!n) return std::make_unique<Node>(iv);
    if (lessKey(iv, n->iv)) n->L = insertNode(std::move(n->L), iv);
    else if (lessKey(n->iv, iv)) n->R = insertNode(std::move(n->R), iv);
    pull(n.get());
    return n;
}

std::unique_ptr<Node> eraseNode(std::unique_ptr<Node> n, Interval iv) {
    if (!n) return nullptr;
    if (lessKey(iv, n->iv)) n->L = eraseNode(std::move(n->L), iv);
    else if (lessKey(n->iv, iv)) n->R = eraseNode(std::move(n->R), iv);
    else {
        if (!n->L) return std::move(n->R);
        if (!n->R) return std::move(n->L);
        Node* s = n->R.get();                 // in-order successor
        while (s->L) s = s->L.get();
        n->iv = s->iv;
        n->R = eraseNode(std::move(n->R), s->iv);
    }
    pull(n.get());
    return n;
}

void queryNode(const Node* n, int x, std::vector<Interval>& out) {
    if (!n || n->maxR < x) return;            // no right endpoint >= x below
    if (n->iv.l <= x && n->iv.r >= x) out.push_back(n->iv);
    queryNode(n->L.get(), x, out);
    if (n->iv.l <= x) queryNode(n->R.get(), x, out);  // right keys > n->iv.l
}

}  // namespace

class IntervalTree {
    std::unique_ptr<Node> root;
public:
    void insert(Interval iv) { root = insertNode(std::move(root), iv); }

    bool erase(Interval iv) {
        Node* before = root.get();
        root = eraseNode(std::move(root), iv);
        return root.get() != before;
    }

    std::vector<Interval> query(int x) const {
        std::vector<Interval> out;
        queryNode(root.get(), x, out);
        return out;
    }
};

int main() {
    auto cmp = [](const Interval& a, const Interval& b) {
        return a.l != b.l ? a.l < b.l : a.r < b.r;
    };
    auto check = [&](const IntervalTree& t, int x, std::vector<Interval> want) {
        auto got = t.query(x);
        std::sort(got.begin(), got.end(), cmp);
        std::sort(want.begin(), want.end(), cmp);
        assert(got == want);
    };

    // Empty tree: queries return nothing, erase fails.
    {
        IntervalTree t;
        check(t, 0, {});
        check(t, 42, {});
        assert(!t.erase({2, 3}));
        assert(t.query(7).empty());
    }

    IntervalTree t;
    for (Interval iv : {Interval{1, 3}, Interval{6, 7}, Interval{8, 10},
                        Interval{2, 9}, Interval{5, 5}})
        t.insert(iv);
    t.insert({1, 3});  // duplicate is ignored

    // Point strictly inside several intervals.
    check(t, 2, {{1, 3}, {2, 9}});
    check(t, 5, {{2, 9}, {5, 5}});
    check(t, 6, {{2, 9}, {6, 7}});
    check(t, 9, {{2, 9}, {8, 10}});

    // Touching endpoints: x == l and x == r count as overlap.
    check(t, 3, {{1, 3}, {2, 9}});
    check(t, 10, {{8, 10}});

    // Outside all intervals.
    check(t, 0, {});
    check(t, 11, {});

    // Erase an existing interval, then re-query.
    assert(t.erase({2, 9}));
    check(t, 2, {{1, 3}});
    check(t, 5, {{5, 5}});
    check(t, 9, {{8, 10}});

    // Erasing a missing interval fails and changes nothing.
    assert(!t.erase({2, 9}));
    check(t, 9, {{8, 10}});

    // Remove remaining intervals one by one.
    for (Interval iv : {Interval{1, 3}, Interval{5, 5},
                        Interval{6, 7}, Interval{8, 10}})
        assert(t.erase(iv));
    check(t, 0, {});
    check(t, 5, {});
    check(t, 10, {});

    return 0;
}
