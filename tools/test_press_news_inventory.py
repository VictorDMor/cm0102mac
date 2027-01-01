"""Validate each news producer against its NEWS message delegate."""
from pathlib import Path
import re
import unittest

import game_inventory as gi
import press_news_audit as audit
from adapter_inventory_checks import ProductionChecks


class PressNews(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "press_news"
    verify = staticmethod(audit.require_press_news_index)
    instruction_count = 4834
    gaps = 47, 3
    unreachable_branches = {0x100eae40: 0x100eae90, 0x100eabd0: 0x100eac54}
    call_counts = 44, 2, 575
    incoming_digest = "63493ecbb484855785a16bdb5b70d172706140ac187f53081a0bd0bce661dc6c"
    outgoing_digest = "28887897563d7d7e96e71f1b102c9100bbcdfc9f265cad1c60dea17b117ee27b"

    def test_unidentified_source(self):
        # Naming a neighbour in the audit header can extend its range.
        start, end = audit.RANGES[0]
        self.assertFalse(any(lo < end and hi > start for lo, hi, _ in gi.audited_modules()))

    def test_senders_and_delegates(self):
        self.assertFalse(self.tables)
        self.assertFalse(self.vectors & self.addresses)
        self.assertFalse(self.data_references())
        pool = -0x55fc
        self.assertEqual(self.export.word(gi.TOC + pool), 0x1079fd0c)
        delegates = Path(__file__).resolve().parents[1] / "native/news_message_delegates.inc"
        pattern = r"\{\d+,(\d+),(0x[\da-f]+),(0x[\da-f]+),Owner::free_function,Order::free_message\}"
        handlers = {}
        for code, entry, back in re.findall(pattern, delegates.read_text()):
            pc = int(entry, 16)
            if pc in self.addresses:
                self.assertNotIn(pc, handlers)
                self.assertEqual(self.export.target[int(back, 16) - 4], pc)
                handlers[pc] = int(code)
        self.assertEqual(len(handlers), 14)
        self.assertEqual({self.owners[pc] for pc in self.loads(pool) if pc in self.addresses}, set(handlers))
        pairs = [entry for entry in audit.ENTRIES if entry != 0x100e94a0]
        self.assertEqual(pairs[1::2], sorted(handlers))
        for producer, delegate in zip(pairs[::2], pairs[1::2]):
            codes = {self.export.word(pc) & 0xffff for pc in self.bodies[producer][0]
                     if self.export.word(pc) >> 16 == 0x3880}
            self.assertEqual(codes.intersection(handlers.values()), {handlers[delegate]})


if __name__ == "__main__":
    unittest.main()
