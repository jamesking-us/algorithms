"""Random inputs for cross-language fuzz testing: one generator per topic id.

`tools/algoviz.py fuzz` feeds the same generated inputs to every language and requires
identical traces. Generators live here, one file per module, so they stay out of the
teaching code. Every file in this package is imported automatically.
"""

import importlib
import pkgutil

GENERATORS = {}


def generator(*topic_ids: str):
    """Register a function `(prng) -> input dict` as the generator for these topics."""

    def register(function):
        for topic_id in topic_ids:
            GENERATORS[topic_id] = function
        return function

    return register


for _module in pkgutil.iter_modules(__path__):
    importlib.import_module(f"{__name__}.{_module.name}")
