"""Resolve audited production families without conflating registration with dispatch."""
import json
from pathlib import Path
import re
import sys
import tomllib
from types import ModuleType
from typing import NamedTuple

import croatian_cup_audit as cup
import training_manager_audit
import training_schedule_audit
import training_edit_session_audit
import forward_copy_audit
import zipdir_audit
import record_list_audit
import virtual_staff_audit
import squad_manager_audit
import key_nation_audit
import file_llist_audit
import gui_utils_audit
import team_award_audit
import award_base_audit
import award_screens_audit
import transfer_rule_base_audit
import national_transfer_rules_audit
import player_search_audit
import menubar_audit
import tournament_awards_audit
import domestic_awards_audit
import press_news_audit
import staff_records_audit
import year_award_audit
import month_award_audit
import month_ratings_audit
import year_ratings_audit
import area_audit
import guio_audit
import langlib_audit
import match_day_audit
import network_audit
import tcpip_audit
import setup_audit
import setup_start_audit
from localization_catalog_audit import LOCALIZATION_CATALOG_ENTRIES
from localization_lookup_audit import LOCALIZATION_LOOKUP_ENTRIES
from localization_format_audit import LOCALIZATION_FORMAT_ENTRIES
import file_open_audit
import host_country_audit
import stadium_audit
import match_attendance_audit
import fixture_filter_audit
import ruling_body_audit
import record_utils_audit
import linked_text_audit
import officials_manager_audit
from adapter_contract import ranges
from tactics_audit import digest
from match_eng_audit import MATCH_ENG_ENTRIES
from match_event_audit import COMMENTARY_BODIES, COMMENTARY_ENTRIES, MATCH_EVENT_ROUTES, ROUTINES, match_event_hook

REGISTRY = Path(__file__).with_suffix(".toml")
NATIVE = REGISTRY.parent.parent / "native"


class _Adapter(NamedTuple):
    audit: ModuleType
    probes: bool
    production: type | None = None


# These LANGLIB services have independent page audits and an original
# bypass without a resume slot. Their hooks predate the standard adapter.
LANGUAGE_SERVICES = {
    "localization_catalog": LOCALIZATION_CATALOG_ENTRIES,
    "localization_lookup": LOCALIZATION_LOOKUP_ENTRIES,
    "localization_format": LOCALIZATION_FORMAT_ENTRIES,
}


# Standard adapters have no takeovers or profile markers. Check the
# whole source unit but hook only its production entries (KEY_NATION
# shares one startup routine). Probes run before direct calls for
# symbolic check points that a literal PC scan cannot see.
_ADAPTERS = {
    "training_manager": _Adapter(training_manager_audit, probes=False),
    "training_schedule": _Adapter(training_schedule_audit, probes=False),
    "training_edit_session": _Adapter(training_edit_session_audit, probes=False),
    "forward_copy": _Adapter(forward_copy_audit, probes=False),
    "zipdir": _Adapter(zipdir_audit, probes=True),
    "record_list": _Adapter(record_list_audit, probes=True),
    "virtual_staff": _Adapter(virtual_staff_audit, probes=True),
    "squad_manager": _Adapter(squad_manager_audit, probes=True),
    "key_nation": _Adapter(key_nation_audit, probes=True, production=key_nation_audit.Production),
    "file_llist": _Adapter(file_llist_audit, probes=True),
    "gui_utils": _Adapter(gui_utils_audit, probes=True),
    "team_award": _Adapter(team_award_audit, probes=True),
    "award_base": _Adapter(award_base_audit, probes=True),
    "award_screens": _Adapter(award_screens_audit, probes=True),
    "transfer_rule_base": _Adapter(transfer_rule_base_audit, probes=True),
    "national_transfer_rules": _Adapter(national_transfer_rules_audit, probes=True),
    "player_search": _Adapter(player_search_audit, probes=True),
    "menubar": _Adapter(menubar_audit, probes=True),
    "tournament_awards": _Adapter(tournament_awards_audit, probes=True),
    "domestic_awards": _Adapter(domestic_awards_audit, probes=True),
    "press_news": _Adapter(press_news_audit, probes=True),
    "staff_records": _Adapter(staff_records_audit, probes=True),
    "year_award": _Adapter(year_award_audit, probes=True),
    "month_award": _Adapter(month_award_audit, probes=True),
    "month_ratings": _Adapter(month_ratings_audit, probes=True),
    "year_ratings": _Adapter(year_ratings_audit, probes=True),
    "area": _Adapter(area_audit, probes=True),
    "guio": _Adapter(guio_audit, probes=True),
    "langlib": _Adapter(langlib_audit, probes=True),
    "tcpip": _Adapter(tcpip_audit, probes=True),
    "setup": _Adapter(setup_audit, probes=True, production=setup_audit.Production),
    "setup_start": _Adapter(setup_start_audit, probes=True),
    "network": _Adapter(network_audit, probes=True, production=network_audit.Production),
    "match_day": _Adapter(match_day_audit, probes=True, production=match_day_audit.Production),
    "file_open": _Adapter(file_open_audit, probes=True),
    "host_country": _Adapter(host_country_audit, probes=True),
    "stadium": _Adapter(stadium_audit, probes=True),
    "match_attendance": _Adapter(match_attendance_audit, probes=True),
    "fixture_filter": _Adapter(fixture_filter_audit, probes=True),
    "ruling_body": _Adapter(ruling_body_audit, probes=True),
    "record_utils": _Adapter(record_utils_audit, probes=True),
    "linked_text": _Adapter(linked_text_audit, probes=True),
    "officials_manager": _Adapter(officials_manager_audit, probes=True),
}
ADAPTERS = {name: spec.production or spec.audit for name, spec in _ADAPTERS.items()}
ADAPTER_INDEX_AUDITS = tuple(getattr(spec.audit, f"require_{name}_index")
                             for name, spec in _ADAPTERS.items())
PROBED_ADAPTERS = frozenset(name for name, spec in _ADAPTERS.items() if spec.probes)


def adapter_owners():
    return tuple((entry, f"{name}_adapter") for name, audit in ADAPTERS.items() for entry in audit.ENTRIES)


def adapter_hooks(page, instructions, selected, enabled):
    """Validate every selected fragment, then hook only genuine routine starts."""
    hooks = {}
    for name, audit in ADAPTERS.items():
        if not enabled[f"{name}_hooks"] or not any(lo >> 12 <= page <= (hi - 1) >> 12 for lo, hi in ranges(audit)):
            continue
        for entry, end, count, pinned in audit.ROUTINES:
            if not entry >> 12 <= page <= (end - 1) >> 12:
                continue
            part = [r for r in instructions if entry <= r["address"] < end]
            if not part and not any(entry <= pc < end and pc >> 12 == page for pc in selected):
                continue
            expected = audit.FRAGMENTS.get((entry, page), (count, pinned))
            if (len(part), digest(part)) != expected:
                raise ValueError(f"Changed {name} contract at {entry:#x} page {page:#x}")
            if entry >> 12 == page:
                hooks[entry] = name
    return hooks


def adapter_hook(name, entry):
    return f"if (try_modern_{name}(s, {entry:#x})) return true;"


# Entry setup runs exactly once. A direct owner does it itself. An
# original invocation consumes its bypass before the first guest step.
ORIGINAL_ENTRY_SETUP = {
    0x101cca40: "reset_match_debugging();",
    0x102a54b0: "if (dispatch_debugging_sidebar(s)) return true;",
    0x10343630: ("database_season_limit_leagues(s); new_game_english_conference(s); "
                 "if (s.platform) s.platform->career_started();"),
    0x10346bc0: ("if (s.platform) s.platform->quick_save_load_begin(s); "
                 "clear_forced_purchases(s); clear_forced_staff_signings(s);"),
    0x1034ba30: ("if (s.platform && !s.platform->quick_save_write_begin(s)) "
                 "{ s.wr<4>(12, 0); s.pc = std::uint32_t(s.r<4>(4128)); return true; }"),
}


def adapter_resume(name, entry):
    """Only the destination page consumes a one-shot bypass after a decline."""
    setup = " " + ORIGINAL_ENTRY_SETUP[entry] if entry in ORIGINAL_ENTRY_SETUP else ""
    return (f"if (auto& resume = {name}_diagnostics(s).resume; resume == {entry:#x}) "
            "resume = 0;" + setup)


def verify_adapter_hooks(code, hooks):
    for entry, name in hooks.items():
        label = f"i_{entry:x}:"
        hook = adapter_hook(name, entry)
        lines = code.partition(label)[2].split("\ni_", 1)[0].splitlines()
        resume = adapter_resume(name, entry)
        if (code.count(hook) != 1 or code.count(resume) != 1 or len(lines) < 4 or
                lines[1:3] != [hook, resume] or
                not lines[3].startswith((f"s.step({entry:#x});", f"counter.step({entry:#x});"))):
            raise ValueError(f"Missing or misplaced {name} hook at {entry:#x}")


def verify_bindings(name, relative, entries):
    """A missing or shifted native slot would silently decline on a real call."""
    if not re.fullmatch(r"compat/\w+/\w+\.inc", relative):
        raise ValueError(f"Invalid adapter bindings for {name}")
    path = NATIVE / relative
    pattern = rf"^CM_{name.upper()}_ENTRY\((0x[0-9a-f]+),"
    if (not path.is_file() or
            tuple(int(pc, 16) for pc in re.findall(pattern, path.read_text(), re.M)) != tuple(entries)):
        raise ValueError(f"Missing or stale native bindings for {name}")


def declarations():
    return tomllib.loads(REGISTRY.read_text())


def resolve(config, replacements):
    """Cross-check the legacy owner table before any pages are emitted."""
    families = config["family"]
    if config["version"] != 1 or set(families) != {"match_event", "croatian_cup", *ADAPTERS, *LANGUAGE_SERVICES}:
        raise ValueError("Unsupported production route registry")
    legacy = {}
    for entry, module in replacements:
        if entry in legacy:
            raise ValueError(f"Duplicate registered owner at {entry:#x}")
        legacy[entry] = module.removesuffix("_adapter")

    events = families["match_event"]
    croatian = families["croatian_cup"]
    if (events["audit"] != "match_event_audit.MATCH_EVENT_ROUTES" or
            events.get("takeover") != "match_eng_audit.MATCH_ENG_ENTRIES" or
            croatian["audit"] != "croatian_cup_audit.CROATIAN_CUP_ENTRIES" or "takeover" in croatian):
        raise ValueError("Unknown route audit or ambiguous takeover")
    if (events.get("commentary", {}).get("audit") != "match_event_audit.COMMENTARY_ENTRIES" or
            set(COMMENTARY_ENTRIES) != {r[0] for r in COMMENTARY_BODIES}):
        raise ValueError("Unknown commentary audit")
    taken = set(MATCH_EVENT_ROUTES) & set(MATCH_ENG_ENTRIES)
    if len(taken) != 2 or any(legacy.get(entry) != "match_eng" for entry in taken):
        raise ValueError("Unresolved MATCH_ENG takeover")
    entries = {
        "match_event": [entry for entry in MATCH_EVENT_ROUTES if entry not in taken],
        "croatian_cup": cup.CROATIAN_CUP_ENTRIES,
    }
    for name, audit in ADAPTERS.items():
        family = families[name]
        # A source unit can include an existing, independently checked
        # startup entry. Verify its sole owner without emitting a second hook.
        shared = getattr(audit, "SHARED", {})
        for pc, owner in shared.items():
            if pc in audit.ENTRIES or legacy.get(pc) != owner:
                raise ValueError(f"Unresolved shared owner for {name} at {pc:#x}")
        selector = "Production.ENTRIES" if shared else "ENTRIES"
        if (family.get("audit") != f"{name}_audit.{selector}" or "takeover" in family or
                family.get("implementation") != name or family.get("symbol") != f"try_modern_{name}" or
                family.get("sources") != [f"{name}_adapter.cpp"] or
                family.get("reference") != f"make_{name}_reference.py" or
                family.get("checker") != "cm-" + name.replace("_", "-") + "-checks" or
                {e for e, owner in legacy.items() if owner == name} != set(audit.ENTRIES)):
            raise ValueError(f"Unknown or missing audited adapter for {name}")
        verify_bindings(name, family.get("bindings", ""), audit.ENTRIES)
        entries[name] = audit.ENTRIES
    for name, owned in LANGUAGE_SERVICES.items():
        family = families[name]
        if (family.get("audit") != f"{name}_audit.{name.upper()}_ENTRIES" or "takeover" in family or
                family.get("implementation") != name or family.get("symbol") != f"try_modern_{name}" or
                family.get("sources") != [f"{name}.cpp", f"{name}_adapter.cpp"] or
                family.get("reference") != f"make_{name}_reference.py" or
                family.get("checker") != "cm-" + name.replace("_", "-") + "-checks" or
                {e for e, owner in legacy.items() if owner == name} != set(owned)):
            raise ValueError(f"Unknown or missing language service for {name}")
        entries[name] = owned
    # The catalog cleanup is part of the source module, but keeps its
    # historical MATCH_ENG owner. Every other source entry is routed here.
    if (len(entries["match_event"]) != 20 or len(entries["croatian_cup"]) != 6 or
            legacy.get(ROUTINES[0][0]) != "match_eng" or
            set(entries["match_event"]) != {r[0] for r in ROUTINES[1:]} or
            {e for e, owner in legacy.items() if owner == "match_event"} != set(entries["match_event"])):
        raise ValueError("Unknown or missing audited production entry")
    # A different policy needs a new emitter check and independent dispatch evidence.
    if any(spec["production"] != "cpp" for spec in families.values()):
        raise ValueError("Unsupported production selection")
    cmake = (NATIVE / "CMakeLists.txt").read_text()
    sources = set()
    routes = {}
    for name, family in families.items():
        if family["fallback"] != "none":
            raise ValueError(f"Unsupported fallback for {name}")
        checks = (family, family["commentary"]) if name == "match_event" else (family,)
        for check in checks:
            if (not (REGISTRY.parent / check.get("reference", "")).is_file() or
                    f'add_executable({check.get("checker", "")} ' not in cmake):
                raise ValueError(f"Missing reference or checker for {name}")
        bodies = []
        for source in family["sources"]:
            if not re.fullmatch(r"\w+\.cpp", source) or source in sources or not (NATIVE / source).is_file():
                raise ValueError(f"Invalid or duplicate build source {source}")
            sources.add(source)
            bodies.append((NATIVE / source).read_text())
        symbol = family["symbol"]
        namespace, _, function = symbol.rpartition("::")
        if (not re.fullmatch(r"(?:\w+::)?\w+", symbol) or
                not any(f"bool {function}(" in body and (not namespace or f"namespace cm::aot::{namespace} " in body)
                        for body in bodies)):
            raise ValueError(f"Missing implementation symbol for {name}")
        for entry in entries[name]:
            if hex(entry) in routes or (name == "croatian_cup" and entry in legacy):
                raise ValueError(f"Duplicate route at {entry:#x}")
            routes[hex(entry)] = name
    return {**config, "entries": routes, "takeovers": {hex(e): legacy[e] for e in sorted(taken)},
            "directCalls": [[hex(a), hex(b)] for a, b in sorted(cup.DIRECT_CALLS)],
            "vtable": [{"slot": hex(s), "vector": hex(v), "entry": hex(e)} for s, v, e in cup.SLOTS]}


def verify_owner_regions(direct):
    """Every full-PC case must remain reachable from its own 512-byte region."""
    _, header, body = direct.partition("switch (entry >> 9) {\n")
    fallback = "default: return false;\n}\n"
    if not header or not body.endswith(fallback + "}\n}\n"):
        raise ValueError("Invalid in-place owner region switch or fallback")
    groups = body.removesuffix(fallback + "}\n}\n").split(fallback)
    if groups.pop():
        raise ValueError("Missing in-place owner region fallback")
    previous = -1
    for group in groups:
        key, _, body = group.partition("\n")
        # C++ reads a leading zero as an octal prefix.
        region = re.fullmatch(r"case (0|[1-9][0-9]*): switch \(entry\) \{", key)
        if not region or not body or int(region[1]) <= previous // 512:
            raise ValueError("Invalid or repeated in-place owner region")
        for case in body.splitlines():
            address = re.match(r"case (0x[0-9a-f]+): return ", case)
            if not address:
                raise ValueError(f"Invalid in-place owner in {key}")
            pc = int(address[1], 16)
            if pc // 512 != int(region[1]) or pc <= previous:
                raise ValueError(f"Unreachable or repeated in-place owner in {key}")
            previous = pc


def verify_emission(manifest, generated):
    """Check the actual entry blocks and the in-place table, independently of hook flags."""
    pages = {}
    direct = (generated / "direct_owners.cpp").read_text()
    for address, name in manifest["entries"].items():
        entry = int(address, 16)
        page = entry >> 12
        if page not in pages:
            pages[page] = (generated / f"page_{page:x}.cpp").read_text()
        code = pages[page]
        if code.count(f"case {address}: goto i_{entry:x};") != 1:
            raise ValueError(f"Unexpected dispatch path at {address}")
        family = manifest["family"][name]
        label = f"\ni_{entry:x}: //"
        if code.count(label) != 1:
            raise ValueError(f"Missing or duplicate label at {address}")
        body = code.split(label)[1].split("\ni_", 1)[0].splitlines()[1:]
        if name == "match_event" or name in ADAPTERS or name in LANGUAGE_SERVICES:
            hook = match_event_hook(entry) if name == "match_event" else adapter_hook(name, entry)
            prefix = [hook]
            if name in ADAPTERS:
                prefix.append(adapter_resume(name, entry))
            body_start = len(prefix)
            label = name.replace("_", " ")
            # The emitter and variadic phrase formatter are watched by
            # checkers. Their generated callers must still dispatch by PC.
            in_place = f"case {address}: return try_modern_{name}(s, {address});"
            if entry in (0x10201180, 0x10727890):
                if address in direct:
                    raise ValueError(f"Watched {label} bypasses dispatch at {address}")
            elif direct.count(in_place) != 1 or direct.count(address) != 2:
                raise ValueError(f"Expected in-place {label} at {address}")
            if (family["production"] != "cpp" or family["implementation"] != name or
                    family["symbol"] != f"try_modern_{name}" or len(body) < body_start + 3 or
                    body[:body_start] != prefix or any(code.count(line) != 1 for line in prefix) or
                    not re.fullmatch(rf"s\.step\({address}\);( s\.charge\(\d+\);)?", body[body_start]) or
                    body[body_start + 1] != "{"):
                raise ValueError(f"Expected C++ {label} at {address}")
        elif (address in direct or family["production"] != "cpp" or family["implementation"] != "croatia_cup" or
              body != [f"s.step({address});", f'return {family["symbol"]}(s, {address});']):
            raise ValueError(f"Expected Croatian Cup dispatch at {address}")
    verify_owner_regions(direct)
    cup.validate_production_page(pages[cup.MODULE[0] >> 12])


def verified_routes(generated, data):
    owners = [(int(row["entry"], 16), row["module"]) for row in data["semanticReplacements"]]
    expected = resolve(declarations(), owners)
    if data.get("productionRoutes") != expected:
        raise ValueError("Missing or stale production routes. Run tools/dev.sh generate")
    verify_emission(expected, generated)
    return expected


if __name__ == "__main__":
    # CMake consumes only validated relative filenames, never executable configuration.
    directory = Path(sys.argv[1])
    metadata = json.loads((directory / "compilation.json").read_text())
    if metadata["allAnalyzedInstructions"]:
        routes = verified_routes(directory, metadata)
    else:
        # A bounded export does not contain all audited starts. Validate build inputs only.
        from compile_recomp import OWNER_REPLACEMENTS
        routes = resolve(declarations(), OWNER_REPLACEMENTS)
    print(";".join(source for family in routes["family"].values() for source in family["sources"]))
