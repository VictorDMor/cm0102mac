"""Pin session construction, both descriptors and the shared buffer boundary."""
import unittest

import game_inventory as gi
import network_audit as audit
from adapter_inventory_checks import ProductionChecks


class Network(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "network"
    verify = staticmethod(audit.require_network_index)
    instruction_count = 991
    gaps = 21, 4
    call_counts = 54, 0, 101
    incoming_digest = "18d264ec890d20cc94ff5578e018e615f509be9a78b494a4e639b2e533a80f81"
    outgoing_digest = "437760b8f95c2589a74f5bb616dffdecd3f78976ad4c4549b656e328ec8dd845"
    root_types = {0x1073a0c0: {"pointer"}, 0x1073aee0: {"call", "pointer"}}

    def test_address_filter_always_accepts(self):
        self.assertEqual(self.export.target[0x1073aa68], 0x10745af0)
        self.assertEqual(self.export.assembly[0x10745af0], "li r3,0x1")
        self.assertEqual(self.export.assembly[0x10745af4], "blr")

    def test_session_and_buffer(self):
        self.assertEqual(gi.source_pools(self.export)[-0x3e6c], ["NETWORK.CPP"])
        self.assertEqual(self.loads(-0x3e6c), {0x1073a128, 0x1073a2ac, 0x1073a4d0, 0x1073a7fc, 0x1073ae18})
        self.assertFalse(self.tables)
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        buffer = self.export.word(gi.TOC - 0x5c28)
        self.assertEqual(self.data_references(), {buffer: 0x1073aee0, buffer + 8: 0x1073a0c0})
        for descriptor in (buffer, buffer + 8):
            self.assertEqual(self.export.word(descriptor + 4), gi.TOC)
        self.assertEqual(self.export.assembly[0x10739f64], "blr")
        self.assertEqual(self.export.target[0x1073f498], audit.MODULE[0])
        self.assertIn(0x1073af50, self.starts)
        self.assertEqual(set(audit.Production.ENTRIES) | set(audit.Production.SHARED), set(audit.ENTRIES))


if __name__ == "__main__":
    unittest.main()
