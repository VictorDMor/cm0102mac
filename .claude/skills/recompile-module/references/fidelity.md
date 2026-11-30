# Fidelity decisions

`docs/cpp-rewrites.md` holds the mechanics (frames, registers at calls, checking).
This file covers the choices a rewrite faces that are easy to get subtly wrong.
Helpers live in `native/guest_abi.hpp`, `guest_values.hpp`, `guest_fpu.hpp` and
`floating_point.hpp`; read their current code rather than trusting a summary.

## Shape

| Responsibility | Typical location |
| --- | --- |
| Typed routine signatures | `native/<module>.hpp` |
| Record views and constants | `<module>_detail.hpp` or an existing domain header |
| Algorithms | `<module>.cpp`, `<module>_<area>.cpp` |
| ABI and original bypass | `<module>_adapter.*` |
| Entry ownership and digests | `<module>_routines.inc` |

Fit this to the module rather than treating it as a file count. Variables should
talk about clubs, players and decisions: renaming `r3` while the algorithm still
lives in the register bank is not a reconstruction. Keep required register writes
next to the calls that expose them. A routine may still take `guest::Cpu&`.

No framework, new dependency or unrelated redesign. Guest memory stays the only
truth. A derived native index on a hot path is allowed (decided 2026-11-06) when
it stays correct while generated code writes its inputs, and the game's writes,
RNG draws, iteration order and allocations stay identical; a paired replay with
identical end state and RNG is the check.

The generated reference is the original plus the generator's special cases.
`tools/compile_recomp.py` rewrites some instructions by address (`if a == 0x...`,
address sets): null-object guards, skipped splashes, hooks. Before routing a
rewrite, list every such address inside its body and reproduce each one. A
guard the checker's worlds never reach crashed a career (0x10122b68, 2026-11-30).

## Guest memory

- Use the checked big-endian accessors and named views. Never reinterpret guest
  records as native structs, since host padding and byte order would differ.
- Preserve record sizes, sign extension, signed comparisons, sentinels, aliasing
  and overlapping-copy behavior. Write wrapping arithmetic explicitly, because
  C++ signed overflow is undefined. Check shifts, division and narrowing against
  the actual instructions.
- Don't zero padding or initialize a field the original leaves uninitialized,
  however untidy it looks. The original's results depend on such bytes.
- Keep allocation sizes, failure behavior, order and object identity when
  observable. RAII is fine for host resources, but don't move a guest free into
  a destructor, and don't replace guest storage with host collections that change
  addresses, iteration order or persistence.

## Stack, registers and calls

Leftover stack follows the per-reader contract in `CLAUDE.md` (Victor's
decision, 2026-11-06, replacing the exact stack image of 2026-10-23). The
original reads bytes it never wrote, and those reads can change RNG and records.
To find the module's contract, run `python3 tools/stack_contract.py module
<MODULE.CPP>`: it reads the table built from every capture's audit and lists the
routines of the module that leave bytes for a reader, and the leftovers the
module reads. Run `tools/stack_contract.py build` again after new captures; for
one capture, `cm-world-replay <capture> --stack-audit-all` prints the same
facts. The match replays have no stack audit yet (`TASKS.md`); until they do,
a match module keeps the full stack image. Each reader site is listed with
the PCs that left the bytes it reads. Wherever one of those PCs belongs to the
module, or to a callee the module would stop calling, the rewrite must leave
those bytes. Wherever a reader reads what a callee left, the module must call
that callee at the original stack pointer. Every other stack byte is free: use
native locals and skip spills and frame filling. The audit makes C++ owners take
their observed paths, so it finds the contract but cannot check a native path.
The check is the paired replay: identical end state and RNG with the rewrite in
production. A bounded callee scan is not enough when a reader lies beyond the
bound. Name the captures that established the contract in the commit.

Instruction counts and r0, r11, r12, XER and CTR are diagnostics (the last group
only with `--strict-volatile`), so don't rebuild instruction-by-instruction
execution to match them. The registers that do reach memory later are listed in
`docs/cpp-rewrites.md`, because varargs calls and `mfcr` spill "unused" ones.
`tools/call_registers.py ENTRY` shows what each register holds at every call.

Registers follow the same idea as the stack. A native rewrite leaves the
non-volatile registers as its caller had them and the volatile ones as its last
callee left them, which differs from the original wherever somebody reads one:
`tools/register_contract.py ENTRY...` lists the registers a routine (or what it
calls) reads before writing, and `--after ENTRY` what its callers read after the
call besides the result (0x100f5770 returns a second word in r4; the weekly pass
0x101a3350 reads its caller's r13). Its lists are places to look, not findings.
A callee that copies its own stack into game memory is a reader too: 0x1074bab0
appends a 0xd0-byte row whose bytes after the name's terminator are the register
save area of the caller's previous callee, so a native caller sets those
registers before its formatter calls (`original_registers` in
`native/manager_manager_standing.cpp`).

Check transition vectors, comparator contracts, indirect calls, interior entries
and `setjmp`/`longjmp` resumes: production resumption must not quietly enter an
owned generated body. Host exceptions and destructors must not alter the original
transfer of control.

## Numbers and order

- RNG: same algorithm, state, number of draws and order relative to branches,
  iteration, allocations and calls. No batching or parallelizing without an
  equivalence argument.
- Floating point: same precision, rounding and observable FPSCR. Use the builder's
  and `floating_point.hpp`'s helpers, multiply-add with one rounding. Plain host
  expressions can contract or round differently. Don't drop FPSCR bookkeeping just
  because no branch reads it: context saves can expose it to game memory.
- Sorting: same comparator call order and tie behavior. A host algorithm with
  different call order or preconditions is not equivalent.

## Persistence, errors, presentation

Keep exact file formats, byte order, record counts, legacy versions, partial IO,
retry paths, allocation failures, assertions and error reporting. Don't add a
validation rule, clamp, default or recovery path as a modernization: reproduce a
reachable quirk, with a short comment citing the evidence, and propose any change
separately. Screen contents, strings, selection and events stay equivalent when
the module controls them.
