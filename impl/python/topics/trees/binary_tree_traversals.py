"""Binary tree traversals: the four standard orders in which to visit every node of a tree."""

from collections import deque

from algoviz import TracedNode, Tracer


class BinaryTreeTraversals:
    def __init__(self, t: Tracer, values: list[int | None]) -> None:
        """Build the tree from its level order, with None wherever a child is missing."""
        self.t = t
        self.nodes = t.nodes("tree", layout="tree")
        self.order = t.list("order")
        self.root: TracedNode | None = None
        if not values or values[0] is None:
            return
        self.root = self.nodes.create(values[0])
        self.nodes.pointer("root", self.root)
        parents = deque([self.root])  # nodes whose children have not been read yet
        i = 1
        while i < len(values) and parents:
            parent = parents.popleft()
            if values[i] is not None:
                child = self.nodes.create(values[i])
                parent.left = child
                parents.append(child)
            i += 1
            if i < len(values) and values[i] is not None:
                child = self.nodes.create(values[i])
                parent.right = child
                parents.append(child)
            i += 1

    def visit(self, node: TracedNode) -> None:
        """Write the node's value to the output."""
        value = node.value
        self.order.append(value)
        node.mark("visited")

    def preorder(self, node: TracedNode | None) -> None:
        """The node first, then everything to its left, then everything to its right."""
        if node is None:
            return
        self.t.enter("preorder", node=node.peek())
        node.mark("active")
        self.visit(node)
        self.preorder(node.left)
        self.preorder(node.right)
        self.t.exit()

    def inorder(self, node: TracedNode | None) -> None:
        """Everything to the left, then the node, then everything to its right."""
        if node is None:
            return
        self.t.enter("inorder", node=node.peek())
        node.mark("active")
        self.inorder(node.left)
        self.visit(node)
        self.inorder(node.right)
        self.t.exit()

    def postorder(self, node: TracedNode | None) -> None:
        """Everything to the left, then everything to the right, and the node last."""
        if node is None:
            return
        self.t.enter("postorder", node=node.peek())
        node.mark("active")
        self.postorder(node.left)
        self.postorder(node.right)
        self.visit(node)
        self.t.exit()

    def levelorder(self) -> None:
        """Level by level from the top, each level from left to right."""
        if self.root is None:
            return
        queue = self.t.queue("queue")  # shows the values of the waiting nodes
        waiting = deque([self.root])  # the waiting nodes themselves, in the same order
        queue.push(self.root.peek())
        self.root.mark("frontier")
        while waiting:
            node = waiting.popleft()
            queue.pop()
            self.visit(node)
            for child in (node.left, node.right):
                if child is not None:
                    waiting.append(child)
                    queue.push(child.peek())
                    child.mark("frontier")

    def traverse(self, name: str) -> list[int]:
        """Run one traversal by name and return the values in the order they were visited."""
        if name == "preorder":
            self.t.note("Pre-order: visit the node, then its left subtree, then its right subtree")
            self.preorder(self.root)
        elif name == "inorder":
            self.t.note("In-order: visit the left subtree, then the node, then its right subtree")
            self.inorder(self.root)
        elif name == "postorder":
            self.t.note("Post-order: visit the left subtree, then the right subtree, then the node")
            self.postorder(self.root)
        elif name == "levelorder":
            self.t.note("Level order: visit the nodes in the order they join the queue")
            self.levelorder()
        return self.order.to_list()


def run(input: dict, t: Tracer) -> None:
    tree = BinaryTreeTraversals(t, input["tree"])
    tree.traverse(input["traversal"])
