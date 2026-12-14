"""MATCH_EVENTS.CPP inventory and original reference contracts.

The source range is inferred from private TOC slots and the adjacent units.
0x101fee90 clears the catalog managed by 0x10204d70. Only the event unit
uses these four slots and the loader calls that cleanup. Its native owner
remains MATCH_ENG. Conversely the first two *component* references below
are MATCH_ENG helpers outside this source range. The next entry, the empty
callback at 0x102065e0, belongs to the MATCH_MAN vector group.
"""
import hashlib
import json

from tactics_audit import digest, routine_records

MODULE = (0x101fee90, 0x102065e0)
# Entry, exclusive end, exported instruction count and pinned reference digest.
ROUTINES = (
    (0x101fee90, 0x101fef60, 52, "c04a0852d36bbf12"),
    (0x101fef60, 0x101ff138, 118, "7faf31364d1c36fc"),
    (0x101ff140, 0x101ff17c, 15, "1ddfd70d3ddf1b21"),
    (0x101ff180, 0x101ff1c8, 18, "4f535500f94a8f8e"),
    (0x101ff1d0, 0x101ff5ec, 263, "27e81246ef6683b1"),
    (0x101ff5f0, 0x101ffb68, 350, "bc9f5b703ee1ab96"),
    (0x101ffb70, 0x10201078, 1346, "2c4525576d55a7cc"),
    (0x10201080, 0x102010c0, 16, "2bba025adb2a9673"),
    (0x102010c0, 0x10201180, 48, "244731a6d35569ba"),
    (0x10201180, 0x10201e30, 810, "69931127ed1fa245"),
    (0x10201e30, 0x10201ee4, 45, "3707368190f3a615"),
    (0x10201ef0, 0x102021e0, 185, "20e2125e811fd2b5"),
    (0x102021e0, 0x102036f0, 1339, "3730aa6d613a3c42"),
    (0x102036f0, 0x102037f8, 65, "392544fd618b7432"),
    (0x10203800, 0x10204704, 950, "456f5dce459d0213"),
    (0x10204710, 0x10204b20, 260, "2f5f4b559bde4fbd"),
    (0x10204b20, 0x10204d70, 148, "7cadd1e084e9f4aa"),
    (0x10204d70, 0x1020620c, 1298, "4d21f3111e23529d"),
    (0x10206210, 0x10206470, 151, "aa2ca5fdfeaec5eb"),
    (0x10206470, 0x102064dc, 27, "d17cc20231ad2e2c"),
    (0x102064e0, 0x102065e0, 64, "5b08314cff8d480d"),
)
# bctr, owner, TOC slot, data address, case count, digest of big-endian table.
SWITCHES = (
    (0x10202464, 0x102021e0, -0x52a8, 0x108ccd44, 55,
     "b0dcd3a67d8a798423ec38b3391c11b629d5f00b4d7a3f4e96ecabe52189e08d"),
    (0x10203958, 0x10203800, -0x52b0, 0x108cce20, 55,
     "5100c577f66158207a7e78519e85a53a6c9c08ad1ad51776ee09514a228a444b"),
    (0x10204e38, 0x10204d70, -0x52b4, 0x108cd0b4, 11,
     "7c584409d9cf8ab14b6884612b6fdc249a9d19a07905db1f2424ba84331e486e"),
    (0x10205d68, 0x10204d70, -0x52b8, 0x108ccfd8, 55,
     "e61ead87d8464b3b3e141f149349e1734d11267628578e0bac1f259ec32adfde"),
    (0x1020605c, 0x10204d70, -0x52bc, 0x108ccefc, 55,
     "73935cd9e3ea353ed8ffe3f5b99c1a2ac077a015ddd397568b6d6fe3199606e0"),
)
# Two unconditional jumps after jumps have no incoming edge. The other
# unexported words inside a body are alignment nops.
DEAD_BRANCHES = {0x1020182c: 0x480005f0, 0x102060d4: 0x4800000c}


def require_event_inventory(db):
    for entry, end, count, pinned in ROUTINES:
        rows = routine_records(db, entry, end)
        if len(rows) != count or digest(rows) != pinned:
            raise ValueError(f"MATCH_EVENTS.CPP original changed at {entry:#x}")


# The independently generated component reference covers the original
# nine test roots. Keep its boundary and page digests independent of which
# adapter currently owns them.
CONTRACTS = ((270414208, 270414240, 8, 'e2f109bee0273364ad93eb70c47448f36813fd3567a23460bdcae0c67d57af00'), (270526992, 270527116, 31, '47378e9775d9247ebdf267ef2e60752ef3dc03b86af9298aede69df4f20edfaa'), (270528976, 270530028, 263, 'eaf490fc6c38bf79c60e7c791113f760b4d92ac6e6b8f61e8907dd3c6a9a4b9d'), (270530032, 270531432, 350, 'fd502cfaa33d79e8fde3b22ee49e211940103cca5eb90f3cea65331e8a57dc31'), (270531440, 270536824, 1346, '0e5bfa93692d37001030f67a3ac18d4cc33e396b71bd75b0d366c333d58c1387'), (270536832, 270536896, 16, '4dcba183ef0cc6f5cf85ef633c553e027ce56e8beb55eb9c8f55382a10226504'), (270536896, 270537088, 48, '4ec29b1d0fd7dcf3b831c2ed0e402977ee53ed3ac00b5f9ed2b16a34709abcc3'), (270537088, 270540336, 810, 'f991a63afa654acbd9b309368f39c309e2a11ff6c761120f25350132aaaf1d81'), (270540336, 270540516, 45, 'a269a00dd353b6f6e1f0f59cb73e4a54a49c6ad5a08ec7a076b31de9db2eb362'))
FRAGMENTS = ((270414208, 66019, 8, 'e2f109bee0273364ad93eb70c47448f36813fd3567a23460bdcae0c67d57af00'), (270526992, 66046, 31, '47378e9775d9247ebdf267ef2e60752ef3dc03b86af9298aede69df4f20edfaa'), (270528976, 66047, 263, 'eaf490fc6c38bf79c60e7c791113f760b4d92ac6e6b8f61e8907dd3c6a9a4b9d'), (270530032, 66047, 350, 'fd502cfaa33d79e8fde3b22ee49e211940103cca5eb90f3cea65331e8a57dc31'), (270531440, 66047, 292, '2e25133706f4b5f5c4f01b9d95faf7a6b082ddf10b8610f61e022f21c8c30fa9'), (270531440, 66048, 1024, '9c384b949fdff72b19529f1c53a98324bfabb9f47663acb58afb03cbd57d038a'), (270531440, 66049, 30, '4da1cefdbd7fd3ebe53314f9a7113e968bb4747f216a8cad0a02ceb443abe8cb'), (270536832, 66049, 16, '4dcba183ef0cc6f5cf85ef633c553e027ce56e8beb55eb9c8f55382a10226504'), (270536896, 66049, 48, '4ec29b1d0fd7dcf3b831c2ed0e402977ee53ed3ac00b5f9ed2b16a34709abcc3'), (270537088, 66049, 810, 'f991a63afa654acbd9b309368f39c309e2a11ff6c761120f25350132aaaf1d81'), (270540336, 66049, 45, 'a269a00dd353b6f6e1f0f59cb73e4a54a49c6ad5a08ec7a076b31de9db2eb362'))
MATCH_EVENT_ENTRIES = tuple(start for start, _, _, _ in CONTRACTS)


COMMENTARY_BODIES = tuple(row for row in ROUTINES[1:] if row[0] not in MATCH_EVENT_ENTRIES)
COMMENTARY_ENTRIES = (
    0x101ff140, 0x101ff180, 0x10201ef0, 0x102036f0, 0x10206210, 0x10206470, 0x102064e0,
    0x10204710, 0x10204b20, 0x101fef60, 0x10204d70, 0x102021e0, 0x10203800,
)
MATCH_EVENT_ROUTES = MATCH_EVENT_ENTRIES + COMMENTARY_ENTRIES

# Short bodies reuse their inventory digest. Pin both sides of every page
# boundary so a partial page cannot silently replace an original control.
COMMENTARY_FRAGMENTS = {
    (0x101fef60, 0x101fe): (40, "074a036c33b38133"),
    (0x101fef60, 0x101ff): (78, "3d814260e840f272"),
    (0x10201ef0, 0x10201): (66, "490a70868e2ed19f"),
    (0x10201ef0, 0x10202): (119, "40f1f07f056fbf06"),
    (0x102021e0, 0x10202): (897, "d8f854b644ff7454"),
    (0x102021e0, 0x10203): (442, "a8fcbfca261d5f61"),
    (0x10203800, 0x10203): (506, "90216914d8015b76"),
    (0x10203800, 0x10204): (444, "7aa8a06e3270574a"),
    (0x10204d70, 0x10204): (164, "25baf87895cf9fe1"),
    (0x10204d70, 0x10205): (1004, "a5d79a5b7cc6a2bd"),
    (0x10204d70, 0x10206): (130, "eefe944335078ef8"),
}


def fingerprint(body):
    canonical = [{key: r.get(key) for key in ('address', 'assembly', 'ops', 'flows', 'fallthrough')} for r in body]
    return hashlib.sha256(json.dumps(canonical, sort_keys=True, separators=(',', ':')).encode()).hexdigest()


def require_match_event_bodies(instructions, complete=False):
    for start, end, count, expected in CONTRACTS:
        body = [r for r in instructions if start <= r['address'] < end]
        if not body and not complete: continue
        if len(body) != count or fingerprint(body) != expected:
            raise ValueError(f'Mac match-event contract changed or missing at {start:x}')


def require_match_event_edges(edges):
    for source, target in edges:
        for start, end, _, _ in CONTRACTS[:2] + ROUTINES:
            if start < target < end and not start <= source < end:
                raise ValueError(f'External match-event interior edge from {source:x} to {target:x}')


def require_match_event_contract(page, instructions, selected=None):
    if page != CONTRACTS[0][0] >> 12 and not CONTRACTS[1][0] >> 12 <= page <= (MODULE[1] - 1) >> 12:
        return
    addresses = {r['address'] for r in instructions} | set(selected or ())
    for start, end, total, pinned in COMMENTARY_BODIES:
        if not start >> 12 <= page <= (end - 1) >> 12:
            continue
        low, high = max(start, page << 12), min(end, (page + 1) << 12)
        if start not in addresses and not any(low <= a < high for a in addresses):
            continue
        body = [r for r in instructions if low <= r['address'] < high]
        count, expected = COMMENTARY_FRAGMENTS.get((start, page), (total, pinned))
        if len(body) != count or digest(body) != expected:
            raise ValueError(f'Mac commentary contract changed or missing at {start:x} page {page:x}')
    for start, end, _, _ in CONTRACTS:
        if not start >> 12 <= page <= (end - 1) >> 12: continue
        low, high = max(start, page << 12), min(end, (page + 1) << 12)
        if start not in addresses and not any(low <= a < high for a in addresses): continue
        body = [r for r in instructions if low <= r['address'] < high]
        _, _, count, expected = next(f for f in FRAGMENTS if f[0] == start and f[1] == page)
        if len(body) != count or fingerprint(body) != expected:
            raise ValueError(f'Mac match-event contract changed or missing at {start:x} page {page:x}')


def require_match_event_index(db, selected=None):
    records = [json.loads(row[0]) for start, end, _, _ in CONTRACTS for row in db.execute(
        'SELECT body FROM instructions WHERE address>=? AND address<? ORDER BY address', (start, end))]
    if selected is None: require_match_event_bodies(records, complete=True)
    else:
        for page in sorted({f[1] for f in FRAGMENTS} | {page for _, page in COMMENTARY_FRAGMENTS}):
            require_match_event_contract(page, [r for _, r in sorted(selected.items())], selected)
    require_match_event_edges(db.execute("""SELECT i.address,e.value
        FROM instructions AS i,
          json_each(json_insert(json_extract(i.body,'$.flows'),'$[#]',json_extract(i.body,'$.fallthrough'))) AS e
        WHERE e.value>=? AND e.value<?""", (min(v[0] for v in CONTRACTS), MODULE[1])))


def match_event_hook(entry):
    return f'if (try_modern_match_event(s, 0x{entry:x})) return true;'


def require_match_event_hooks(page, instructions, code, taken_over=()):
    addresses = {r['address'] for r in instructions}
    for entry in MATCH_EVENT_ROUTES:
        if entry >> 12 != page or entry not in addresses or entry in taken_over: continue
        label, hook = f'i_{entry:x}:', match_event_hook(entry)
        fragment = code.split(label, 1)[-1].split(f'i_{entry + 4:x}:', 1)[0]
        steps = [token for token in (f's.step(0x{entry:x});', f'counter.step(0x{entry:x});') if token in fragment]
        if code.count(hook) != 1 or hook not in fragment or len(steps) != 1 or fragment.index(hook) > fragment.index(steps[0]):
            raise ValueError(f'Missing or misplaced match-event hook at {entry:x}')
