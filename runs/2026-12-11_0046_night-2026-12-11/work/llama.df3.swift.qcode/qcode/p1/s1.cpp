#include <cassert>
#include <algorithm>

struct IntervalTree {
    struct Node {
        int low, high, maxHigh;
        Node *left, *right;
        Node(int l, int h) : low(l), high(h), maxHigh(h), left(nullptr), right(nullptr) {}
    };

    Node* root;

    IntervalTree() : root(nullptr) {}

    Node* insert(Node* node, int low, int high) {
        if (!node) return new Node(low, high);
        if (low <= node->low) {
            node->left = insert(node->left, low, high);
        } else {
            node->right = insert(node->right, low, high);
        }
        if (high > node->maxHigh) node->maxHigh = high;
        return node;
    }

    bool hasOverlap(Node* node, int pt) {
        if (!node) return false;
        if (node->low <= pt && pt <= node->high) return true;
        if (node->left && node->left->maxHigh >= pt) return hasOverlap(node->left, pt);
        return hasOverlap(node->right, pt);
    }

    Node* minNode(Node* node) {
        while (node && node->left) node = node->left;
        return node;
    }

    Node* erase(Node* node, int low, int high) {
        if (!node) return nullptr;
        if (low < node->low || (low == node->low && high < node->high)) {
            node->left = erase(node->left, low, high);
        } else if (low > node->low || (low == node->low && high > node->high)) {
            node->right = erase(node->right, low, high);
        } else {
            if (!node->left) {
                Node* r = node->right;
                delete node;
                return r;
            } else if (!node->right) {
                Node* l = node->left;
                delete node;
                return l;
            }
            Node* succ = minNode(node->right);
            node->low = succ->low;
            node->high = succ->high;
            node->right = erase(node->right, succ->low, succ->high);
        }
        if (!node) return nullptr;
        node->maxHigh = node->high;
        if (node->left && node->left->maxHigh > node->maxHigh) node->maxHigh = node->left->maxHigh;
        if (node->right && node->right->maxHigh > node->maxHigh) node->maxHigh = node->right->maxHigh;
        return node;
    }

    void insert(int low, int high) { root = insert(root, low, high); }
    bool overlaps(int pt) { return hasOverlap(root, pt); }
    void eraseInterval(int low, int high) { root = erase(root, low, high); }
};

int main() {
    // Empty tree
    IntervalTree t;
    assert(!t.overlaps(0));

    // Basic overlap
    t.insert(1, 5);
    assert(t.overlaps(1));
    assert(t.overlaps(3));
    assert(t.overlaps(5));  // endpoint
    assert(!t.overlaps(0));
    assert(!t.overlaps(6));

    // Touching endpoints (closed intervals)
    t.insert(7, 10);
    assert(t.overlaps(7));
    assert(t.overlaps(10));

    // Erase
    t.eraseInterval(7, 10);
    assert(!t.overlaps(7));
    assert(!t.overlaps(10));
    assert(t.overlaps(5));

    // Multiple intervals, point covered by second
    t.insert(3, 8);
    assert(t.overlaps(6));
    t.eraseInterval(3, 8);
    t.eraseInterval(1, 5);
    assert(!t.overlaps(4));

    return 0;
}
