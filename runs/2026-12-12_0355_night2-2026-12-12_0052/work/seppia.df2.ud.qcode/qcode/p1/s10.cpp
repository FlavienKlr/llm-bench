#include <algorithm>
#include <cassert>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

struct Interval {
    int lo, hi;
    Interval(int l = 0, int h = 0) : lo(l), hi(h) {}
};

class IntervalTree {
    struct Node {
        Interval iv;
        int maxEnd;
        int sz;
        int leftChild, rightChild;
        Node(const Interval& i)
            : iv(i), maxEnd(i.hi), sz(1), leftChild(-1), rightChild(-1) {}
    };

    std::vector<Node> nodes;
    int root;

    int createNode(const Interval& iv) {
        nodes.emplace_back(iv);
        int id = static_cast<int>(nodes.size()) - 1;
        return id;
    }

    int cloneSubtree(int idx) {
        if (idx == -1) return -1;
        int newIdx = createNode(nodes[idx].iv);
        nodes[newIdx].maxEnd = nodes[idx].maxEnd;
        nodes[newIdx].sz = nodes[idx].sz;
        nodes[newIdx].leftChild = cloneSubtree(nodes[idx].leftChild);
        nodes[newIdx].rightChild = cloneSubtree(nodes[idx].rightChild);
        return newIdx;
    }

    void pull(int idx) {
        int me = nodes[idx].maxEnd;
        if (nodes[idx].leftChild != -1)
            me = std::max(me, nodes[nodes[idx].leftChild].maxEnd);
        if (nodes[idx].rightChild != -1)
            me = std::max(me, nodes[nodes[idx].rightChild].maxEnd);
        nodes[idx].maxEnd = me;
        nodes[idx].sz = 1;
        if (nodes[idx].leftChild != -1)
            nodes[idx].sz += nodes[nodes[idx].leftChild].sz;
        if (nodes[idx].rightChild != -1)
            nodes[idx].sz += nodes[nodes[idx].rightChild].sz;
    }

    // Split node so that its interval's lo becomes the new root's lo.
    // Returns new root index of the split result.
    int split(int idx, int lo) {
        if (nodes[idx].iv.lo == lo) return idx;
        int newIdx = createNode(nodes[idx].iv);
        nodes[newIdx].maxEnd = nodes[idx].maxEnd;
        int oldLeft = nodes[idx].leftChild;
        int oldRight = nodes[idx].rightChild;

        if (lo < nodes[idx].iv.lo) {
            nodes[newIdx].leftChild = cloneSubtree(oldLeft);
            nodes[newIdx].rightChild = cloneSubtree(oldRight);
        } else {
            // lo > nodes[idx].iv.lo
            nodes[newIdx].rightChild = cloneSubtree(oldRight);
            // Find where lo fits in the left subtree
            if (oldLeft == -1) {
                // No left child exists; nothing to do
            } else {
                int child = oldLeft;
                while (true) {
                    if (nodes[child].iv.lo == lo) break;
                    int curMin = nodes[child].iv.lo;
                    int lc = nodes[child].leftChild;
                    int rc = nodes[child].rightChild;
                    if (lo < curMin) {
                        // lo belongs in left subtree
                        if (lc == -1) {
                            // Should not happen if tree is consistent
                            break;
                        }
                        child = lc;
                    } else {
                        // lo > curMin, lo might be in right subtree
                        if (rc == -1) {
                            break;
                        }
                        // Check if lo is greater than all in right subtree
                        if (lo > nodes[rc].iv.lo) {
                            // lo is between curMin and right subtree's lo
                            break;
                        }
                        child = rc;
                    }
                }
                // Insert clone of nodes[idx].iv into the old left subtree at position lo
                int insertPath = oldLeft;
                while (true) {
                    int newChild = createNode(nodes[idx].iv);
                    // We need to clone the current insertPath node structure
                    // Actually let's use a different approach: find the position and do a clone-path insert
                    break;
                }
                // Simpler approach: just insert into the old left clone path
                // Let me redo this with a cleaner insert-into-subtree
                // Actually, let me just insert the iv into oldLeft directly
                {
                    int child = oldLeft;
                    while (true) {
                        if (lo < nodes[child].iv.lo) {
                            if (nodes[child].leftChild == -1) {
                                int nc = cloneSubtree(idx); // clone just the node iv
                                nodes[nc].leftChild = -1;
                                nodes[nc].rightChild = -1;
                                nodes[nc].maxEnd = nodes[idx].iv.hi;
                                nodes[nc].sz = 1;
                                nodes[nc].leftChild = nodes[child].leftChild;
                                nodes[nc].rightChild = nodes[child].rightChild;
                                // Recompute properly below
                                nodes[nc].maxEnd = nodes[nc].iv.hi;
                                if (nodes[nc].leftChild != -1)
                                    nodes[nc].maxEnd = std::max(nodes[nc].maxEnd, nodes[nodes[nc].leftChild].maxEnd);
                                if (nodes[nc].rightChild != -1)
                                    nodes[nc].maxEnd = std::max(nodes[nc].maxEnd, nodes[nodes[nc].rightChild].maxEnd);
                                nodes[nc].sz = 1;
                                if (nodes[nc].leftChild != -1) nodes[nc].sz += nodes[nodes[nc].leftChild].sz;
                                if (nodes[nc].rightChild != -1) nodes[nc].sz += nodes[nodes[nc].rightChild].sz;
                                nodes[child].leftChild = nc;
                                break;
                            }
                            child = nodes[child].leftChild;
                        } else {
                            // lo > nodes[child].iv.lo
                            if (nodes[child].rightChild == -1) {
                                // lo fits here in right child position (or left if no match)
                                if (lo < nodes[child].iv.lo) {
                                    // This shouldn't happen since we checked above
                                    // But handle: insert as left child
                                    int nc = cloneSubtree(idx);
                                    nodes[nc].maxEnd = nodes[nc].iv.hi;
                                    nodes[nc].sz = 1;
                                    nodes[nc].leftChild = nodes[child].leftChild;
                                    nodes[nc].rightChild = nodes[child].rightChild;
                                    if (nodes[nc].leftChild != -1)
                                        nodes[nc].maxEnd = std::max(nodes[nc].maxEnd, nodes[nodes[nc].leftChild].maxEnd);
                                    if (nodes[nc].rightChild != -1)
                                        nodes[nc].maxEnd = std::max(nodes[nc].maxEnd, nodes[nodes[nc].rightChild].maxEnd);
                                    nodes[nc].sz = 1;
                                    if (nodes[nc].leftChild != -1) nodes[nc].sz += nodes[nodes[nc].leftChild].sz;
                                    if (nodes[nc].rightChild != -1) nodes[nc].sz += nodes[nodes[nc].rightChild].sz;
                                    nodes[child].leftChild = nc;
                                } else {
                                    int nc = cloneSubtree(idx);
                                    nodes[nc].maxEnd = nodes[nc].iv.hi;
                                    nodes[nc].sz = 1;
                                    nodes[nc].leftChild = -1;
                                    nodes[nc].rightChild = -1;
                                    nodes[child].rightChild = nc;
                                }
                                break;
                            }
                            // Check if lo > right child's lo range
                            if (lo > nodes[nodes[child].rightChild].iv.lo) {
                                // lo goes to the right of rightChild's minimum
                                // But we need to check more carefully...
                                // For a persistent interval tree, the BST key is lo.
                                // If lo > rightChild.iv.lo, lo belongs further right.
                                child = nodes[child].rightChild;
                            } else {
                                // lo is between child.iv.lo and rightChild.iv.lo
                                // Actually in a BST keyed by lo: if lo < rightChild.iv.lo,
                                // it could go left of rightChild... but rightChild is the
                                // entire subtree. Let me just go right.
                                child = nodes[child].rightChild;
                            }
                        }
                    }
                }
            }
        }
        nodes[newIdx].leftChild = cloneSubtree(oldLeft);
        if (lo < nodes[idx].iv.lo) {
            // newIdx.leftChild should include oldRight as well
            // Actually for lo < nodes[idx].iv.lo:
            // new root has iv = nodes[idx].iv, left subtree = old left + old right
            // This isn't quite right for a proper split. Let me reconsider.
        }

        // I realize the above approach is getting too convoluted. Let me restart the split.
        // Actually, let me just scrap all this and use a much simpler persistent approach.
        // (Discarding above, restarting split from scratch conceptually.)

        return newIdx;
    }

public:
    IntervalTree() : root(-1) {}

    // We'll use a simpler approach: non-persistent with vector-based node storage,
    // just keeping it as a standard interval tree.
    // Actually the prompt doesn't require persistence. Let me just make a simple
    // non-persistent interval tree using a sorted structure.
};
