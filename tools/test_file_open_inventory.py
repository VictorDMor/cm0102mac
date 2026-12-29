"""Pin both shared helpers, including every direct caller and the gap between them."""
import unittest

import file_open_audit as audit
from adapter_inventory_checks import ProductionChecks


class FileOpenInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "file_open"
    verify = staticmethod(audit.require_file_open_index)
    instruction_count = 81
    gaps = 2, 1
    call_counts = 146, 1, 6
    incoming_digest = "d06f1ee2fa1654f1a78df49c6e21256cb16fa4d9a77f8eca914b522601a958c8"
    outgoing_digest = "fcb211811fa12fd6c80d3178dfa4234ea31a2241e2368c9b693ca443091e41eb"

    def test_shared_boundaries(self):
        self.assertFalse(self.tables)
        self.assertFalse(self.data_references())
        self.assertFalse(self.vectors & self.addresses)
        for previous, following in ((0x10739dd0, 0x10739ef0), (0x1074c5cc, 0x1074c610)):
            self.assertEqual(self.export.assembly[previous], "blr")
            self.assertIn(following, self.starts)
        for pc in range(0x10739dd4, 0x10739de0, 4):
            self.assertEqual(self.export.word(pc), 0)
        self.assertEqual(self.loads(-0x5bbc), {0x10739de8, 0x107471d8, 0x1076f448, 0x1076fb70})
        self.assertEqual(self.export.target[0x10739e84], 0x1074c5d0)


if __name__ == "__main__":
    unittest.main()
