"""Linear structures checked against Python's own list."""

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Tracer
from topics.linear.singly_linked_list import SinglyLinkedList

values = st.integers(0, 6)
operations = st.lists(
    st.one_of(
        st.tuples(st.sampled_from(["push_front", "push_back", "find", "remove"]), values),
        st.tuples(st.just("insert_after"), values, values),
        st.tuples(st.just("reverse")),
    ),
    max_size=30,
)


@given(operations)
def test_singly_linked_list_matches_a_python_list(operations):
    items = SinglyLinkedList(Tracer.none())
    model: list[int] = []
    for name, *args in operations:
        if name == "push_front":
            items.push_front(args[0])
            model.insert(0, args[0])
        elif name == "push_back":
            items.push_back(args[0])
            model.append(args[0])
        elif name == "find":
            node = items.find(args[0])
            assert (node is not None) == (args[0] in model)
            assert node is None or node.peek() == args[0]
        elif name == "insert_after":
            inserted = items.insert_after(args[0], args[1])
            assert inserted == (args[0] in model)
            if inserted:
                model.insert(model.index(args[0]) + 1, args[1])
        elif name == "remove":
            removed = items.remove(args[0])
            assert removed == (args[0] in model)
            if removed:
                model.remove(args[0])
        else:
            items.reverse()
            model.reverse()
        assert items.to_list() == model
        assert (items.head.peek(), items.tail.peek()) == (model[0], model[-1]) if model else items.head is items.tail is None
        assert items.tail is None or items.tail.next is None
