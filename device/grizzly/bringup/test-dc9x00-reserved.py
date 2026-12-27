#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""One immutable image. Check memory lifetime separately from presentation."""
from itertools import permutations, product


def covers(start, length, size):
    return 0 <= start < size and 0 < length <= size - start


def histories():
    # Physical pages stay exclusively reserved throughout. One final read
    # may be queued when the caller gives up. Translation is sampled on
    # issue, an accepted read still needs a powered path to its response.
    outcomes = {}
    for translation, power in product(("held", "fault", "alias"), (True, False)):
        seen = set()
        for order in permutations(("issue", "return", "timeout", "teardown")):
            pos = order.index
            if pos("issue") > pos("return") or pos("timeout") > pos("teardown"):
                continue
            after = pos("teardown") < pos("issue")
            if after and translation != "held":
                seen.add(translation)
            elif not power and pos("teardown") < pos("return"):
                seen.add("incomplete")
            else:
                seen.add("image")
        outcomes[translation, power] = seen
    assert outcomes["held", True] == {"image"}
    assert outcomes["held", False] == {"image", "incomplete"}
    for change in ("fault", "alias"):
        assert outcomes[change, True] == {"image", change}
        assert outcomes[change, False] == {"image", change, "incomplete"}


def handoff():
    # Old and new clients can coexist until the latch is known. A confirmed
    # new latch alone still permits an earlier accepted read to be in flight.
    seen = set()
    for order in permutations(("old_issue", "old_return", "latch", "drop_old")):
        pos = order.index
        if pos("old_issue") < pos("latch") < pos("drop_old") and pos("old_issue") < pos("old_return"):
            seen.add(pos("old_return") < pos("drop_old"))
    assert seen == {False, True}


def check():
    # Illustrative packed image only. No claim about D1 alignment or format.
    size = 5120 * 2856
    assert covers(0, size, size) and covers(size - 64, 64, size)
    for start, length in ((-1, 1), (0, 0), (size, 1), (size - 63, 64),
                          (2**64 - 1, 2), (0, size + 1)):
        assert not covers(start, length, size)
    histories()
    handoff()
    print("Reserved image: bounds, translation lifetime, power and handoff checked")


if __name__ == "__main__":
    check()
