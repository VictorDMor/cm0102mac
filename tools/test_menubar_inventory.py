"""Check the career menu, its session array and Carbon control boundaries."""
import unittest

import game_inventory as gi
import menubar_audit as audit
from adapter_inventory_checks import ProductionChecks
from adaptive_gui_audit import ADAPTIVE_GUI_INSTRUCTIONS
from engine_initialization_audit import CONTRACTS
from holiday_return_audit import HOLIDAY_RETURN_HOOKS
from profiling_boundaries import BOUNDARY_EVENTS
from restart_game_audit import RESTART_CALLS


# TOC slot, transition vector, entry.
CALLBACKS = (
    (-0x5164, 0x108b8ce4, 0x102aace0),
    (-0x63ec, 0x108b8cec, 0x102aad10),
    (-0x63e8, 0x108b8cf4, 0x102aad50),
    (-0x5160, 0x108b8cfc, 0x102aa850),
    (-0x515c, 0x108b8d04, 0x102aa490),
    (-0x5154, 0x108b8d0c, 0x102aac10),
)


class Menubar(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "menubar"
    verify = staticmethod(audit.require_menubar_index)
    instruction_count = 10017
    gaps = 23, 4
    call_counts = 364, 15, 715
    incoming_digest = "3c7243f4b8234fb3cee8c904c01bcd9559fbb369ffd2ffe1fd3d76103eba41b4"
    outgoing_digest = "dd25eab93d8ba2e84d11a55bfb91b182ade2181bc3e3eb28ccb1e926dbe138c1"
    root_types = {pc: {"pointer"} for _, _, pc in CALLBACKS}

    def test_source_bounds(self):
        self.assertEqual(gi.source_pools(self.export)[-0x5150], ["MENUBAR.CPP"])
        owners = {self.owners[pc] for pc in self.loads(-0x5150) if pc in self.owners}
        self.assertEqual(owners, {0x102a1070, 0x102a50e0, 0x102a54b0, 0x102a91c0, 0x102a9420,
                                  0x102a97b0, 0x102aa490, 0x102aa850})
        self.assertEqual(audit.MODULES, {"MENUBAR": (0x102a1070, 0x102aadb0)})
        self.assertEqual(self.export.assembly[0x102a1060], "blr")
        self.assertEqual(self.export.assembly[0x102aadb0], "mfspr r0,LR")
        self.assertFalse(self.tables)

    def test_array_and_descriptors(self):
        word = self.export.word
        self.assertEqual(CONTRACTS[7][:3], (audit.INITIALIZER, 0x102aacd4, 17))
        self.assertNotIn(audit.INITIALIZER, self.addresses)
        self.assertEqual(word(gi.TOC - 0x5158), 0x109806f0)
        self.assertEqual(word(gi.TOC - 0x5168), word(gi.TOC - 0x5158) + 16 * 252)
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        refs = self.data_references()
        for slot, vector, target in CALLBACKS:
            self.assertEqual(word(gi.TOC + slot), vector)
            self.assertEqual(refs.pop(vector), target)
            self.assertEqual(word(vector + 4), gi.TOC)
        # This value falls in the byte interval but is not a code address.
        self.assertEqual(refs, {0x108ebdbc: 0x102a55ae})
        self.assertNotIn(0x102a55ae, self.export.flow)

    def test_host_boundaries(self):
        controls = {pc: op for pc, op in ADAPTIVE_GUI_INSTRUCTIONS.items() if pc in self.addresses}
        self.assertEqual(len(controls), 21)
        self.assertEqual({pc for pc in BOUNDARY_EVENTS if pc in self.addresses}, {0x102a6dbc, 0x102a6eb4})
        self.assertEqual({pc for pc in HOLIDAY_RETURN_HOOKS if pc in self.addresses}, {0x102a6048, 0x102a63c8})
        self.assertEqual(set(RESTART_CALLS), {0x102a67b0, 0x102a6a74})
        controls.update(RESTART_CALLS)
        for hooks in (BOUNDARY_EVENTS, HOLIDAY_RETURN_HOOKS):
            controls.update({pc: hook[0] for pc, hook in hooks.items() if pc in self.addresses})
        controls.update({
            0x102a1258: "stw r0,0x44(r1)", 0x102a3dec: "or r3,r27,r27", 0x102a54b0: "mfspr r0,LR",
            0x102a5584: "beq 0x102a5784", 0x102a55b4: "bne 0x102a5784", 0x102a5668: "blt 0x102a5784",
            0x102a5688: "addi r3,r1,0x133c", 0x102a5690: "bl 0x1034ba30", 0x102a9e74: "lwz r3,0x4(r3)",
        })
        for pc, assembly in controls.items():
            self.assertEqual(self.export.assembly[pc], assembly, hex(pc))


if __name__ == "__main__":
    unittest.main()
