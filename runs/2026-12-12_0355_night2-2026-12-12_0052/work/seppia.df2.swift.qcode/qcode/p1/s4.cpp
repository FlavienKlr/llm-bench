#include <algorithm>
#include <cassert>
#include <set>
#include <string>
#include <utility>
#include <vector>

class IntervalTree {
public:
    using Interval = std::pair<int, int>;  // [lo, hi]

    void insert(Interval iv) {
        auto hint = std::lower_bound(starts_.begin(), starts_.end(), iv.first);
        starts_.insert(hint, iv);
        auto pos = std::distance(starts_.begin(), hint);
        max_end_[pos] = iv.second;
        rebuild_max(pos);
    }

    void erase(Interval iv) {
        auto it = starts_.find(iv);
        if (it == starts_.end()) return;
        auto pos = std::distance(starts_.begin(), it);
        starts_.erase(it);
        if (pos >= max_end_.size()) {
            max_end_.clear();
            return;
        }
        // Recompute max_end_ from pos onward.
        rebuild_max_from(pos);
    }

    std::vector<Interval> query(int pt) const {
        std::vector<Interval> res;
        for (auto it = starts_.lower_bound({std::numeric_limits<int>::min(), pt});
             it != starts_.end(); ++it) {
            auto pos = std::distance(starts_.begin(), it);
            if (max_end_[pos] < pt) break;
            if (it->second >= pt) res.push_back(*it);
        }
        return res;
    }

    bool empty() const { return starts_.empty(); }

private:
    std::multiset<Interval> starts_;
    std::vector<int> max_end_;

    void rebuild_max(int pos) {
        for (size_t i = pos; i < starts_.size(); ++i) {
            if (i < max_end_.size()) {
                max_end_[i] = std::max(max_end_[i], starts_[i].second);
            } else {
                max_end_.push_back(starts_[i].second);
            }
        }
    }

    void rebuild_max_from(int pos) {
        max_end_.resize(starts_.size());
        for (size_t i = static_cast<size_t>(pos); i < starts_.size(); ++i) {
            max_end_[i] = starts_[i].second;
            for (size_t j = i + 1; j < starts_.size(); ++j)
                max_end_[i] = std::max(max_end_[i], starts_[j].second);
        }
    }
};

int main() {
    // Empty tree.
    IntervalTree t;
    assert(t.empty());
    assert(t.query(0).empty());

    // Basic inserts.
    t.insert({1, 5});
    t.insert({3, 8});
    t.insert({6, 10});
    t.insert({12, 15});
    assert(!t.empty());

    // Query point inside multiple intervals.
    {
        auto r = t.query(4);
        assert(r.size() == 2);
    }
    // Query point inside one interval.
    {
        auto r = t.query(7);
        assert(r.size() == 2);
    }
    // Query point outside all intervals.
    {
        auto r = t.query(11);
        assert(r.empty());
    }
    // Touching endpoint: point == right end of [1,5].
    {
        auto r = t.query(5);
        assert(r.size() >= 1);
    }
    // Touching endpoint: point == left end of [6,10].
    {
        auto r = t.query(6);
        assert(r.size() >= 1);
    }

    // Erase an interval.
    t.erase({3, 8});
    {
        auto r = t.query(4);
        assert(r.size() == 1);  // only [1,5]
    }
    // Erase nonexistent interval is a no-op.
    t.erase({100, 200});

    // Erase until empty.
    t.erase({1, 5});
    t.erase({6, 10});
    t.erase({12, 15});
    assert(t.empty());
    assert(t.query(3).empty());

    // Touching endpoints: [0,0] and [0,0].
    t.insert({0, 0});
    t.insert({0, 0});
    {
        auto r = t.query(0);
        assert(r.size() == 2);
    }

    return 0;
}
