#include <algorithm>
#include <cassert>
#include <iostream>
#include <iterator>
#include <set>
#include <utility>
#include <vector>

// Interval tree: closed intervals [lo, hi], keyed by lo.
// Query(p) returns all intervals containing point p (lo <= p <= hi).
class IntervalTree {
public:
    using Interval = std::pair<long long, long long>;
    using Key      = std::pair<long long, long long>; // (lo, hi) for multiset key
    using Handle   = std::multiset<Key>::const_iterator;

    // Insert [lo, hi]; returns a handle usable with erase().
    Handle insert(long long lo, long long hi) {
        assert(lo <= hi);
        return data_.insert({lo, hi});
    }

    // Erase an interval previously inserted; returns number erased (0 or 1).
    std::size_t erase(Handle h) {
        auto n = data_.erase(h);
        return static_cast<std::size_t>(n);
    }

    std::size_t erase(long long lo, long long hi) {
        return data_.erase({lo, hi});
    }

    // All intervals overlapping the closed point p.
    std::vector<Interval> query(long long p) const {
        std::vector<Interval> out;
        // First interval with lo <= p: first key not less than (p, +inf).
        auto it = data_.lower_bound({p, std::numeric_limits<long long>::min()});
        // Scan left while intervals can still reach p (their hi >= p).
        while (it != data_.begin()) {
            --it;
            if (it->second < p) break; // sorted by lo, and any earlier has smaller lo
            out.push_back({it->first, it->second});
        }
        // Note: because keys are (lo, hi), intervals with lo > p are after;
        // intervals with lo == p but hi >= p are included above via lower_bound
        // landing after them. Handle the lo == p boundary explicitly:
        auto eq = data_.lower_bound({p, std::numeric_limits<long long>::min()});
        while (eq != data_.end() && eq->first == p) {
            if (eq->second >= p) out.push_back({eq->first, eq->second});
            ++eq;
        }
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
        return out;
    }

    bool empty() const { return data_.empty(); }
    std::size_t size() const { return data_.size(); }

private:
    std::multiset<Key> data_; // sorted by lo, then hi
};

int main() {
    using IT = IntervalTree;

    // Empty tree.
    {
        IT t;
        assert(t.empty());
        assert(t.query(0).empty());
        assert(t.query(42).empty());
        assert(t.erase(1, 2) == 0);
    }

    // Basic overlaps.
    {
        IT t;
        t.insert(1, 10);
        t.insert(5, 6);
        t.insert(20, 30);
        assert(t.size() == 3);

        auto r = t.query(5);
        assert((r == std::vector<IT::Interval>{{1, 10}, {5, 6}}));

        auto q = t.query(100);
        assert(q.empty());

        // Point inside only one interval.
        auto m = t.query(25);
        assert((m == std::vector<IT::Interval>{{20, 30}}));
    }

    // Touching endpoints: closed intervals [1,3] and [3,5] overlap at 3.
    {
        IT t;
        t.insert(1, 3);
        t.insert(3, 5);
        t.insert(5, 7);

        auto r = t.query(3);
        assert((r == std::vector<IT::Interval>{{1, 3}, {3, 5}}));

        auto q = t.query(5);
        assert((q == std::vector<IT::Interval>{{3, 5}, {5, 7}}));

        // Strictly between two disjoint intervals: no overlap.
        auto g = t.query(4);
        assert((g == std::vector<IT::Interval>{{3, 5}}));
    }

    // Erase.
    {
        IT t;
        auto h1 = t.insert(1, 10);
        t.insert(4, 6);
        auto h2 = t.insert(8, 12);

        auto r = t.query(9);
        assert(r.size() == 2);

        assert(t.erase(h2) == 1);
        assert(t.size() == 2);

        auto r2 = t.query(9);
        assert((r2 == std::vector<IT::Interval>{{1, 10}}));

        // Erase by value; duplicate intervals both removed.
        assert(t.erase(1, 10) == 1);
        t.insert(1, 10);
        t.insert(1, 10);
        assert(t.erase(1, 10) == 2);
        assert(t.query(9).empty() || t.query(9).size() == 0);
        // The {4,6} interval remains.
        assert((t.query(5) == std::vector<IT::Interval>{{4, 6}}));

        // Handle-based erase after value erase must not resurrect anything.
        assert(t.erase(h1) == 0); // h1 was already removed by value erase
        assert(t.size() == 1);
    }

    std::cout << "All interval tree tests passed.\n";
    return 0;
}
