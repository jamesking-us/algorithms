// Binary tree traversals: the four standard orders in which to visit every node of a tree.
#include <deque>
#include <string>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

class BinaryTreeTraversals {
 public:
  // Build the tree from its level order, with null wherever a child is missing.
  BinaryTreeTraversals(Tracer& t, const Json& values)
      : t_(t), nodes_(t.nodes("tree", "tree")), order_(t.list("order")) {
    int count = static_cast<int>(values.size());
    if (count == 0 || values[0].is_null()) {
      return;
    }
    root_ = nodes_.create(static_cast<int>(values[0].as_int()));
    nodes_.pointer("root", root_);
    std::deque<TracedNode*> parents{root_};  // nodes whose children have not been read yet
    int i = 1;
    while (i < count && !parents.empty()) {
      TracedNode* parent = parents.front();
      parents.pop_front();
      if (!values[i].is_null()) {
        TracedNode* child = nodes_.create(static_cast<int>(values[i].as_int()));
        parent->set_left(child);
        parents.push_back(child);
      }
      ++i;
      if (i < count && !values[i].is_null()) {
        TracedNode* child = nodes_.create(static_cast<int>(values[i].as_int()));
        parent->set_right(child);
        parents.push_back(child);
      }
      ++i;
    }
  }

  // Write the node's value to the output.
  void visit(TracedNode* node) {
    int value = node->value();
    order_.append(value);
    node->mark("visited");
  }

  // The node first, then everything to its left, then everything to its right.
  void preorder(TracedNode* node) {
    if (node == nullptr) {
      return;
    }
    t_.enter("preorder", {{"node", node->peek()}});
    node->mark("active");
    visit(node);
    preorder(node->left());
    preorder(node->right());
    t_.exit();
  }

  // Everything to the left, then the node, then everything to its right.
  void inorder(TracedNode* node) {
    if (node == nullptr) {
      return;
    }
    t_.enter("inorder", {{"node", node->peek()}});
    node->mark("active");
    inorder(node->left());
    visit(node);
    inorder(node->right());
    t_.exit();
  }

  // Everything to the left, then everything to the right, and the node last.
  void postorder(TracedNode* node) {
    if (node == nullptr) {
      return;
    }
    t_.enter("postorder", {{"node", node->peek()}});
    node->mark("active");
    postorder(node->left());
    postorder(node->right());
    visit(node);
    t_.exit();
  }

  // Level by level from the top, each level from left to right.
  void levelorder() {
    if (root_ == nullptr) {
      return;
    }
    TracedQueue queue = t_.queue("queue");  // shows the values of the waiting nodes
    std::deque<TracedNode*> waiting{root_};  // the waiting nodes themselves, in the same order
    queue.push(root_->peek());
    root_->mark("frontier");
    while (!waiting.empty()) {
      TracedNode* node = waiting.front();
      waiting.pop_front();
      queue.pop();
      visit(node);
      for (TracedNode* child : {node->left(), node->right()}) {
        if (child != nullptr) {
          waiting.push_back(child);
          queue.push(child->peek());
          child->mark("frontier");
        }
      }
    }
  }

  // Run one traversal by name and return the values in the order they were visited.
  std::vector<int> traverse(const std::string& name) {
    if (name == "preorder") {
      t_.note("Pre-order: visit the node, then its left subtree, then its right subtree");
      preorder(root_);
    } else if (name == "inorder") {
      t_.note("In-order: visit the left subtree, then the node, then its right subtree");
      inorder(root_);
    } else if (name == "postorder") {
      t_.note("Post-order: visit the left subtree, then the right subtree, then the node");
      postorder(root_);
    } else if (name == "levelorder") {
      t_.note("Level order: visit the nodes in the order they join the queue");
      levelorder();
    }
    return order_.to_vector();
  }

  TracedNode* root() const { return root_; }

 private:
  Tracer& t_;
  TracedNodes nodes_;
  TracedList order_;
  TracedNode* root_ = nullptr;
};

void run(const Json& input, Tracer& t) {
  BinaryTreeTraversals tree(t, input["tree"]);
  tree.traverse(input["traversal"].as_string());
}

ALGOVIZ_TOPIC("trees/binary-tree-traversals", run)

}  // namespace
