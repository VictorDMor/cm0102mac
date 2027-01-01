"""Press and club notices between the discipline and file screen routines."""
from adapter_contract import inspect_index, require_index

# No source filename. Fourteen free message delegates read the same
# string pool. Each has a matching producer. The intervening draw also
# uses the constants next to that pool.
RANGES = ((0x100e92d0, 0x100edf20),)
ROUTINES = (
    (0x100e92d0, 0x100e9498, 114, "2fd17a549ef0aa90"),
    (0x100e94a0, 0x100e9a18, 350, "2c4c01bd81f1e647"),
    (0x100e9a20, 0x100e9d10, 188, "96241302f8a1751b"),
    (0x100e9d10, 0x100ea158, 273, "607858961d59b4e2"),
    (0x100ea160, 0x100ea5f4, 293, "1f8158102425e153"),
    (0x100ea600, 0x100eaa90, 292, "84e461dd8fd03d09"),
    (0x100eaa90, 0x100eaf24, 291, "a28eee7e938f5ff1"),
    (0x100eaf30, 0x100eb058, 74, "a0df3536ee437221"),
    (0x100eb060, 0x100eb26c, 131, "7d40e828c1f7d95e"),
    (0x100eb270, 0x100eb3d0, 88, "572fbcb9f7cc6795"),
    (0x100eb3d0, 0x100eb5e0, 132, "1ca530e774ec60d8"),
    (0x100eb5e0, 0x100eb718, 78, "4b249a54167688eb"),
    (0x100eb720, 0x100eba5c, 207, "fcef2631744bc579"),
    (0x100eba60, 0x100ebec4, 281, "b42329cde309ccae"),
    (0x100ebed0, 0x100ec2f4, 265, "fa8f1d291dafa813"),
    (0x100ec300, 0x100ec4a4, 105, "c4fff6c9111e06d5"),
    (0x100ec4b0, 0x100ec754, 169, "e29dceb9cdd62846"),
    (0x100ec760, 0x100ec944, 121, "e2798931d62083c8"),
    (0x100ec950, 0x100eccb0, 216, "4fb519ba6c6e543f"),
    (0x100eccb0, 0x100ecedc, 139, "cd0130a195f46376"),
    (0x100ecee0, 0x100ed214, 205, "0cb3ea72d3929c4f"),
    (0x100ed220, 0x100ed3e8, 114, "965d268e9ec4327d"),
    (0x100ed3f0, 0x100ed700, 196, "41c62d7af0679854"),
    (0x100ed700, 0x100ed878, 94, "a2478f5fa33930b2"),
    (0x100ed880, 0x100edaf0, 156, "6dca4609e405126a"),
    (0x100edaf0, 0x100edb48, 22, "87400afafd489ff4"),
    (0x100edb50, 0x100edc04, 45, "5d3066a0ffed65a9"),
    (0x100edc10, 0x100edce0, 52, "80364b1e6e35983a"),
    (0x100edce0, 0x100edf1c, 143, "e25e6923119f5bfe"),
)
FRAGMENTS = {
    (0x100e9d10, 0x100e9): (188, "f6f9fa531d5c5912"),
    (0x100e9d10, 0x100ea): (85, "5012c2d94a0bd87e"),
    (0x100eaf30, 0x100ea): (52, "be02c062cc9eba66"),
    (0x100eaf30, 0x100eb): (22, "5ea414c0db5ba587"),
    (0x100ebed0, 0x100eb): (76, "b6b0d212485b3534"),
    (0x100ebed0, 0x100ec): (189, "7e748b5dff8a8946"),
    (0x100ecee0, 0x100ec): (72, "19c5b50731a14ce9"),
    (0x100ecee0, 0x100ed): (133, "eb8a55edcfba3f42"),
}
ENTRIES = tuple(row[0] for row in ROUTINES)


def require_press_news_index(db):
    require_index(db, "press news", RANGES[0], ROUTINES, ENTRIES, FRAGMENTS)


if __name__ == "__main__":
    inspect_index(__doc__, require_press_news_index, ROUTINES)
