"""Pin the startup, New Game and manager control descriptors and their callers."""
import unittest

import setup_start_audit as audit
from adapter_inventory_checks import ProductionChecks


class StartScreen(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "setup_start"
    verify = staticmethod(audit.require_setup_start_index)
    instruction_count = 28286
    padding_after_returns = {0x1034178c}
    unreachable_branches = {0x103420a0: 0x10342870}
    gaps = 134, 64
    call_counts = 278, 176, 2972
    incoming_digest = "6c48ade018bfabadc9125b8bc90f8ef73b000499acd60e19ba581e8424df85a4"
    outgoing_digest = "5e18d6d2950faafbcc1eb9d4746df216ff9f7d4ab7ca62011f10d906a7cc5d02"
    root_types = dict.fromkeys((0x10334550, 0x10334940, 0x10335500, 0x103366f0, 0x103373a0, 0x10337620,
                                0x10337890, 0x103379f0, 0x10337ca0, 0x10337e20, 0x10338370, 0x10338750,
                                0x10338b40, 0x10339690, 0x10339b80, 0x1033a2d0, 0x1033a780, 0x1033b0a0,
                                0x1033b370, 0x1033bb70, 0x1033bdc0, 0x1033bfd0, 0x1033c330, 0x1033c5b0,
                                0x1033c970, 0x1033cc20, 0x1033cf20, 0x1033d030, 0x1033f840, 0x1033fcf0,
                                0x103408d0, 0x10340db0, 0x10340f90, 0x10341120, 0x10341340, 0x103551f0,
                                0x10355450, 0x10355820, 0x103558e0, 0x10355c90), {"pointer"})

    def test_dispatch(self):
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        targets = [0x10343324 + i * 60 for i in range(11)]
        defaults = [0x103399cc] + [0x103399e4 + i * 28 for i in range(10)]
        self.assertEqual(self.tables, {0x103399c8: defaults, 0x10343320: targets})
        references = {0x108b90cc: 0x10341340, 0x108b90d4: 0x10341120,
                      0x108b90dc: 0x10340f90, 0x108b90e4: 0x10340db0,
                      0x108b90ec: 0x103408d0, 0x108b90f4: 0x1033fcf0,
                      0x108b90fc: 0x1033cf20, 0x108b9104: 0x1033f840,
                      0x108b910c: 0x1033d030, 0x108b9114: 0x1033cc20,
                      0x108b911c: 0x1033c970, 0x108b9124: 0x1033c5b0,
                      0x108b912c: 0x1033c330, 0x108b9134: 0x1033bfd0,
                      0x108b913c: 0x1033bdc0, 0x108b9144: 0x1033bb70,
                      0x108b914c: 0x1033b370, 0x108b9154: 0x10355c90,
                      0x108b915c: 0x1033b0a0, 0x108b9164: 0x1033a780,
                      0x108b916c: 0x1033a2d0, 0x108b9174: 0x10339b80,
                      0x108b917c: 0x10338750, 0x108b9184: 0x10338370,
                      0x108b918c: 0x10355450, 0x108b9194: 0x103551f0,
                      0x108b919c: 0x10337e20, 0x108b91a4: 0x10337ca0,
                      0x108b91ac: 0x103379f0, 0x108b91b4: 0x10337890,
                      0x108b91bc: 0x10337620, 0x108b91c4: 0x103373a0,
                      0x108b91cc: 0x103366f0, 0x108b91d4: 0x10335500,
                      0x108b91dc: 0x10355820, 0x108b91e4: 0x103558e0,
                      0x108b91ec: 0x10334940, 0x108b91f4: 0x10334550,
                      0x108b91fc: 0x10339690, 0x108b9204: 0x10338b40}
        references.update({0x108ced54 + 4 * i: pc for i, pc in enumerate(defaults)})
        references.update({0x108ced80 + 4 * i: pc for i, pc in enumerate(targets)})
        # This data word falls inside the loader, off the instruction boundary.
        references[0x108e4050] = 0x103498c1
        self.assertNotIn(0x103498c1, self.export.assembly)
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
        self.assertEqual(self.export.target[0x10334bcc], 0x10346bc0)
        self.assertEqual(self.export.target[0x10337f04], 0x10346bc0)
        self.assertEqual(self.export.target[0x10341998], 0x10346bc0)
        self.assertEqual(self.export.target[0x10337238], 0x10343630)
        self.assertEqual(self.export.target[0x10337724], 0x10343630)
        self.assertEqual(self.export.target[0x103428e4], 0x10343630)
        self.assertEqual(self.export.target[0x103349ac], 0x1033ce70)
        self.assertEqual(self.export.target[0x1033519c], 0x1033ce70)
        self.assertEqual(self.export.target[0x10000030], 0x103563e0)
        self.assertEqual(self.loads(-0x4e18) & self.addresses,
                         {0x103342b8, 0x10334574, 0x1033497c, 0x10335358, 0x10335540, 0x10336730,
                          0x103373cc, 0x1033763c, 0x103378a4, 0x10337d2c, 0x10337e50, 0x10338394,
                          0x10338768, 0x10338b70, 0x10339ba4, 0x1033a2fc, 0x1033a7a4, 0x1033b3a0,
                          0x1033bde0, 0x1033bfe4, 0x1033c354, 0x1033c5d0, 0x1033c990, 0x1033cc3c,
                          0x1033d050, 0x1033fd24, 0x103408f8, 0x10340dcc, 0x10341140, 0x103414ec,
                          0x103417b8, 0x10341cc8, 0x10341f58, 0x1034324c, 0x1034367c, 0x10346c48,
                          0x10346c4c, 0x10346d2c, 0x10346d3c, 0x10346d6c, 0x10346d8c, 0x10346dac,
                          0x10346e04, 0x10346e2c, 0x10346e40, 0x10346ed4, 0x10346ef0, 0x10346f10,
                          0x10346f18, 0x10346f38, 0x10346f48, 0x10346fe8, 0x10347010, 0x10347030,
                          0x10347038, 0x10347058, 0x10347068, 0x103470b0, 0x103470d0, 0x103470d8,
                          0x103470f8, 0x10347108, 0x10347194, 0x103471b4, 0x103471bc, 0x103471dc,
                          0x103471ec, 0x10347248, 0x10347268, 0x10347270, 0x10347290, 0x103472a0,
                          0x1034730c, 0x1034732c, 0x10347334, 0x10347354, 0x10347364, 0x103473b4,
                          0x103473d4, 0x103473dc, 0x103473fc, 0x1034740c, 0x1034745c, 0x1034747c,
                          0x10347484, 0x103474a4, 0x103474b4, 0x10347504, 0x10347524, 0x1034752c,
                          0x1034754c, 0x1034755c, 0x103475ac, 0x103475cc, 0x103475d4, 0x103475f4,
                          0x10347604, 0x10347654, 0x10347674, 0x1034767c, 0x1034769c, 0x103476ac,
                          0x103476fc, 0x1034771c, 0x10347724, 0x10347744, 0x10347754, 0x103477a4,
                          0x103477c4, 0x103477cc, 0x103477ec, 0x103477fc, 0x1034784c, 0x1034786c,
                          0x10347874, 0x10347894, 0x103478a4, 0x103478f4, 0x10347914, 0x1034791c,
                          0x1034793c, 0x1034794c, 0x103479c8, 0x103479e8, 0x103479f0, 0x10347a10,
                          0x10347a20, 0x10347a70, 0x10347a90, 0x10347ab0, 0x10347b0c, 0x10347b2c,
                          0x10347b4c, 0x10347b9c, 0x10347bbc, 0x10347bc4, 0x10347be4, 0x10347bf4,
                          0x10347e78, 0x10347e98, 0x10347eb8, 0x10347f08, 0x10347f28, 0x10347f30,
                          0x10347f50, 0x10347f60, 0x103481c8, 0x103481e8, 0x10348208, 0x10348258,
                          0x10348278, 0x10348280, 0x103482a0, 0x103482b0, 0x10348498, 0x103484b8,
                          0x103484d8, 0x10348528, 0x10348548, 0x10348550, 0x10348570, 0x10348580,
                          0x10348804, 0x10348824, 0x1034882c, 0x1034884c, 0x1034885c, 0x10348910,
                          0x10348930, 0x10348950, 0x10348a10, 0x10348a30, 0x10348a50, 0x10348ab0,
                          0x10348ad0, 0x10348ad8, 0x10348af8, 0x10348b08, 0x10348b5c, 0x10348b7c,
                          0x10348b9c, 0x10348bf0, 0x10348c10, 0x10348c30, 0x10348d60, 0x10348d80,
                          0x10348da0, 0x10348e64, 0x10348e84, 0x10348ea4, 0x10348f68, 0x10348f88,
                          0x10348fa8, 0x1034906c, 0x1034908c, 0x103490ac, 0x103492bc, 0x103492dc,
                          0x103492fc, 0x103493c0, 0x103493e0, 0x10349400, 0x103494c0, 0x103494e0,
                          0x10349500, 0x103495c0, 0x103495e0, 0x10349600, 0x103496c0, 0x103496e0,
                          0x10349700, 0x103497c4, 0x103497e4, 0x10349804, 0x103498cc, 0x103498ec,
                          0x1034990c, 0x103499d0, 0x103499f0, 0x10349a10, 0x10349ad4, 0x10349af4,
                          0x10349b14, 0x10349bd8, 0x10349bf8, 0x10349c18, 0x10349cd8, 0x10349cf8,
                          0x10349d18, 0x10349ddc, 0x10349dfc, 0x10349e1c, 0x10349ee0, 0x10349f00,
                          0x10349f20, 0x10349fe4, 0x1034a004, 0x1034a024, 0x1034a0e8, 0x1034a108,
                          0x1034a128, 0x1034a1ec, 0x1034a20c, 0x1034a22c, 0x1034a2f0, 0x1034a310,
                          0x1034a330, 0x1034a3f4, 0x1034a414, 0x1034a434, 0x1034a4f8, 0x1034a518,
                          0x1034a538, 0x1034a5f8, 0x1034a618, 0x1034a638, 0x1034a6f8, 0x1034a718,
                          0x1034a738, 0x1034a808, 0x1034a828, 0x1034a848, 0x1034a8f0, 0x1034a910,
                          0x1034a930, 0x1034a9d8, 0x1034a9f8, 0x1034aa18, 0x1034aadc, 0x1034aafc,
                          0x1034ab1c, 0x1034abe0, 0x1034ac00, 0x1034ac20, 0x1034acec, 0x1034ad0c,
                          0x1034ad2c, 0x1034adf0, 0x1034ae10, 0x1034ae30, 0x1034aef4, 0x1034af14,
                          0x1034af34, 0x1034aff8, 0x1034b018, 0x1034b038, 0x1034b0fc, 0x1034b11c,
                          0x1034b13c, 0x1034b200, 0x1034b220, 0x1034b240, 0x1034b30c, 0x1034b32c,
                          0x1034b34c, 0x1034b410, 0x1034b430, 0x1034b450, 0x1034b514, 0x1034b534,
                          0x1034b554, 0x1034b614, 0x1034b634, 0x1034b654, 0x1034b718, 0x1034b738,
                          0x1034b758, 0x1034b874, 0x1034b894, 0x1034b8b4, 0x1034ba08, 0x1034ba7c,
                          0x1034e4d4, 0x1034e574, 0x10355004, 0x10355510, 0x103556fc, 0x1035582c,
                          0x103558ec, 0x103559a8, 0x10355d00, 0x10355d6c, 0x10355f8c, 0x10356250})


if __name__ == "__main__":
    unittest.main()
