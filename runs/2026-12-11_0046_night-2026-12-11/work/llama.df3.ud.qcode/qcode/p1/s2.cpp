#include <algorithm>
#include <cassert>
#include <iostream>
#include <string>
#include <vector>

namespace std {
    template <> struct hash<pair<int,int>> {
        size_t operator()(const pair<int,int>& p) const {
            return hash<long long>()((long long)p.first * 2000003LL ^ p.second);
        }
    };
}

class IntervalTree {
    vector<pair<int,int>> m;
    vector<size_t> mMax;
    int mN;

    int search(int lo, int hi, int x) {
        if (lo >= mN) return -1;
        if (m[lo].second < x) return search(lo + 1, hi, x);
        if (x < m[lo].first) return -1;
        if (mMax[lo] < x) return -1;
        if (m[lo].first <= x && x <= m[lo].second) return lo;
        int r = search(lo + 1, hi, x);
        if (r != -1) return r;
        return search(mMax[lo], hi, x);
    }

    int lowerBound(int lo, int hi, int x) {
        while (lo < hi) {
            int mid = lo + (hi - lo) / 2;
            if (m[mid].first < x) lo = mid + 1;
            else hi = mid;
        }
        return lo;
    }

    void build(int lo, int hi) {
        if (lo >= hi) return;
        if (lo + 1 == hi) return;
        int mid = lo + (hi - lo) / 2;
        build(lo, mid);
        build(mid, hi);
        mMax[mid] = *max_element(m.begin() + mid, m.begin() + hi,
                      [](const pair<int,int>& a, const pair<int,int>& b) { return a.second < b.second; });
    }

public:
    IntervalTree() : mN(0) {}

    void insert(int l, int r) {
        assert(l <= r);
        m.push_back({l, r});
        mN = m.size();
        if (mMax.size() < mN) mMax.resize(mN);
        mMax[mN - 1] = r;
        int pos = lowerBound(0, mN - 1, l);
        m.insert(m.begin() + pos, {l, r});
        mN = m.size();
        mMax.resize(mN);
        build(0, mN);
    }

    void erase(int l, int r) {
        auto it = find(m.begin(), m.end(), make_pair(l, r));
        if (it != m.end()) {
            m.erase(it);
            mN = m.size();
            if (mN == 0) { mMax.clear(); return; }
            mMax.resize(mN);
            build(0, mN);
        }
    }

    bool query(int x) {
        if (mN == 0) return false;
        return search(0, mN, x) != -1;
    }

    size_t size() const { return mN; }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(!t.query(5));
    assert(!t.query(0));
    assert(t.size() == 0);

    // Single interval
    t.insert(3, 7);
    assert(t.query(3));   // left endpoint
    assert(t.query(7));   // right endpoint
    assert(t.query(5));   // interior
    assert(!t.query(2));  // before
    assert(!t.query(8));  // after
    assert(t.size() == 1);

    // Touching endpoints: insert adjacent intervals
    t.insert(7, 10);  // [7,10] touches [3,7] at point 7
    assert(t.query(7));  // point 7 overlaps both
    assert(t.query(6));  // overlaps [3,7] only
    assert(t.query(8));  // overlaps [7,10] only
    assert(t.query(9));  // overlaps [7,10] only

    // More intervals
    t.insert(15, 20);
    assert(!t.query(14));
    assert(t.query(15));
    assert(t.query(20));
    assert(!t.query(21));
    assert(!t.query(11));

    // Touching endpoint with new interval
    t.insert(20, 25);  // [20,25] touches [15,20] at point 20
    assert(t.query(20));  // overlaps [15,20] and [20,25]

    // Erase middle interval
    t.erase(3, 7);
    assert(!t.query(5));   // [3,7] removed
    assert(!t.query(3));
    assert(t.query(7));    // [7,10] still present
    assert(t.size() == 3);

    // Erase another
    t.erase(7, 10);
    assert(!t.query(7));
    assert(!t.query(8));
    assert(t.query(15));
    assert(t.size() == 2);

    // Erase all
    t.erase(15, 20);
    t.erase(20, 25);
    assert(t.size() == 0);
    assert(!t.query(0));
    assert(!t.query(15));
    assert(!t.query(20));

    // Stress test with many intervals
    IntervalTree big;
    for (int i = 0; i < 100; i += 2) {
        big.insert(i, i + 5);
    }
    // Each interval [i, i+5] for i even, 0..98
    // Point 1 should be in [0,5]
    assert(big.query(1));
    // Point 3 should be in [0,5] and [2,7]
    assert(big.query(3));
    // Point 100 should be beyond all
    assert(!big.query(100));
    // Point 103 should be in [98,103]
    assert(big.query(103));

    std::cout << "All tests passed!" << std::endl;
    return 0;
}
