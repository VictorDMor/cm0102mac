"""SQUAD_MANAGER.CPP stores shirt numbers and eligibility for competitions.

Seven sites load the source pool. The other nine routines share the
same club, contract and competition records between the previous unit's
return at 0x104aca40 and the STADIUM constructor at 0x104aef90.
"""
from adapter_contract import inspect_index, require_index

MODULE = (0x104aca50, 0x104aef90)
ROUTINES = (
    (0x104aca50, 0x104acb98, 82, "90d3b1c15c4ba75b"),
    (0x104acba0, 0x104accf0, 84, "94a11973547ffaab"),
    (0x104accf0, 0x104ace34, 81, "c07607f8498796b0"),
    (0x104ace40, 0x104acedc, 38, "f78ab6c3410d3986"),
    (0x104acee0, 0x104ad120, 142, "da797e4402685191"),
    (0x104ad120, 0x104ad834, 449, "52ee19b4590fb168"),
    (0x104ad840, 0x104add10, 305, "ded69db8e9f5c6fb"),
    (0x104add10, 0x104ade3c, 75, "11d59c25a659ef25"),
    (0x104ade40, 0x104adf9c, 87, "f75ba651f31a351a"),
    (0x104adfa0, 0x104ae158, 108, "0eb47a923f4e84eb"),
    (0x104ae160, 0x104ae568, 257, "c2848224a222c1e8"),
    (0x104ae570, 0x104ae680, 68, "5aa724e012cdf264"),
    (0x104ae680, 0x104ae6ec, 27, "e6eeb1c3e76fbd56"),
    (0x104ae6f0, 0x104ae7f8, 66, "04d86b36017d922f"),
    (0x104ae800, 0x104ae9a0, 103, "00b986567cb4597d"),
    (0x104ae9a0, 0x104aef84, 377, "1ff320ef942a1eee"),
)
ENTRIES = tuple(row[0] for row in ROUTINES)
FRAGMENTS = {
    (0x104acee0, 0x104ac): (71, "1ab0c155fcfa1284"),
    (0x104acee0, 0x104ad): (71, "a344c647c5ebb01d"),
    (0x104adfa0, 0x104ad): (24, "f10ce0c31b20f4c9"),
    (0x104adfa0, 0x104ae): (84, "530d5db4dac375f7"),
}


def require_squad_manager_index(db):
    require_index(db, "squad manager", MODULE, ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_squad_manager_index, ROUTINES)
