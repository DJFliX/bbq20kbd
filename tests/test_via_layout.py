#!/usr/bin/env python3
# Copyright 2026 bbq20kbd contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Check the toolbelt row geometry in keyboard.json and the VIA definition.

The Q20 belt row is Call, Menu, trackpad, Back, End. Each key is two
letter-key widths wide, so the five keys tile the 10u typing block:
QW | ER | TY | UI | OP.
"""

import json
from pathlib import Path

KB = Path(__file__).resolve().parents[1] / "qmk" / "keyboards" / "handwired" / "bbq20kbd"

EXPECTED_TOP = [
    ("2,0", 0.0, 2.0),  # Call, above Q/W
    ("4,0", 2.0, 2.0),  # Menu, above E/R
    ("0,0", 4.0, 2.0),  # trackpad click, above T/Y
    ("5,0", 6.0, 2.0),  # Back, above U/I
    ("6,0", 8.0, 2.0),  # End, above O/P
]


def row_geometry(row):
    """Flatten one KLE row into (matrix_id, x, width) tuples."""
    x = 0.0
    w = 1.0
    keys = []
    for item in row:
        if isinstance(item, dict):
            x += item.get("x", 0)
            w = item.get("w", w)
        else:
            keys.append((item, x, w))
            x += w
            w = 1.0  # KLE width applies to one key only
    return keys


def main():
    kle = json.loads((KB / "via-definitions" / "bbq20kbd_kle.json").read_text())
    via = json.loads((KB / "via-definitions" / "bbq20kbd_via.json").read_text())
    kbd = json.loads((KB / "keyboard.json").read_text())

    kle_top = row_geometry(kle[1])
    via_top = row_geometry(via["layouts"]["keymap"][0])

    assert kle_top == EXPECTED_TOP, f"KLE top row: {kle_top}"
    assert via_top == EXPECTED_TOP, f"VIA top row: {via_top}"

    layout = kbd["layouts"]["LAYOUT"]["layout"]
    assert [k["matrix"] for k in layout[:5]] == [[0, 0], [2, 0], [4, 0], [5, 0], [6, 0]], (
        "keyboard.json layout order changed; update the LAYOUT() calls in keymaps"
    )
    kb_top = {tuple(k["matrix"]): (k["x"], k.get("w", 1)) for k in layout if k["y"] == 0}
    expected_map = {tuple(int(v) for v in matrix.split(",")): (x, w) for matrix, x, w in EXPECTED_TOP}
    assert kb_top == expected_map, f"keyboard.json top row: {kb_top}"

    kb_ids = [tuple(k["matrix"]) for k in layout]
    kle_ids = [
        tuple(int(v) for v in key[0].split(","))
        for row in kle[1:]
        for key in row_geometry(row)
    ]
    via_ids = [
        tuple(int(v) for v in key[0].split(","))
        for row in via["layouts"]["keymap"]
        for key in row_geometry(row)
    ]

    assert len(kb_ids) == len(set(kb_ids)) == 40, "keyboard.json matrix cells are not unique"
    assert len(kle_ids) == len(set(kle_ids)) == 40, "KLE matrix cells are not unique"
    assert len(via_ids) == len(set(via_ids)) == 40, "VIA matrix cells are not unique"
    assert set(kle_ids) == set(kb_ids), "KLE matrix cells differ from keyboard.json"
    assert set(via_ids) == set(kb_ids), "VIA matrix cells differ from keyboard.json"

    assert kb_ids[5:] == kle_ids[5:], "KLE row order differs from keyboard.json below the toolbelt"
    assert kb_ids[5:] == via_ids[5:], "VIA row order differs from keyboard.json below the toolbelt"

    print("PASS test_via_layout")


if __name__ == "__main__":
    main()
