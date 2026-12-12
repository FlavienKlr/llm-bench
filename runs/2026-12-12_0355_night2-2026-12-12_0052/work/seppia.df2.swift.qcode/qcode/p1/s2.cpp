#include <cassert>
#include <vector>
#include <algorithm>
using namespace std;

struct Interval {
    int lo, hi;
    bool operator<(const Interval& o) const { return lo < o.lo; }
};

struct Node {
    Interval iv;
    int maxHi;
    Node* l;
    Node* r;
    int sz;
    Node(const Interval& i) : iv(i), maxHi(i.hi), l(nullptr), r(nullptr), sz(1) {}
};

static int subtreeMax(const Node* n) { return n ? n->maxHi : INT_MIN; }
static int szOf(const Node* n) { return n ? n->sz : 0; }

static void pull(Node* n) {
    n->maxHi = max({n->iv.hi, subtreeMax(n->l), subtreeMax(n->r)});
    n->sz = 1 + szOf(n->l) + szOf(n->r);
}

static Node* insert(Node* n, const Interval& iv) {
    if (!n) return new Node(iv);
    if (iv.lo <= n->iv.lo) {
        n->l = insert(n->l, iv);
    } else {
        n->r = insert(n->r, iv);
    }
    pull(n);
    return n;
}

static Node* minNode(Node* n) {
    while (n->l) n = n->l;
    return n;
}

static Node* erase(Node* n, const Interval& iv) {
    if (!n) return nullptr;
    if (!(iv < n->iv) && !(n->iv < iv)) {
        if (!n->l) { auto* save = n; n = n->r; delete save; return n; }
        Node* m = minNode(n->r);
        n->iv = m->iv;
        n->r = erase(n->r, m->iv);
    } else if (iv < n->iv) {
        n->l = erase(n->l, iv);
    } else {
        n->r = erase(n->r, iv);
    }
    if (!n) return nullptr;
    pull(n);
    return n;
}

static void queryHelper(const Node* n, int pt, vector<Interval>& out) {
    if (!n || subtreeMax(n) < pt) return;
    queryHelper(n->l, pt, out);
    if (n->iv.lo <= pt && pt <= n->iv.hi) out.push_back(n->iv);
    queryHelper(n->r, pt, out);
}

static vector<Interval> query(Node* n, int pt) {
    vector<Interval> out;
    queryHelper(n, pt, out);
    return out;
}

static void freeTree(Node* n) {
    if (!n) return;
    freeTree(n->l);
    freeTree(n->r);
    delete n;
}

int main() {
    Node* root = nullptr;

    // Empty tree query returns nothing
    assert(query(root, 5).empty());

    // Insert intervals: [1,4], [6,8], [3,5], [10,15], [0,2], [7,12]
    root = insert(root, {1, 4});
    root = insert(root, {6, 8});
    root = insert(root, {3, 5});
    root = insert(root, {10, 15});
    root = insert(root, {0, 2});
    root = insert(root, {7, 12});

    // Query point 3 -> overlaps: [1,4], [3,5], [0,2]
    {
        auto res = query(root, 3);
        vector<pair<int,int>> v;
        for (auto& iv : res) v.push_back({iv.lo, iv.hi});
        sort(v.begin(), v.end());
        assert(v.size() == 3);
        assert(v[0] == make_pair(0, 2));
        assert(v[1] == make_pair(1, 4));
        assert(v[2] == make_pair(3, 5));
    }

    // Query point 0 -> overlaps: [0,2], [1,4] (touching endpoint at 0)
    {
        auto res = query(root, 0);
        vector<pair<int,int>> v;
        for (auto& iv : res) v.push_back({iv.lo, iv.hi});
        sort(v.begin(), v.end());
        assert(v.size() == 2);
        assert(v[0] == make_pair(0, 2));
        assert(v[1] == make_pair(1, 4));
    }

    // Query point 7 -> overlaps: [6,8], [7,12]
    {
        auto res = query(root, 7);
        vector<pair<int,int>> v;
        for (auto& iv : res) v.push_back({iv.lo, iv.hi});
        sort(v.begin(), v.end());
        assert(v.size() == 2);
        assert(v[0] == make_pair(6, 8));
        assert(v[1] == make_pair(7, 12));
    }

    // Touching endpoint: query point 5 -> overlaps [3,5] (endpoint touch), not [1,4]
    {
        auto res = query(root, 5);
        vector<pair<int,int>> v;
        for (auto& iv : res) v.push_back({iv.lo, iv.hi});
        sort(v.begin(), v.end());
        assert(v.size() == 1);
        assert(v[0] == make_pair(3, 5));
    }

    // Query point 20 -> no overlaps
    {
        assert(query(root, 20).empty());
    }

    // Erase [3,5], then query point 3 should yield [1,4] and [0,2] only
    root = erase(root, {3, 5});
    {
        auto res = query(root, 3);
        vector<pair<int,int>> v;
        for (auto& iv : res) v.push_back({iv.lo, iv.hi});
        sort(v.begin(), v.end());
        assert(v.size() == 2);
        assert(v[0] == make_pair(0, 2));
        assert(v[1] == make_pair(1, 4));
    }

    // Erase [6,8], query point 7 -> only [7,12]
    root = erase(root, {6, 8});
    {
        auto res = query(root, 7);
        vector<pair<int,int>> v;
        for (auto& iv : res) v.push_back({iv.lo, iv.hi});
        sort(v.begin(), v.end());
        assert(v.size() == 1);
        assert(v[0] == make_pair(7, 12));
    }

    // Erase all remaining intervals
    root = erase(root, {10, 15});
    root = erase(root, {0, 2});
    root = erase(root, {1, 4});
    root = erase(root, {7, 12});

    // Empty tree
    assert(root == nullptr);
    assert(query(root, 5).empty());

    // Re-insert into empty tree works
    root = insert(root, {2, 6});
    {
        auto res = query(root, 4);
        assert(res.size() == 1);
        assert(res[0].lo == 2 && res[0].hi == 6);
    }

    freeTree(root);
    return 0;
}
