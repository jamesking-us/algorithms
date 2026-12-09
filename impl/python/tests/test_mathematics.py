"""Mathematical topics checked against independent reference computations."""

from collections import Counter
from itertools import permutations

from hypothesis import given
from hypothesis import strategies as st

from algoviz import Prng, Tracer
from fuzzing.mathematics import number_table
from topics.mathematics import fisher_yates_shuffle as fisher_yates
from topics.mathematics import sieve_of_eratosthenes as sieve


def is_prime_by_trial_division(m: int) -> bool:
    return m >= 2 and all(m % d != 0 for d in range(2, m))


@given(n=st.integers(1, 400), cols=st.integers(1, 12))
def test_sieve_against_trial_division(n, cols):
    t = Tracer.none()
    primes = sieve.sieve_of_eratosthenes(t.grid("numbers", number_table(n, cols)), t, n)
    assert primes == [m for m in range(1, n + 1) if is_prime_by_trial_division(m)]


def reference_shuffle(values: list[int], seed: int) -> list[int]:
    """Deal into a second list instead of swapping: draw a random value from the hand for each place,
    last place first, and close the gap it leaves with the hand's last value."""
    prng = Prng(seed)
    hand = list(values)
    dealt = list(values)
    for place in range(len(values) - 1, 0, -1):
        drawn = prng.next_int(len(hand))
        dealt[place] = hand[drawn]
        hand[drawn] = hand[-1]
        hand.pop()
    if hand:
        dealt[0] = hand[0]
    return dealt


@given(values=st.lists(st.integers(-1000, 1000), max_size=40), seed=st.integers(0, 2**63 - 1))
def test_shuffle_is_the_specified_permutation(values, seed):
    t = Tracer.none()
    a = t.array("a", values)
    fisher_yates.fisher_yates_shuffle(a, Prng(seed))
    assert sorted(a.to_list()) == sorted(values)  # nothing lost, nothing duplicated
    assert a.to_list() == reference_shuffle(values, seed)
    library = list(values)
    Prng(seed).shuffle(library)
    assert a.to_list() == library


def test_shuffle_makes_every_ordering_about_equally_often():
    """Over many seeds each of the 24 orderings of four values should turn up about 1/24 of the time."""
    runs = 24_000
    seen: Counter = Counter()
    for seed in range(runs):
        t = Tracer.none()
        a = t.array("a", [1, 2, 3, 4])
        fisher_yates.fisher_yates_shuffle(a, Prng(seed))
        seen[tuple(a.to_list())] += 1
    assert set(seen) == set(permutations([1, 2, 3, 4]))
    expected = runs / 24
    assert all(abs(count - expected) < 0.15 * expected for count in seen.values())
