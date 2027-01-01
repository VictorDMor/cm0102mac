"""Pin the startup, New Game and manager control descriptors and their callers."""
import unittest

import setup_start_audit as audit
from adapter_inventory_checks import ProductionChecks


class StartScreen(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "setup_start"
    verify = staticmethod(audit.require_setup_start_index)
    instruction_count = 16911
    padding_after_returns = {0x1034178c}
    unreachable_branches = {0x103420a0: 0x10342870}
    gaps = 126, 47
    call_counts = 269, 161, 1641
    incoming_digest = "e6921abf5210bf29e23c0e392cfce2dd65708abef7b724979ec637af4f434dd0"
    outgoing_digest = "64a156ba214a86abe6a86e82ac687f7b48da5dfaf84d798df2fc557105e6eca5"
    root_types = dict.fromkeys((0x10334550, 0x10334940, 0x10335500, 0x103366f0, 0x103373a0, 0x10337620,
                                0x10337890, 0x103379f0, 0x10337ca0, 0x10337e20, 0x10338370, 0x10338750,
                                0x10338b40, 0x10339690, 0x10339b80, 0x1033a2d0, 0x1033a780, 0x1033b0a0,
                                0x1033b370, 0x1033bb70, 0x1033bdc0, 0x1033bfd0, 0x1033c330, 0x1033c5b0,
                                0x1033c970, 0x1033cc20, 0x1033fcf0, 0x103408d0, 0x10340db0, 0x10340f90,
                                0x10341120, 0x10341340, 0x103551f0, 0x10355450, 0x10355820, 0x103558e0,
                                0x10355c90), {"pointer"})

    def test_dispatch(self):
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        targets = [0x10343324 + i * 60 for i in range(11)]
        defaults = [0x103399cc] + [0x103399e4 + i * 28 for i in range(10)]
        self.assertEqual(self.tables, {0x103399c8: defaults, 0x10343320: targets})
        references = {0x108b90cc: 0x10341340, 0x108b90d4: 0x10341120,
                      0x108b90dc: 0x10340f90, 0x108b90e4: 0x10340db0,
                      0x108b90ec: 0x103408d0, 0x108b90f4: 0x1033fcf0,
                      0x108b9114: 0x1033cc20, 0x108b911c: 0x1033c970,
                      0x108b9124: 0x1033c5b0, 0x108b912c: 0x1033c330,
                      0x108b9134: 0x1033bfd0, 0x108b913c: 0x1033bdc0,
                      0x108b9144: 0x1033bb70, 0x108b914c: 0x1033b370,
                      0x108b9154: 0x10355c90, 0x108b915c: 0x1033b0a0,
                      0x108b9164: 0x1033a780, 0x108b916c: 0x1033a2d0,
                      0x108b9174: 0x10339b80, 0x108b917c: 0x10338750,
                      0x108b9184: 0x10338370, 0x108b918c: 0x10355450,
                      0x108b9194: 0x103551f0, 0x108b919c: 0x10337e20,
                      0x108b91a4: 0x10337ca0, 0x108b91ac: 0x103379f0,
                      0x108b91b4: 0x10337890, 0x108b91bc: 0x10337620,
                      0x108b91c4: 0x103373a0, 0x108b91cc: 0x103366f0,
                      0x108b91d4: 0x10335500, 0x108b91dc: 0x10355820,
                      0x108b91e4: 0x103558e0, 0x108b91ec: 0x10334940,
                      0x108b91f4: 0x10334550, 0x108b91fc: 0x10339690,
                      0x108b9204: 0x10338b40}
        references.update({0x108ced54 + 4 * i: pc for i, pc in enumerate(defaults)})
        references.update({0x108ced80 + 4 * i: pc for i, pc in enumerate(targets)})
        self.assertEqual(self.data_references(), references)
        self.assertEqual(self.export.target[0x10334e14], 0x10335330)
        self.assertEqual(self.export.target[0x10335420], 0x10343200)
        self.assertEqual(self.export.target[0x1005e898], 0x1033bd50)
        self.assertEqual(self.export.target[0x1033c220], 0x103414d0)
        self.assertEqual(self.export.target[0x10342c54], 0x103414d0)
        self.assertEqual(self.export.target[0x1034398c], 0x1034e8a0)
        self.assertEqual(self.export.target[0x103349b8], 0x103417b0)
        self.assertEqual(self.export.target[0x1033980c], 0x1033c2a0)
        self.assertEqual(self.export.target[0x1033981c], 0x1033c900)
        self.assertEqual(self.export.target[0x10334cdc], 0x10338a90)
        self.assertEqual(self.export.target[0x10339958], 0x103554f0)
        self.assertEqual(self.export.target[0x10341b54], 0x103556e0)
        self.assertEqual(self.export.target[0x103350f8], 0x10337850)
        self.assertEqual(self.export.target[0x10337a64], 0x10337c00)
        self.assertEqual(self.export.target[0x10337b64], 0x10338300)
        self.assertEqual(self.export.target[0x10338984], 0x10354fe0)
        self.assertEqual(self.export.target[0x10334cec], 0x10354eb0)
        self.assertEqual(self.export.target[0x1033802c], 0x10354eb0)
        self.assertEqual(self.export.target[0x10341bf4], 0x10354eb0)
        self.assertEqual(self.export.target[0x102a149c], 0x103557e0)
        self.assertEqual(self.export.target[0x102a8148], 0x1033fc60)
        self.assertEqual(self.export.target[0x103351ec], 0x1033fc60)
        self.assertEqual(self.export.target[0x102a56d8], 0x10340d40)
        self.assertEqual(self.export.target[0x102a5704], 0x103410b0)
        self.assertEqual(self.export.target[0x10334c00], 0x10340d40)
        self.assertEqual(self.export.target[0x10334c38], 0x103410b0)
        self.assertEqual(self.export.target[0x10335388], 0x103410b0)
        self.assertEqual(self.export.target[0x10337258], 0x10340d40)
        self.assertEqual(self.export.target[0x10337278], 0x103410b0)
        self.assertEqual(self.export.target[0x10337744], 0x10340d40)
        self.assertEqual(self.export.target[0x10337764], 0x103410b0)
        self.assertEqual(self.export.target[0x10337f38], 0x10340d40)
        self.assertEqual(self.export.target[0x10337f70], 0x103410b0)
        self.assertEqual(self.export.target[0x101195a0], 0x103342b0)
        self.assertEqual(self.export.target[0x10334440], 0x103344c0)
        self.assertEqual(self.export.target[0x1034dda8], 0x10355d60)
        self.assertEqual(self.export.target[0x1034b914], 0x10355f70)
        self.assertEqual(self.export.target[0x10342388], 0x103559a0)
        self.assertEqual(self.export.target[0x10342454], 0x103559a0)
        self.assertEqual(self.export.target[0x10342608], 0x103559a0)
        self.assertEqual(self.export.target[0x10343904], 0x10356180)
        self.assertEqual(self.export.target[0x103561c0], 0x10356220)
        self.assertEqual(self.export.target[0x103561d0], 0x10356220)
        self.assertEqual(self.export.target[0x10356200], 0x10356220)
        self.assertEqual(self.export.target[0x103349e0], 0x10341cb0)
        self.assertEqual(self.export.target[0x10334a54], 0x10341f50)
        self.assertEqual(self.export.target[0x10334adc], 0x10341f50)
        self.assertEqual(self.export.target[0x10341e70], 0x10341f50)
        self.assertEqual(self.export.target[0x10342b80], 0x10342c80)
        self.assertEqual(self.export.target[0x1034305c], 0x10342c80)
        self.assertEqual(self.export.target[0x10343c7c], 0x10342c80)
        self.assertEqual(self.export.target[0x10343de8], 0x10342c80)
        self.assertEqual(self.export.target[0x10119000], 0x1034dea0)
        self.assertEqual(self.export.target[0x101195b0], 0x1034dea0)
        self.assertEqual(self.export.target[0x10334468], 0x1034dea0)
        self.assertEqual(self.export.target[0x10342988], 0x1034dea0)
        self.assertEqual(self.export.target[0x10355120], 0x1034dea0)
        self.assertEqual(self.export.target[0x10346240], 0x1034e550)
        self.assertEqual(self.export.target[0x102a5690], 0x1034ba30)
        self.assertEqual(self.export.target[0x102a66bc], 0x1034ba30)
        self.assertEqual(self.export.target[0x10342980], 0x1034ba30)
        self.assertEqual(self.loads(-0x4e18) & self.addresses,
                         {0x103342b8, 0x10334574, 0x1033497c, 0x10335358, 0x10335540, 0x10336730,
                          0x103373cc, 0x1033763c, 0x103378a4, 0x10337d2c, 0x10337e50, 0x10338394,
                          0x10338768, 0x10338b70, 0x10339ba4, 0x1033a2fc, 0x1033a7a4, 0x1033b3a0,
                          0x1033bde0, 0x1033bfe4, 0x1033c354, 0x1033c5d0, 0x1033c990, 0x1033cc3c,
                          0x1033fd24, 0x103408f8, 0x10340dcc, 0x10341140, 0x103414ec, 0x103417b8,
                          0x10341cc8, 0x10341f58, 0x1034324c, 0x1034ba7c, 0x1034e4d4, 0x1034e574,
                          0x10355004, 0x10355510, 0x103556fc, 0x1035582c, 0x103558ec, 0x103559a8,
                          0x10355d00, 0x10355d6c, 0x10355f8c, 0x10356250})


if __name__ == "__main__":
    unittest.main()
