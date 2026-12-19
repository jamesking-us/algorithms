// Binary tree traversals: the four standard orders in which to visit every node of a tree.
import type { TracedList, TracedNode, TracedNodes, Tracer } from '#algoviz';

class BinaryTreeTraversals {
  private readonly t: Tracer;
  private readonly nodes: TracedNodes;
  private readonly order: TracedList<number>;
  private root: TracedNode | null = null;

  /** Build the tree from its level order, with null wherever a child is missing. */
  constructor(t: Tracer, values: readonly (number | null)[]) {
    this.t = t;
    this.nodes = t.nodes('tree', 'tree');
    this.order = t.list('order');
    if (values.length === 0 || values[0] === null) {
      return;
    }
    this.root = this.nodes.create(values[0]);
    this.nodes.pointer('root', this.root);
    const parents: TracedNode[] = [this.root]; // nodes whose children have not been read yet
    let i = 1;
    while (i < values.length && parents.length > 0) {
      const parent = parents.shift()!;
      const leftValue = values[i];
      if (leftValue !== null) {
        const child = this.nodes.create(leftValue);
        parent.left = child;
        parents.push(child);
      }
      i += 1;
      const rightValue = i < values.length ? values[i] : null;
      if (rightValue !== null) {
        const child = this.nodes.create(rightValue);
        parent.right = child;
        parents.push(child);
      }
      i += 1;
    }
  }

  /** Write the node's value to the output. */
  visit(node: TracedNode): void {
    const value = node.value;
    this.order.append(value);
    node.mark('visited');
  }

  /** The node first, then everything to its left, then everything to its right. */
  preorder(node: TracedNode | null): void {
    if (node === null) {
      return;
    }
    this.t.enter('preorder', { node: node.peek() });
    node.mark('active');
    this.visit(node);
    this.preorder(node.left);
    this.preorder(node.right);
    this.t.exit();
  }

  /** Everything to the left, then the node, then everything to its right. */
  inorder(node: TracedNode | null): void {
    if (node === null) {
      return;
    }
    this.t.enter('inorder', { node: node.peek() });
    node.mark('active');
    this.inorder(node.left);
    this.visit(node);
    this.inorder(node.right);
    this.t.exit();
  }

  /** Everything to the left, then everything to the right, and the node last. */
  postorder(node: TracedNode | null): void {
    if (node === null) {
      return;
    }
    this.t.enter('postorder', { node: node.peek() });
    node.mark('active');
    this.postorder(node.left);
    this.postorder(node.right);
    this.visit(node);
    this.t.exit();
  }

  /** Level by level from the top, each level from left to right. */
  levelorder(): void {
    if (this.root === null) {
      return;
    }
    const queue = this.t.queue('queue'); // shows the values of the waiting nodes
    const waiting: TracedNode[] = [this.root]; // the waiting nodes themselves, in the same order
    queue.push(this.root.peek());
    this.root.mark('frontier');
    while (waiting.length > 0) {
      const node = waiting.shift()!;
      queue.pop();
      this.visit(node);
      for (const child of [node.left, node.right]) {
        if (child !== null) {
          waiting.push(child);
          queue.push(child.peek());
          child.mark('frontier');
        }
      }
    }
  }

  /** Run one traversal by name and return the values in the order they were visited. */
  traverse(name: string): number[] {
    if (name === 'preorder') {
      this.t.note('Pre-order: visit the node, then its left subtree, then its right subtree');
      this.preorder(this.root);
    } else if (name === 'inorder') {
      this.t.note('In-order: visit the left subtree, then the node, then its right subtree');
      this.inorder(this.root);
    } else if (name === 'postorder') {
      this.t.note('Post-order: visit the left subtree, then the right subtree, then the node');
      this.postorder(this.root);
    } else if (name === 'levelorder') {
      this.t.note('Level order: visit the nodes in the order they join the queue');
      this.levelorder();
    }
    return this.order.toArray();
  }
}

export function run(input: { tree: (number | null)[]; traversal: string }, t: Tracer): void {
  const tree = new BinaryTreeTraversals(t, input.tree);
  tree.traverse(input.traversal);
}
