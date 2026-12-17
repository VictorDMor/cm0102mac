"""Synthetic TOC switch dispatches, including delayed compare instructions."""
import unittest

from check_jump_tables import TOC, table_cases


class JumpTables(unittest.TestCase):
    site = 0x600
    table = 0x2000
    tail = ("bgt 0x778", "lwz r6,-0x40(r2)", "rlwinm r7,r8,0x2,0x0,0x1d",
            "lwzx r5,r6,r7", "mtspr CTR,r5")

    def program(self, scheduled, compare="cmplwi r8,0x3"):
        lines = [compare, *scheduled, *self.tail, "bctr"]
        return {self.site - 4 * i: op for i, op in enumerate(reversed(lines))}

    def cases(self, code, *, missing=None):
        data = {TOC - 0x40: self.table, self.table: 0x680, self.table + 4: 0x650,
                self.table + 8: 0x650, self.table + 12: 0x5e0}
        data.pop(missing, None)
        return table_cases(code, data.get, self.site)

    def test_short_and_delayed_including_a_reused_index(self):
        targets = [0x680, 0x650, 0x650, 0x5e0]
        self.assertEqual(self.cases(self.program([])), targets)
        code = self.program(["lfd f5,0x10(r1)", "fsub f1,f1,f5", "fdiv f0,f0,f1",
                             "fadd f4,f5,f1"] + ["lfd f8,0x0(r30)"] * 3)
        code[self.site - 12] = "rlwinm r8,r8,0x2,0x0,0x1d"
        code[self.site - 8] = "lwzx r5,r6,r8"
        self.assertEqual(self.cases(code), targets)
        code = self.program(["addi r4,r4,0x1", "mulhw r3,r4,r5", "srawi r3,r3,0x1",
                             "or r0,r3,r3", "rlwinm r3,r0,0x1,0x0,0x1e",
                             "rlwimi r7,r3,0x0,0x12,0x1f", "addze r0,r0", "or r1,r4,r4"])
        self.assertEqual(self.cases(code), targets)
        self.assertEqual(self.cases(code, missing=TOC - 0x40), [])
        self.assertEqual(self.cases(code, missing=self.table + 4), [0x680, None, 0x650, 0x5e0])

    def test_do_not_borrow_an_unrelated_limit(self):
        gap = ["addi r3,r3,0x1"] * 8
        for line in ("addi r8,r8,0x1", "or r2,r1,r1", "or. r3,r3,r4", "mtcrf 0xff,r0",
                     "cmpwi r12,0x0", "b 0x650", "bl 0x800", "lfdu f2,0x10(r8)", ""):
            with self.subTest(clobber=line):
                self.assertEqual(self.cases(self.program([line] + gap[1:])), [])
        for compare in ("cmplwi r9,0x3", "cmplwi cr1,r8,0x3", "cmpwi r8,0x3", "cmplwi r8,0x10000"):
            with self.subTest(compare=compare):
                self.assertEqual(self.cases(self.program(gap, compare)), [])
        self.assertEqual(self.cases(self.program(gap + [gap[0]])), [])

    def test_short_window_checks_the_guard_and_index_too(self):
        targets = [0x680, 0x650, 0x650, 0x5e0]
        for gap in (["stwu r1,-0x40(r1)"], ["stb r8,0x0(r3)"], ["stbx r6,r8,r7"],
                    ["lwz r4,-0x4(r31)", "lwzu r3,-0x8(r31)"],
                    ["lwz r4,-0x84(r2)", "mulli r3,r3,0x6c", "add r21,r4,r3"]):
            code = self.program(gap)
            code[self.site - 20] = "bgtlr"
            self.assertEqual(self.cases(code), targets)
        for bad in ("cmplwi r9,0x7", "cmplwi cr3,r8,0x1", "rlwinm. r5,r3,0x1,0x0,0x1e",
                    "stwu r3,0x0(r2)", "stwu r3,0x0(r8)", "lwzu r8,0x4(r1)", "lwzu r7,0x4(r8)",
                    "lwz r2,0x8(r1)", "addi r8,r8,0x1", "b 0x640"):
            with self.subTest(bad=bad):
                self.assertEqual(self.cases(self.program([bad])), [])
        self.assertEqual(self.cases(self.program([], "cmplwi r9,0x3")), [])
        self.assertEqual(self.cases(self.program([], "cmplwi cr0,r8,3")), targets)

    def test_spilled_offset_is_specific_to_the_audited_loop(self):
        self.site = 0x1020dac0
        code = self.program([], "cmplwi r21,0x6")
        code[self.site - 12] = "lwz r0,0x130(r1)"
        code[self.site - 8] = "lwzx r5,r6,r0"
        self.assertEqual(self.cases(code), [0x680, 0x650, 0x650, 0x5e0, None, None, None])
        self.assertEqual(self.cases({**code, self.site - 16: "lwz r1,-0x40(r2)",
                                    self.site - 8: "lwzx r5,r1,r0"}), [])
        relocated = {at + 4: line for at, line in code.items()}
        self.site += 4
        self.assertEqual(self.cases(relocated), [])
        self.site -= 4
        for distance, line in ((2, "lwzx r5,r6,r8"), (3, "lwz r0,0x134(r1)"), (6, "cmplwi r22,0x6")):
            with self.subTest(line=line):
                self.assertEqual(self.cases({**code, self.site - 4 * distance: line}), [])

    def test_tail_must_describe_the_same_bounded_dispatch(self):
        gap = ["or r3,r3,r4"] * 7
        for distance, line in ((1, "mtspr CTR,r8"), (2, "lwzx r5,r6,r9"), (2, "lwzx r5,r1,r7"),
                               (3, "rlwinm r7,r8,0x1,0x0,0x1d"), (4, "lwz r6,-0x40(r5)"),
                               (5, "blt 0x778"), (5, "bgt 0x5f0"), (5, "bgt 0x600"), (5, "bgt 0x777")):
            code = self.program(gap)
            code[self.site - 4 * distance] = line
            with self.subTest(line=line):
                self.assertEqual(self.cases(code), [])
        for base in ("r0", "r2", "r7", "r8"):
            code = self.program(gap)
            code[self.site - 16] = f"lwz {base},-0x40(r2)"
            code[self.site - 8] = f"lwzx r5,{base},r7"
            with self.subTest(base=base):
                self.assertEqual(self.cases(code), [])
        self.assertIsNone(self.cases({self.site: "bctr"}))


if __name__ == "__main__":
    unittest.main()
