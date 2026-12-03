"""Certify the league engine's inventory: the seven Italian series (ITA_SER_A/B/C1A/C1B/C2A/C2B/C2C.CPP), 95 entries.

The private export is required evidence, rather than a reason to skip tests: without it the suite fails ("cannot be certified").
The seven vtables are decoded from the export and compared with the roles the audit pins; production ownership is asserted (today
nothing is routed, so nothing is hooked or owned, and the hook checker rejects a page that carries a hook for an unhooked entry or
lacks one for a hooked entry).
"""
from contextlib import closing
import json
from pathlib import Path
import re
import sqlite3
import struct
import tempfile
import unittest
from unittest import mock

import league_engine_audit as audit
from tactics_audit import digest, routine_records

ROOT = Path(__file__).resolve().parent.parent
EXPORT = ROOT / '.local/current/export'
TOC = 0x108bba90
SLOT = re.compile(r'(-?0x[0-9a-f]+)\(r2\)')
DATA_BASE = 0x108b3a90
CONTRACTS = (
    (0x105413d0, 0x10541714, 209, '5cb4d871e9d6f011'), (0x10541720, 0x105417b4, 37, '8ea7c0b8445c5b6e'),
    (0x105417c0, 0x10542b00, 1232, '33cc2071971b870f'), (0x10542b00, 0x10542c74, 93, 'c98f1ee8838b31b6'),
    (0x10542c80, 0x10542d64, 57, '5491523f2ec3f318'), (0x10542d70, 0x105431d8, 282, 'acc8a3063103048a'),
    (0x105431e0, 0x1054329c, 47, '40c2e940e6d7d183'), (0x105432a0, 0x10543774, 308, '6c6d1fc208989ea0'),
    (0x10543780, 0x10543c10, 290, '107a8c85c73d0626'), (0x10543c10, 0x10543e68, 149, 'd5e776ac38f85468'),
    (0x10543e70, 0x10544120, 171, 'd194905d0f7904f6'), (0x10544120, 0x10544424, 193, 'ee94e5ab4fd495ca'),
    (0x10544430, 0x105445a0, 91, 'c3dc008a4e3e6d57'), (0x105445a0, 0x10544704, 87, '09322db8b5c7265a'),
    (0x10544710, 0x10544a8c, 221, '7cf5d2e35525c2ad'), (0x10544a90, 0x10544b74, 57, '599c79ff66a41a36'),
    (0x10544b80, 0x10544bb4, 13, 'a58e4534a0e33dca'), (0x10544bc0, 0x10544bf0, 12, 'a9bd6bbb9f304df9'),
    (0x10544bf0, 0x1054820c, 3463, '1563376b46f128e4'), (0x10548240, 0x10548584, 209, 'b7aa0f1c67ba2ab3'),
    (0x10548590, 0x10548624, 37, '4d61c422b3baeebe'), (0x10548630, 0x10549be0, 1388, 'e55dc42adb0f42b1'),
    (0x10549be0, 0x10549d40, 88, '28ffba51f5d9318b'), (0x10549d40, 0x10549e28, 58, 'fa7498c29c6584e1'),
    (0x10549e30, 0x1054a0bc, 163, '59424201e72a500d'), (0x1054a0c0, 0x1054a17c, 47, '76348a2b042a93fc'),
    (0x1054a180, 0x1054a46c, 186, 'a44987cda57e4f30'), (0x1054a470, 0x1054a8e4, 283, '9975245ca53e127e'),
    (0x1054a8f0, 0x1054aa6c, 94, '2a7af5fad2a09d8c'), (0x1054aa70, 0x1054ab54, 57, 'd3cfdfe158f06d82'),
    (0x1054ab60, 0x1054ab94, 13, '8b3307ad229bd113'), (0x1054aba0, 0x1054abd0, 12, '9aaaad9d5b637ee0'),
    (0x1054abd0, 0x1054eea4, 4277, 'de9a9e3d54545f51'), (0x1054eeb0, 0x1054f1e4, 205, 'd86eec19a9b9d270'),
    (0x1054f1f0, 0x1054f2e4, 60, '79f076ca1bbeadbf'), (0x1054f2f0, 0x10550104, 901, 'd12410f7fad36511'),
    (0x10550110, 0x10550254, 81, '1b53a7e0c24326a2'), (0x10550260, 0x1055033c, 55, 'ac48ac02a8334f46'),
    (0x10550340, 0x105505d8, 165, '763370fd6073bc05'), (0x105505e0, 0x1055069c, 47, '8015d7174fc168b7'),
    (0x105506a0, 0x10550a38, 230, '5da6d2aaaa5bd3c3'), (0x10550a40, 0x10550c6c, 137, '87d0ed408a10c979'),
    (0x10550c70, 0x10550dcc, 87, '51c12f54dc011154'), (0x10550dd0, 0x10550ef8, 74, 'ccac2c49b9a996b0'),
    (0x10550f00, 0x10550fd0, 52, '0ca32d6598a79db0'), (0x10550fd0, 0x105545ec, 3463, 'dcf13734390ecdb2'),
    (0x105545f0, 0x10554924, 205, '6816ac616edec040'), (0x10554930, 0x10554a24, 60, '331d936ce5725800'),
    (0x10554a30, 0x10555844, 901, '374acca2f8ee33a9'), (0x10555850, 0x10555994, 81, '8d52fc0f6f7f20df'),
    (0x105559a0, 0x10555a94, 61, 'becf3c0c37c8b439'), (0x10555aa0, 0x10555d38, 165, 'a9e2106f4f10379a'),
    (0x10555d40, 0x10555dfc, 47, 'cc78d23a7c1bc2c2'), (0x10555e00, 0x10556198, 230, 'daf1344ed81aeb37'),
    (0x105561a0, 0x105563cc, 137, '381ca1533a8a2307'), (0x105563d0, 0x1055652c, 87, 'ff80fb5aa3ad72d4'),
    (0x10556530, 0x10556658, 74, '110127a117bfe0c7'), (0x10556660, 0x10556730, 52, 'e2da0436e91da00d'),
    (0x10556730, 0x10559d4c, 3463, '4b4f162f217756ee'), (0x10559d50, 0x1055a084, 205, '564ec148ce5989cf'),
    (0x1055a090, 0x1055a184, 60, '9d8e0853ab04a293'), (0x1055a190, 0x1055afa4, 901, '1c505c224547f80f'),
    (0x1055afb0, 0x1055b0f4, 81, 'a882d924eedc2573'), (0x1055b100, 0x1055b1dc, 55, '7a791d3a7cf8b35a'),
    (0x1055b1e0, 0x1055b478, 165, 'fdde328c1d9b210f'), (0x1055b480, 0x1055b53c, 47, '8c6f93875e526145'),
    (0x1055b540, 0x1055b894, 213, 'a349a7982efb8563'), (0x1055b8a0, 0x1055bacc, 137, '9a0be060becb087a'),
    (0x1055bad0, 0x1055bc2c, 87, 'baa7c71e260390e9'), (0x1055bc30, 0x1055bd58, 74, 'd10883e23a99e9c5'),
    (0x1055bd60, 0x1055f37c, 3463, 'dae796a8fc440df3'), (0x1055f380, 0x1055f6b4, 205, '15a4bc28cfe88186'),
    (0x1055f6c0, 0x1055f7b4, 60, '09ccdcba37b6ca38'), (0x1055f7c0, 0x105605d4, 901, 'e89a2d6da31a66a9'),
    (0x105605e0, 0x10560724, 81, 'afa4af1d3cfbaaa3'), (0x10560730, 0x1056080c, 55, 'd0145211e42221f6'),
    (0x10560810, 0x10560aa8, 165, '5a9080198f4d6ef6'), (0x10560ab0, 0x10560b6c, 47, 'c5fbf807d680b932'),
    (0x10560b70, 0x10560ec4, 213, 'abed82956dbbcfd2'), (0x10560ed0, 0x105610fc, 137, '29bb0e891d4dff55'),
    (0x10561100, 0x1056125c, 87, '02ed3e7483e22c81'), (0x10561260, 0x10561388, 74, '803ffd913cb69f2d'),
    (0x10561390, 0x105649ac, 3463, '395363af89216498'), (0x105649b0, 0x10564ce4, 205, '3632566e449b5832'),
    (0x10564cf0, 0x10564de4, 60, '07bd77924cb9d44b'), (0x10564df0, 0x10565c04, 901, '053cbdf971cbca25'),
    (0x10565c10, 0x10565d54, 81, 'f6bdaac34a1a8acf'), (0x10565d60, 0x10565e38, 54, '8f26d2318c83701a'),
    (0x10565e40, 0x105660d8, 165, '6bebbe0896a3cb54'), (0x105660e0, 0x1056619c, 47, 'd57a2f9479780141'),
    (0x105661a0, 0x105664f4, 213, 'c53c15f04b9ac6a2'), (0x10566500, 0x1056672c, 137, '597dc0725f8b92b4'),
    (0x10566730, 0x1056688c, 87, 'ff878d64d9a11d3e'), (0x10566890, 0x105669b8, 74, 'edcca601fc5cc5af'),
    (0x105669c0, 0x10569fdc, 3463, '3b3c988d5fb636de'),
)
SHAPES = (
    (0x105413d0,), (0x10541720, 0x10548590), (0x105417c0,), (0x10542b00,), (0x10542c80,), (0x10542d70,),
    (0x105431e0, 0x1054a0c0, 0x105505e0, 0x10555d40, 0x1055b480, 0x10560ab0, 0x105660e0), (0x105432a0,),
    (0x10543780,), (0x10543c10,), (0x10543e70,), (0x10544120,), (0x10544430,), (0x105445a0,), (0x10544710,),
    (0x10544a90, 0x1054aa70), (0x10544b80, 0x1054ab60), (0x10544bc0, 0x1054aba0),
    (0x10544bf0, 0x10550fd0, 0x10556730, 0x1055bd60, 0x10561390, 0x105669c0), (0x10548240,), (0x10548630,),
    (0x10549be0,), (0x10549d40,), (0x10549e30,), (0x1054a180,), (0x1054a470,), (0x1054a8f0,), (0x1054abd0,),
    (0x1054eeb0, 0x105545f0, 0x10559d50, 0x1055f380, 0x105649b0),
    (0x1054f1f0, 0x10554930, 0x1055a090, 0x1055f6c0, 0x10564cf0),
    (0x1054f2f0, 0x10554a30, 0x1055a190, 0x1055f7c0, 0x10564df0), (0x10550110, 0x1055afb0, 0x105605e0, 0x10565c10),
    (0x10550260, 0x1055b100, 0x10560730), (0x10550340, 0x10555aa0, 0x1055b1e0, 0x10560810, 0x10565e40),
    (0x105506a0,), (0x10550a40, 0x105561a0, 0x1055b8a0, 0x10560ed0, 0x10566500),
    (0x10550c70, 0x105563d0, 0x1055bad0, 0x10561100, 0x10566730),
    (0x10550dd0, 0x10556530, 0x1055bc30, 0x10561260, 0x10566890), (0x10550f00, 0x10556660), (0x10555850,),
    (0x105559a0,), (0x10555e00,), (0x1055b540, 0x10560b70, 0x105661a0), (0x10565d60,),
)
ASSERT_LINES = {
    'A': (
        (0x105414fc, 83), (0x10541564, 90), (0x105415d4, 100), (0x10541640, 109), (0x105416c8, 116),
        (0x10541850, 176), (0x105429fc, 550), (0x10542b7c, 595), (0x10542ec0, 730), (0x10542f24, 737),
        (0x10542f88, 743), (0x10542ff0, 750), (0x10543244, 808), (0x10543714, 910), (0x10543cb4, 1049),
        (0x10543f20, 1131), (0x10544ca0, 1551),
    ),
    'B': (
        (0x1054836c, 75), (0x105483d4, 82), (0x10548444, 92), (0x105484b0, 101), (0x10548538, 108),
        (0x105486c0, 168), (0x10549adc, 368), (0x10549c5c, 413), (0x10549f20, 524), (0x10549f84, 531),
        (0x10549fe8, 537), (0x1054a050, 544), (0x1054a124, 573), (0x1054a40c, 654), (0x1054ac80, 922),
    ),
    'C1A': (
        (0x1054efcc, 73), (0x1054f034, 80), (0x1054f0a4, 90), (0x1054f110, 99), (0x1054f198, 106), (0x1054f380, 171),
        (0x1054fe2c, 341), (0x10550018, 399), (0x1055018c, 445), (0x10550448, 544), (0x105504ac, 551),
        (0x10550510, 557), (0x10550578, 564), (0x10550644, 592), (0x10550758, 636), (0x10550888, 656),
        (0x105509f4, 691), (0x10551080, 1021),
    ),
    'C1B': (
        (0x1055470c, 74), (0x10554774, 81), (0x105547e4, 91), (0x10554850, 100), (0x105548d8, 107),
        (0x10554ac0, 172), (0x1055556c, 342), (0x10555758, 400), (0x105558cc, 446), (0x10555ba8, 548),
        (0x10555c0c, 555), (0x10555c70, 561), (0x10555cd8, 568), (0x10555da4, 597), (0x10555eb8, 641),
        (0x10555fe8, 661), (0x10556154, 696), (0x105567e0, 1028),
    ),
    'C2A': (
        (0x10559e6c, 73), (0x10559ed4, 80), (0x10559f44, 90), (0x10559fb0, 99), (0x1055a038, 106), (0x1055a220, 171),
        (0x1055accc, 341), (0x1055aeb8, 399), (0x1055b02c, 445), (0x1055b2e8, 544), (0x1055b34c, 551),
        (0x1055b3b0, 557), (0x1055b418, 564), (0x1055b4e4, 593), (0x1055b5b4, 630), (0x1055b6e4, 650),
        (0x1055b850, 685), (0x1055be10, 974),
    ),
    'C2B': (
        (0x1055f49c, 73), (0x1055f504, 80), (0x1055f574, 90), (0x1055f5e0, 99), (0x1055f668, 106), (0x1055f850, 171),
        (0x105602fc, 341), (0x105604e8, 399), (0x1056065c, 445), (0x10560918, 550), (0x1056097c, 557),
        (0x105609e0, 563), (0x10560a48, 570), (0x10560b14, 598), (0x10560be4, 635), (0x10560d14, 655),
        (0x10560e80, 690), (0x10561440, 979),
    ),
    'C2C': (
        (0x10564acc, 73), (0x10564b34, 80), (0x10564ba4, 90), (0x10564c10, 99), (0x10564c98, 106), (0x10564e80, 171),
        (0x1056592c, 341), (0x10565b18, 399), (0x10565c8c, 445), (0x10565f48, 544), (0x10565fac, 551),
        (0x10566010, 557), (0x10566078, 564), (0x10566144, 592), (0x10566214, 629), (0x10566344, 649),
        (0x105664b0, 684), (0x10566a70, 973),
    ),
}

ENTRIES = tuple(a for a, _, _, _ in CONTRACTS)
# The English leagues (ENG_SECOND.CPP, ENG_THIRD.CPP): entry, end, instructions, digest; their drafts; the vtables (TOC word address,
# vtable) and their slots' entries; the alignment words the export leaves out.
ENGLISH_CONTRACTS = (
    (0x10529840, 0x10529b7c, 207, '8865ca484ddfe02a'), (0x10529b80, 0x10529c14, 37, '931a371aa5c5be4b'),
    (0x10529c20, 0x1052bbc0, 2024, '8b16c09641d99859'), (0x1052bbc0, 0x1052bd5c, 103, '1ed1eb6d534478c2'),
    (0x1052bd60, 0x1052be10, 44, '56bffb4e9737bdf8'), (0x1052be10, 0x1052c188, 222, '26119a64c4e37587'),
    (0x1052c190, 0x1052c41c, 161, '4cb7a882de1cbd7f'), (0x1052c420, 0x1052c768, 207, '70ef8a2c8e01f084'),
    (0x1052c770, 0x1052c9c8, 150, '27e6f6bd27494a66'),
    (0x10524600, 0x10524940, 208, '9ee4aa53a4e110f5'), (0x10524940, 0x10524a44, 64, '23ecfad50a86fd48'),
    (0x10524a50, 0x105262e8, 1574, '48e59ef0c26548be'), (0x105262f0, 0x10526460, 92, 'c995848ac00f2a77'),
    (0x10526460, 0x1052651c, 47, 'd51997a21f244011'), (0x10526520, 0x105267b8, 165, '8abf484d6c12a9ab'),
    (0x105267c0, 0x10526aec, 203, 'f26fa18090eaa657'), (0x10526af0, 0x10526bf4, 64, '7d4302379c5656f0'),
    (0x10526c00, 0x10528c60, 2072, '74c1595191bf24b0'), (0x10528c60, 0x10528e4c, 122, '01ceb389d62607c3'),
    (0x10528e50, 0x10528f1c, 51, 'c54e75fc7110a0f6'), (0x10528f20, 0x105291b8, 165, 'b4f18ca865945bf7'),
    (0x105291c0, 0x1052927c, 47, '39adac2f0a2599bc'), (0x10529280, 0x10529464, 121, '6e6f5e721cf2581f'),
    (0x10529470, 0x105295ec, 94, '497009c0a9651c53'), (0x105295f0, 0x105296c8, 54, '01e61cfaacb4903e'),
    (0x105296d0, 0x10529834, 89, 'c91b710e66b70b50'),
    (0x1052c9d0, 0x1052ccfc, 203, '15dbd625605d847f'), (0x1052cd00, 0x1052ce04, 64, 'f62e2495ea81c021'),
    (0x1052ce10, 0x1052e770, 1624, 'd856d93b3cf12dfe'), (0x1052e770, 0x1052e908, 102, 'a0a5756c5935ff9d'),
    (0x1052e910, 0x1052e9dc, 51, '71d022424b1bb7c9'), (0x1052e9e0, 0x1052ec78, 165, 'c226bfc8f59c7871'),
    (0x1052ec80, 0x1052ed3c, 47, '7f8bc23e208251ef'), (0x1052ed40, 0x1052ef24, 121, 'd3973a6672264ffa'),
    (0x1052ef30, 0x1052f0ac, 94, '5c9779c62695ffa8'), (0x1052f0b0, 0x1052f188, 54, 'f2d1df4e088e6dbd'),
    (0x1052f190, 0x1052f2f4, 89, '60555c77f06fd530'), (0x1052f300, 0x1052f644, 209, 'a8c63e8addf799b4'),
    (0x1052f650, 0x1052f754, 64, '0126d545c56fecab'), (0x1052f760, 0x105310c0, 1624, 'b36cd10c90bea512'),
    (0x105310c0, 0x10531258, 102, '63cf3f523e0144e9'), (0x10531260, 0x10531348, 58, 'd08f89da96aa0f99'),
    (0x10531350, 0x105315e8, 165, '81ca51f2da250274'), (0x105315f0, 0x105316ac, 47, '46bd8fe8dab3fef1'),
    (0x105316b0, 0x10531894, 121, '041ae66148bb7087'), (0x105318a0, 0x10531a1c, 94, 'a34fa1b6963d59bb'),
    (0x10531a20, 0x10531af8, 54, '077a2511e4cc4c0f'), (0x10531b00, 0x10531c64, 89, 'ee167cae11e43c7e'),
)
ENGLISH_CONTRACTS = tuple(sorted(ENGLISH_CONTRACTS))  # in address order, as the audit lists them
ENGLISH_ENTRIES = tuple(a for a, _, _, _ in ENGLISH_CONTRACTS)
# ENG_CONF.CPP and ENG_FIRST.CPP are drafts their old modules still own; the Second and the Third are routed.
# ENG_PRM.CPP's nine are drafts its old module still owns; the other English entries are routed.
ENGLISH_DRAFTS = set()
ENGLISH_ROUTED = set(ENGLISH_ENTRIES)
ENGLISH_VTABLES = {'CONF': (0x108b5a68, 0x108da5f4), 'FIRST': (0x108b5a6c, 0x108da6cc), 'PRM': (0x108b5a70, 0x108da7a4), 'SECOND': (0x108b5a74, 0x108da87c),
                   'THIRD': (0x108b5a78, 0x108da954)}
# Calls from outside the span: SETUP.CPP's seven `bl` of the constructors.
INCOMING = {0x10352848: 0x105413d0, 0x10352884: 0x10548240, 0x103528c0: 0x1054eeb0, 0x103528fc: 0x105545f0,
            0x1035294c: 0x10559d50, 0x10352988: 0x1055f380, 0x103529c4: 0x105649b0}
# The family's own call edges: callee -> the entries that call it (34 call sites in all).
CALLERS = {
    0x10542b00: (0x105413d0, 0x10542d70), 0x105432a0: (0x105431e0,), 0x10543c10: (0x10542d70,), 0x10543e70: (0x10542d70,),
    0x10544430: (0x10542d70,), 0x105445a0: (0x10542d70,), 0x10544a90: (0x10544710,), 0x10544bf0: (0x105413d0,),
    0x10549be0: (0x10548240, 0x10549e30), 0x1054a180: (0x1054a0c0,), 0x1054aa70: (0x1054a8f0,), 0x1054abd0: (0x10548240,),
    0x10550110: (0x1054eeb0, 0x10550340), 0x105506a0: (0x105505e0,), 0x10550fd0: (0x1054eeb0,),
    0x10555850: (0x105545f0, 0x10555aa0), 0x10555e00: (0x10555d40,), 0x10556730: (0x105545f0,),
    0x1055afb0: (0x10559d50, 0x1055b1e0), 0x1055b540: (0x1055b480,), 0x1055bd60: (0x10559d50,),
    0x105605e0: (0x1055f380, 0x10560810), 0x10560b70: (0x10560ab0,), 0x10561390: (0x1055f380,),
    0x10565c10: (0x105649b0, 0x10565e40), 0x105661a0: (0x105660e0,), 0x105669c0: (0x105649b0,),
}
# The entries a function descriptor in the data names: every virtual entry but the constructors (61).
DESCRIBED_ROLES = set(audit.VTABLE_SLOTS) - {'construct'}
# The TOC slots of the span: slot -> (loads, first, last). Each module's vtable word, pool and the descriptor slots.
SLOT_LOADS = {
    -0x5ff0: (7, 0x10544c40, 0x10566a10),
    -0x5fec: (2, 0x10541400, 0x10541740), -0x5fe8: (2, 0x10548270, 0x105485b0), -0x5fe4: (2, 0x1054eee0, 0x1054f218),
    -0x5fe0: (2, 0x10554620, 0x10554958), -0x5fdc: (2, 0x10559d80, 0x1055a0b8), -0x5fd8: (2, 0x1055f3b0, 0x1055f6e8),
    -0x5fd4: (2, 0x105649e0, 0x10564d18),
    -0x44e8: (1, 0x10544718, 0x10544718), -0x44e4: (1, 0x105432ac, 0x105432ac), -0x44e0: (9, 0x105413e8, 0x10544c00),
    -0x44dc: (1, 0x1054a8f8, 0x1054a8f8), -0x44d8: (1, 0x1054a188, 0x1054a188), -0x44d4: (7, 0x10548258, 0x1054abe0),
    -0x44d0: (8, 0x1054eec8, 0x10550fe0), -0x44cc: (8, 0x10554608, 0x10556740), -0x44c8: (8, 0x10559d68, 0x1055bd70),
    -0x44c4: (8, 0x1055f398, 0x105613a0), -0x44c0: (8, 0x105649c8, 0x105669d0),
}
# The halfword cells each C module's playoff creator reads (two loads, one each).
CELL_LOADS = {-0x36e0: 0x105506c8, -0x36de: 0x105506cc, -0x36dc: 0x10555e28, -0x36da: 0x10555e2c, -0x36d8: 0x1055b564,
              -0x36d6: 0x1055b568, -0x36d4: 0x10560b94, -0x36d2: 0x10560b98, -0x36d0: 0x105661c4, -0x36ce: 0x105661c8}
# The neighbours: HOL_PRM.CPP (vtable -0x5ff4, pool -0x44ec; last vtable routine 0x10541340 at +0x70) and JAP_J1.CPP (vtable
# -0x5fd0, pool -0x44bc).
PREVIOUS = (-0x5ff4, 0x108dafa8, -0x44ec, b'HOL_PRM.CPP\0', 0x105410b0)
NEXT = (-0x5fd0, 0x108db588, -0x44bc, b'JAP_J1.CPP\0', 0x10569ff8)
# The routed entries: all 95, the seven Italian series (league_engine_routines_serie_c.inc, league_engine_routines_serie_ab.inc).
# DRAFTS: entries only a check tool runs (none).
DRAFTS = set()
ROUTED = {0x105413d0, 0x10541720, 0x105417c0, 0x10542b00, 0x10542c80, 0x10542d70, 0x105431e0, 0x105432a0, 0x10543780,
          0x10543c10, 0x10543e70, 0x10544120, 0x10544430, 0x105445a0, 0x10544710, 0x10544a90, 0x10544b80, 0x10544bc0,
          0x10544bf0, 0x10548240, 0x10548590, 0x10548630, 0x10549be0, 0x10549d40, 0x10549e30, 0x1054a0c0, 0x1054a180,
          0x1054a470, 0x1054a8f0, 0x1054aa70, 0x1054ab60, 0x1054aba0, 0x1054abd0, 0x1054eeb0, 0x1054f1f0, 0x1054f2f0,
          0x10550110, 0x10550260, 0x10550340, 0x105505e0, 0x105506a0, 0x10550a40, 0x10550c70, 0x10550dd0, 0x10550f00,
          0x10550fd0, 0x105545f0, 0x10554930, 0x10554a30, 0x10555850, 0x105559a0, 0x10555aa0, 0x10555d40, 0x10555e00,
          0x105561a0, 0x105563d0, 0x10556530, 0x10556660, 0x10556730, 0x10559d50, 0x1055a090, 0x1055a190, 0x1055afb0,
          0x1055b100, 0x1055b1e0, 0x1055b480, 0x1055b540, 0x1055b8a0, 0x1055bad0, 0x1055bc30, 0x1055bd60, 0x1055f380,
          0x1055f6c0, 0x1055f7c0, 0x105605e0, 0x10560730, 0x10560810, 0x10560ab0, 0x10560b70, 0x10560ed0, 0x10561100,
          0x10561260, 0x10561390, 0x105649b0, 0x10564cf0, 0x10564df0, 0x10565c10, 0x10565d60, 0x10565e40, 0x105660e0,
          0x105661a0, 0x10566500, 0x10566730, 0x10566890, 0x105669c0}


def require_export(path):
    if not (path / 'instructions.sqlite').is_file():
        raise RuntimeError('Private league engine export unavailable; the Italian series inventory cannot be certified')


class LeagueEngineAuditTests(unittest.TestCase):
    slot_loads = None

    @classmethod
    def setUpClass(cls):
        require_export(EXPORT)
        cls.program = json.loads((EXPORT / 'program.json').read_text())
        cls.segments = [(s['address'], (EXPORT / s['file']).read_bytes()) for s in cls.program['segments'] if 'file' in s]
        with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
            cls.records = routine_records(db, audit.MODULE[0], audit.NEXT_FIRST + 4)
        cls.by_address = {r['address']: r for r in cls.records}

    def original_bytes(self, address, count):
        for start, contents in self.segments:
            if start <= address and address + count <= start + len(contents):
                return contents[address - start:address - start + count]
        self.fail(f'Original bytes unavailable at {address:x}')

    def word(self, address):
        return int.from_bytes(self.original_bytes(address, 4), 'big')

    def loads(self, slot):
        """Addresses of the instructions that use `slot(r2)`, in order (one scan of the export)."""
        if LeagueEngineAuditTests.slot_loads is None:
            found = {}
            with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
                for address, body in db.execute("SELECT address, body FROM instructions WHERE body LIKE '%(r2)%' ORDER BY address"):
                    match = SLOT.search(json.loads(body)['assembly'])
                    if match:
                        found.setdefault(int(match.group(1), 16), []).append(address)
            LeagueEngineAuditTests.slot_loads = found
        return LeagueEngineAuditTests.slot_loads.get(slot, [])

    def entry_of(self, address):
        return next((s for s, e in audit.ROUTINES if s <= address < e), None)

    def assertion_sites(self, start, end):
        """(call address, line) of each `bl 0x1077b720` (the assertion's sprintf) whose `li r8,line` precedes it."""
        found = []
        for address in sorted(a for a in self.by_address if start <= a < end):
            if self.by_address[address]['assembly'] != 'bl 0x1077b720':
                continue
            for back in range(address - 4, address - 80, -4):
                text = self.by_address.get(back, {}).get('assembly', '')
                if text.startswith('bl '):
                    break
                match = re.fullmatch(r'li r8,(-?0x[0-9a-f]+|-?\d+)', text)
                if match:
                    found.append((address, int(match.group(1), 0)))
                    break
            else:
                found.append((address, None))
        return found

    def vtable_report(self, segment):
        """{module: {slot: code}} of the slots that resolve into the span, from the data segment's bytes."""
        report = {}
        for key, _, _, vtable, _, _, _ in audit.MODULES:
            slots = audit.vtable_slots(segment, DATA_BASE, vtable)
            report[key] = {slot: code for slot, code in slots.items() if code and audit.MODULE[0] <= code < audit.MODULE[1]}
        return report

    def test_exact_entries_digests_roles_profiles_and_shapes(self):
        self.assertEqual(audit.MODULE, (0x105413d0, 0x10569fdc))
        self.assertEqual(audit.ROUTINES, tuple((a, b) for a, b, _, _ in CONTRACTS))
        self.assertEqual(audit.ENTRIES, ENTRIES)
        self.assertEqual(audit.LEAGUE_ENGINE_ENTRIES, ENTRIES + ENGLISH_ENTRIES)
        self.assertEqual(len(ENTRIES), 95)
        self.assertEqual(sum(count for _, _, count, _ in CONTRACTS), 41507)
        self.assertEqual(sum(1 for r in self.records if audit.MODULE[0] <= r['address'] < audit.MODULE[1]
                             and (audit.PRESET_CALLBACK[0] > r['address'] or r['address'] >= audit.PRESET_CALLBACK[1])), 41507)
        for start, end, count, expected in CONTRACTS:
            body = [r for r in self.records if start <= r['address'] < end]
            self.assertEqual(len(body), count, hex(start))
            self.assertEqual(digest(body), expected, hex(start))
        with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
            audit.require_league_engine_index(db, complete=False)
            groups = audit.shape_groups(db)
        # The shapes: 44 groups, the members of each pinned.
        self.assertEqual(sorted(tuple(sorted(v)) for v in groups.values()), sorted(SHAPES))
        self.assertEqual(len(SHAPES), 44)
        self.assertEqual(sum(len(g) for g in SHAPES), 95)
        # Roles and profiles: seven of each construct, destroy, new_season...; 61 virtual entries besides the constructors.
        by_count = {}
        for entry in ENTRIES:
            by_count[audit.ROLE[entry]] = by_count.get(audit.ROLE[entry], 0) + 1
        self.assertEqual(by_count, {
            'construct': 7, 'destroy': 7, 'stage_calendar': 7, 'collect_clubs': 7, 'configure': 7, 'new_season': 7,
            'advance_stage': 7, 'create_playoff_stages': 7, 'club_event': 7, 'preset_fixtures': 7, 'describe_fixture': 5,
            'result_points': 5, 'daily_update': 2, 'sort_clubs': 2, 'load_extra': 2, 'save_extra': 2, 'prepare_moves': 2,
            'rank_pass_1': 1, 'rank_pass_2': 1, 'link_divisions': 1, 'news_report': 1, 'sort_pass': 1})
        self.assertEqual(set(by_count) - set(audit.VTABLE_SLOTS), set(audit.HELPER_ROLES))
        profiles = {}
        for entry in ENTRIES:
            profiles.setdefault(audit.PROFILE_OF[entry], []).append(entry)
        self.assertEqual({k: len(v) for k, v in profiles.items()},
                         {'serie_a': 19, 'serie_b': 14, 'serie_c1a': 13, 'serie_c1b': 13, 'serie_c2a': 12, 'serie_c2b': 12, 'serie_c2c': 12})
        # Every shape group lies within one role (a copy of a routine is the same routine of another module, or of the same).
        for group in SHAPES:
            self.assertEqual(len({audit.ROLE[e] for e in group}), 1, [hex(e) for e in group])
        # The units the generator and tools use.
        self.assertEqual(audit.module_of(0x105649b0), 'C2C')
        self.assertEqual(audit.module_of(0x1054eeb0), 'C1A')
        self.assertIsNone(audit.module_of(0x10569fe0))

    def test_the_seven_vtables_decoded_from_the_export_match_the_role_map(self):
        segment = dict(self.segments)[DATA_BASE]
        report = self.vtable_report(segment)
        for key, name, profile, vtable, word_address, pool_slot, pool in audit.MODULES:
            # The vtable is held by one TOC word, loaded by the module's constructor and destroy only.
            slot = word_address - TOC
            self.assertEqual(self.word(word_address), vtable, key)
            self.assertEqual(SLOT_LOADS[slot][0], 2)
            self.assertEqual({self.entry_of(a) for a in self.loads(slot)},
                             set(audit.BY_ROLE[(key, 'construct')] + audit.BY_ROLE[(key, 'destroy')]), key)
            expected = audit.expected_vtable_entries(key)
            self.assertEqual(report[key], expected, key)
            # The brief's table: the slots each module names (the C modules name 9 or 8, A 10).
            self.assertEqual(len(expected), {'A': 10, 'B': 9, 'C1A': 9, 'C1B': 9, 'C2A': 8, 'C2B': 8, 'C2C': 8}[key], key)
            # The constructors are named by no vtable word and no descriptor.
            ctor, = audit.BY_ROLE[(key, 'construct')]
            self.assertNotIn(ctor, report[key].values())
        # Every slot the roles pin is in the vtable it names; a slot of another module's entry in this one is a failure.
        self.assertEqual(sum(len(v) for v in report.values()), 61)
        self.assertEqual({r for r, s in audit.VTABLE_SLOTS.items() if s is not None} | {'construct'}, set(audit.VTABLE_SLOTS))
        # Negative controls: a descriptor word redirected to another module's routine, or a role moved to another slot, disagrees.
        mutant = bytearray(segment)
        a_vtable = audit.MODULES[0][3]
        slot_0x10 = struct.unpack('>I', segment[a_vtable + 0x10 - DATA_BASE:a_vtable + 0x14 - DATA_BASE])[0]
        other = struct.unpack('>I', segment[audit.MODULES[1][3] + 0x10 - DATA_BASE:audit.MODULES[1][3] + 0x14 - DATA_BASE])[0]
        self.assertNotEqual(slot_0x10, other)
        mutant[a_vtable + 0x10 - DATA_BASE:a_vtable + 0x14 - DATA_BASE] = struct.pack('>I', other)
        self.assertNotEqual(self.vtable_report(bytes(mutant))['A'], audit.expected_vtable_entries('A'))
        with mock.patch.dict(audit.ROLE, {0x10542d70: 'advance_stage', 0x105431e0: 'new_season'}):
            self.assertNotEqual(report['A'], audit.expected_vtable_entries('A'))
        with mock.patch.dict(audit.VTABLE_SLOTS, {'new_season': 0x14}):
            self.assertNotEqual(report['B'], audit.expected_vtable_entries('B'))

    def test_module_bounds_are_the_pools_assertion_lines_slots_descriptors_and_neighbours(self):
        for key, name, profile, vtable, word_address, pool_slot, pool in audit.MODULES:
            self.assertEqual(self.word(TOC + pool_slot), pool, key)
            text = name.encode() + b'\0v%s %s.%s %d\0Error\0'
            self.assertEqual(self.original_bytes(pool, len(text)), text, key)
            first = audit.BY_ROLE[(key, 'construct')][0]
            self.assertEqual(self.entry_of(self.loads(pool_slot)[0]), first, key)
            # The pool's users all lie in this module's routines.
            self.assertTrue(all(audit.module_of(a) == key for a in self.loads(pool_slot)), key)
            # Assertion lines: rise with the address, start low at the constructor, in routines of the module.
            sites = ASSERT_LINES[key]
            self.assertEqual(sites, tuple(self.assertion_sites(audit.BY_ROLE[(key, 'construct')][0],
                                                               audit.END[audit.BY_ROLE[(key, 'preset_fixtures')][0]])), key)
            lines = [line for _, line in sites]
            self.assertEqual(lines, sorted(set(lines)), key)
            self.assertLess(lines[0], 90)
            self.assertTrue(all(audit.module_of(a) == key for a, _ in sites), key)
        # Every sprintf of the span is one of them (122), and each is a routine's own.
        every = self.assertion_sites(*audit.MODULE)
        self.assertEqual(len(every), 122)
        self.assertEqual(every, sorted(site for sites in ASSERT_LINES.values() for site in sites))
        # The slot blocks.
        for slot, (count, first, last) in SLOT_LOADS.items():
            found = self.loads(slot)
            self.assertEqual((len(found), found[0], found[-1]), (count, first, last), hex(slot))
            self.assertTrue(all(audit.MODULE[0] <= a < audit.MODULE[1] and self.entry_of(a) for a in found), hex(slot))
        for slot, load in CELL_LOADS.items():
            self.assertEqual(self.loads(slot), [load], hex(slot))
        self.assertEqual({audit.module_of(load) for load in CELL_LOADS.values()}, {'C1A', 'C1B', 'C2A', 'C2B', 'C2C'})
        # The neighbours: the previous module's last routine is HOL_PRM's vtable slot +0x70, its pool and vtable words are
        # loaded by it alone; the next module's slots are loaded from its own first load on.
        for (vtable_slot, vtable, pool_slot, name, edge), side in ((PREVIOUS, 'previous'), (NEXT, 'next')):
            self.assertEqual(self.word(TOC + vtable_slot), vtable)
            self.assertEqual(self.original_bytes(self.word(TOC + pool_slot), len(name)), name)
            for slot in (vtable_slot, pool_slot):
                found = self.loads(slot)
                self.assertFalse(any(audit.MODULE[0] <= a < audit.MODULE[1] for a in found), side)
            pool_loads = self.loads(pool_slot)
            self.assertEqual(max(pool_loads) if side == 'previous' else min(pool_loads), edge)
        self.assertLess(max(self.loads(PREVIOUS[2])), audit.MODULE[0])
        self.assertGreater(min(self.loads(NEXT[2])), audit.MODULE[1])
        self.assertEqual(self.word(self.word(PREVIOUS[1] + 0x70)), audit.PREVIOUS_LAST)
        # The first routine and the last are routine starts and ends; the word after the span's last is zero, and the next
        # module starts at its constructor.
        self.assertEqual(self.by_address[0x105413d0]['assembly'], 'mfspr r0,LR')
        self.assertEqual(self.by_address[0x10569fd8]['assembly'], 'blr')
        self.assertEqual(self.word(0x10569fdc), 0)
        self.assertEqual(self.by_address[audit.NEXT_FIRST]['assembly'], 'mfspr r0,LR')

    def test_all_incoming_edges_are_calls_of_entries_and_no_external_fallthrough(self):
        with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
            calls = [(address, target) for address, target in db.execute(
                "SELECT i.address,f.value FROM instructions i,json_each(i.body,'$.flows') f "
                "WHERE f.value>=? AND f.value<? AND json_extract(i.body,'$.flow')='UNCONDITIONAL_CALL'", audit.MODULE)]
            others = list(db.execute(
                "SELECT i.address,f.value FROM instructions i,json_each(i.body,'$.flows') f "
                "WHERE f.value>=? AND f.value<? AND json_extract(i.body,'$.flow')<>'UNCONDITIONAL_CALL' AND (i.address<? OR i.address>=?)",
                (*audit.MODULE, *audit.MODULE)))
            fallthroughs = list(db.execute(
                "SELECT address FROM instructions WHERE json_extract(body,'$.fallthrough')>=? "
                "AND json_extract(body,'$.fallthrough')<? AND (address<? OR address>=?)", (*audit.MODULE, *audit.MODULE)))
        # Every call into the span targets an entry; the only callers outside are SETUP.CPP's seven; nothing else (a jump from
        # outside, a fallthrough) enters.
        self.assertTrue(all(target in ENTRIES for _, target in calls))
        self.assertEqual(sorted((a, t) for a, t in calls if not audit.MODULE[0] <= a < audit.MODULE[1]), sorted(INCOMING.items()))
        self.assertEqual(others, [])
        self.assertEqual(fallthroughs, [])
        inside = {}
        for address, target in calls:
            if audit.MODULE[0] <= address < audit.MODULE[1]:
                inside.setdefault(target, set()).add(self.entry_of(address))
        self.assertEqual({t: tuple(sorted(c)) for t, c in inside.items() if t not in INCOMING.values()}, CALLERS)
        self.assertEqual(sum(1 for a, _ in calls if audit.MODULE[0] <= a < audit.MODULE[1]), 34)
        # Callers stay inside their module: a helper is never called across modules.
        for target, callers in CALLERS.items():
            self.assertEqual({audit.module_of(c) for c in callers}, {audit.module_of(target)}, hex(target))

    def test_no_tail_calls_no_jump_tables_and_no_symbols(self):
        cross = set()
        for start, end in audit.ROUTINES:
            for record in self.records:
                if not start <= record['address'] < end:
                    continue
                targets = record['flows'] + ([record['fallthrough']] if record.get('fallthrough') is not None else [])
                self.assertNotIn('COMPUTED', record['flow'], hex(record['address']))
                self.assertNotIn(record['assembly'], ('bctr', 'bctrl'), hex(record['address']))
                for target in targets:
                    if not start <= target < end:
                        # No tail call and no branch out of a routine: only calls leave it.
                        self.assertEqual(record['flow'], 'UNCONDITIONAL_CALL', hex(record['address']))
                        if audit.MODULE[0] <= target < audit.MODULE[1]:
                            cross.add(target)
        self.assertEqual(cross, set(CALLERS))
        self.assertEqual([s for s in self.program['symbols'] if audit.MODULE[0] <= s['address'] < audit.PRESET_CALLBACK[1]], [])

    def test_every_entry_is_called_or_named_by_a_descriptor(self):
        described = set()
        code_end = self.segments[0][0] + len(self.segments[0][1])
        found = {}
        for base, contents in self.segments:
            for offset in range(0, len(contents) - 3, 4):
                target = int.from_bytes(contents[offset:offset + 4], 'big')
                if (target in ENTRIES or target == audit.PRESET_CALLBACK[0]) and base + offset >= code_end:
                    found[base + offset] = target
        # Pointers into the span from data: the 61 descriptors of virtual entries (code word, then the TOC) and the shared
        # callback's, in the descriptor run; nothing else.
        self.assertEqual(sorted(found.values()), sorted([e for e in ENTRIES if audit.ROLE[e] in DESCRIBED_ROLES]
                                                        + [audit.PRESET_CALLBACK[0]]))
        for address, code in found.items():
            self.assertEqual(self.word(address + 4), TOC)
            self.assertTrue(0x108baeec <= address <= 0x108bb0d4, hex(address))
            described.add(code)
        for entry in ENTRIES:
            self.assertTrue(entry in INCOMING.values() or entry in CALLERS or entry in described, hex(entry))
        self.assertEqual(self.word(audit.PRESET_CALLBACK[2]), audit.PRESET_CALLBACK[0])
        # The descriptor run is consecutive (8 bytes each) from the callback's to the last module's.
        run = sorted(found)
        self.assertEqual(run[0], audit.PRESET_CALLBACK[2])
        self.assertEqual([b - a for a, b in zip(run, run[1:])], [8] * (len(run) - 1))

    def test_the_shared_callback_is_only_reached_through_its_slot_by_preset_fixtures(self):
        entry, end, descriptor, slot = audit.PRESET_CALLBACK
        self.assertEqual(self.word(TOC + slot), descriptor)
        self.assertEqual(self.entry_of(entry), None)
        body = [self.by_address[a]['assembly'] for a in range(entry, end, 4)]
        self.assertEqual(len(body), 12)
        self.assertEqual(body[4:6], ['stwu r1,-0x40(r1)', 'bl 0x10715880'])
        self.assertEqual(body[-1], 'blr')
        self.assertEqual({self.entry_of(a) for a in self.loads(slot)}, {e for e in ENTRIES if audit.ROLE[e] == 'preset_fixtures'})
        # No call reaches it, and the descriptor is named by no vtable.
        with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
            self.assertEqual(list(db.execute("SELECT i.address FROM instructions i,json_each(i.body,'$.flows') f WHERE f.value=?", (entry,))), [])
        self.assertNotIn(entry, [c for k in audit.MODULE_KEYS for c in self.vtable_report(dict(self.segments)[DATA_BASE])[k].values()])
        self.assertNotIn(entry, audit.LEAGUE_ENGINE_HOOKED)

    def test_every_instruction_and_unreachable_word_accounted(self):
        addresses = set()
        for start, end in audit.ROUTINES:
            records = [r for r in self.records if start <= r['address'] < end]
            self.assertEqual([r['address'] for r in records], [a for a in range(start, end, 4) if a not in audit.UNREACHABLE])
            self.assertEqual(records[-1]['assembly'], 'blr')
            addresses.update(range(start, end, 4))
        self.assertEqual(len(audit.UNREACHABLE), 34)
        for address in audit.UNREACHABLE:
            self.assertIn(address, addresses)
            self.assertEqual(self.word(address), audit.UNREACHABLE_WORD)
            self.assertEqual(self.by_address[address - 4]['flow'], 'UNCONDITIONAL_JUMP', hex(address))
        # Between routines only zero padding, but for the shared callback's 12 instructions; nothing else in the span.
        callback = set(range(audit.PRESET_CALLBACK[0], audit.PRESET_CALLBACK[1], 4))
        for address in set(range(*audit.MODULE, 4)) - addresses - callback:
            self.assertEqual(self.word(address), 0, hex(address))
            self.assertNotIn(address, self.by_address, hex(address))
        self.assertEqual(sorted(callback & addresses), [])
        self.assertTrue(callback <= set(self.by_address))

    def test_production_ownership_is_asserted_and_the_hook_checks_fail_when_they_should(self):
        from compile_recomp import OWNER_REPLACEMENTS, SEMANTIC_REPLACEMENTS, generate_page
        self.assertTrue(audit.COMPLETE)
        listed = audit.rewritten(drafts=True)
        pinned = {a: (b, d) for a, b, _, d in CONTRACTS + ENGLISH_CONTRACTS}
        for entry, end, expected in listed:
            self.assertEqual(pinned[entry], (end, expected))
        self.assertEqual({entry for entry, _, _ in listed}, ROUTED | DRAFTS | ENGLISH_ROUTED | ENGLISH_DRAFTS)
        self.assertEqual({entry for entry, _, _ in audit.rewritten()}, ROUTED | ENGLISH_ROUTED)
        # The old English modules are gone: every English entry is the engine's.
        self.assertEqual(audit.OWNED_ELSEWHERE, frozenset())
        self.assertEqual(set(audit.LEAGUE_ENGINE_HOOKED), ROUTED | DRAFTS | ENGLISH_ROUTED)
        for entry in ENGLISH_ENTRIES:
            owners = [owner for at, owner in OWNER_REPLACEMENTS if at == entry]
            self.assertEqual(owners, [audit.OWNER], hex(entry))
        for entry in ENTRIES + (audit.PRESET_CALLBACK[0],):
            owners = [owner for at, owner in OWNER_REPLACEMENTS if at == entry]
            self.assertEqual(owners, [audit.OWNER] if entry in ROUTED | DRAFTS else [], hex(entry))
            self.assertEqual([o for at, o in SEMANTIC_REPLACEMENTS if at == entry], [], hex(entry))
        with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
            audit.require_league_engine_index(db, complete=False)
            # The completeness check fails while any entry is unlisted.
            with mock.patch.object(audit, 'COMPLETE', True):
                if ROUTED != set(ENTRIES):
                    with self.assertRaisesRegex(ValueError, 'require all 95'):
                        audit.require_league_engine_index(db)
        selected = set(self.by_address)
        for page in sorted({entry >> 12 for entry in ENTRIES}):
            part = [r for r in self.records if r['address'] >> 12 == page]
            normal = generate_page(page, part, selected, userops=self.program['userops'])
            audit.require_league_engine_hooks(page, part, normal)
            for entry in [e for e in ENTRIES if e >> 12 == page]:
                hook = audit.league_engine_hook(entry)
                step = f's.step(0x{entry:x});'
                fragment = normal.split(f'i_{entry:x}:', 1)[-1].split(f'i_{entry + 4:x}:', 1)[0]
                if entry not in ROUTED | DRAFTS:
                    self.assertNotIn(hook, normal)
                    self.assertIn(step, normal, hex(entry))
                    # An unrouted entry given a hook is rejected.
                    with self.assertRaisesRegex(ValueError, 'Unexpected'):
                        audit.require_league_engine_hooks(page, part, normal.replace(step, hook + '\n' + step, 1))
                    # A hooked entry (simulated) without its hook, or with it misplaced, is rejected.
                    with mock.patch.object(audit, 'LEAGUE_ENGINE_HOOKED', audit.LEAGUE_ENGINE_HOOKED + (entry,)):
                        with self.assertRaisesRegex(ValueError, 'Missing or misplaced'):
                            audit.require_league_engine_hooks(page, part, normal)
                    continue
                self.assertEqual(normal.count(hook), 1)
                self.assertLess(fragment.index(hook), fragment.index(step))
                moved = normal.replace(hook, '').replace(step, step + '\n' + hook, 1)
                for broken in (normal.replace(hook, ''), normal.replace(hook, hook + '\n' + hook), moved):
                    with self.assertRaisesRegex(ValueError, 'Missing or misplaced'):
                        audit.require_league_engine_hooks(page, part, broken)

    def test_the_english_leagues_entries_digests_vtables_and_hooks(self):
        self.assertEqual(audit.ENGLISH_ROUTINES, tuple((a, b) for a, b, _, _ in ENGLISH_CONTRACTS))
        self.assertEqual(sum(count for _, _, count, _ in ENGLISH_CONTRACTS), 5232 + 3155 + 5241)
        with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
            for start, end, count, expected in ENGLISH_CONTRACTS:
                body = routine_records(db, start, end)
                self.assertEqual(len(body), count, hex(start))
                self.assertEqual(digest(body), expected, hex(start))
                self.assertEqual([r['address'] for r in body], [a for a in range(start, end, 4) if a not in audit.ENGLISH_UNREACHABLE])
            # Every instruction of each module's span is one of its routines' (the rest is padding).
            span = [r for start, end in audit.ENGLISH_SPANS.values() for r in routine_records(db, start, end)]
        self.assertEqual(len(span), 5232 + 3155 + 5241)
        # The two vtables, decoded from the export: every slot that names a routine of the span is the role's.
        with open(EXPORT / 'segment-1.bin', 'rb') as f:
            segment = f.read()
        for key, (word_address, vtable) in ENGLISH_VTABLES.items():
            self.assertEqual(self.word(word_address), vtable, key)
            slots = audit.vtable_slots(segment, DATA_BASE, vtable)
            own = {slot: target for slot, target in slots.items() if target and audit.english_module_of(target) == key}
            expected = {audit.VTABLE_SLOTS[role]: entry for entry, _, role in audit.ENGLISH_ROUTINES_WITH_ROLES
                        if audit.english_module_of(entry) == key and audit.VTABLE_SLOTS.get(role) is not None}
            self.assertEqual(own, expected, key)
        with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
            audit.require_league_engine_index(db)
            # Every English entry is routed: the family is required complete (COMPLETE) and passes.
            self.assertIn('england', audit.COMPLETE)
            audit.require_league_engine_index(db, complete={'england'})
        # Every English page carries the engine's hooks.
        from compile_recomp import generate_page
        selected = set(self.by_address)
        for page in sorted({entry >> 12 for entry in ENGLISH_ENTRIES}):
            with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
                part = routine_records(db, page << 12, (page + 1) << 12)
            normal = generate_page(page, part, selected, userops=self.program['userops'])
            audit.require_league_engine_hooks(page, part, normal)
            for entry in [e for e in ENGLISH_ENTRIES if e >> 12 == page]:
                self.assertEqual(normal.count(audit.league_engine_hook(entry)), 1, hex(entry))

    def test_missing_export_stale_digest_and_bad_lines_are_failures(self):
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaisesRegex(RuntimeError, 'cannot be certified'):
                require_export(Path(directory))
            candidate = Path(directory) / 'routines.inc'
            start, end, _, pinned = CONTRACTS[34]
            line = f'LEAGUE_ENGINE_DRAFT(0x{start:x}, 0x{end:x}, R3, "{pinned}", [](Cpu&) {{}})\n'
            candidate.write_text(line)
            self.assertEqual(audit.rewritten(candidate), [])
            self.assertEqual(audit.rewritten(candidate, drafts=True), [(start, end, pinned)])
            with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
                audit.require_league_engine_index(db, candidate, complete=False)
                candidate.write_text(line.replace(pinned, '0000000000000000'))
                with self.assertRaisesRegex(ValueError, 'changed in the export'):
                    audit.require_league_engine_index(db, candidate, complete=False)
            with closing(sqlite3.connect(':memory:')) as db:
                db.execute('CREATE TABLE instructions(address INTEGER PRIMARY KEY, body TEXT NOT NULL)')
                candidate.write_text(line)
                with self.assertRaisesRegex(ValueError, 'Missing Italian series instructions'):
                    audit.require_league_engine_index(db, candidate, complete=False)
            candidate.write_text(line + line)
            with self.assertRaisesRegex(ValueError, 'listed twice'):
                audit.rewritten(candidate, drafts=True)
            candidate.write_text(line.replace(f'0x{end:x}', f'0x{end + 4:x}'))
            with self.assertRaisesRegex(ValueError, 'is not a routine'):
                audit.rewritten(candidate, drafts=True)
            candidate.write_text(line.replace('DRAFT', 'ROUTINE'))
            self.assertEqual(audit.rewritten(candidate), [(start, end, pinned)])
            with closing(sqlite3.connect(EXPORT / 'instructions.sqlite')) as db:
                with self.assertRaisesRegex(ValueError, 'require all 95'):
                    audit.require_league_engine_index(db, candidate, complete=True)
            # A block's own .inc, included from the main list, is read too.
            block = Path(directory) / 'league_engine_routines_block.inc'
            block.write_text(line)
            candidate.write_text('#include "league_engine_routines_block.inc"\n')
            self.assertEqual(audit.rewritten(candidate, drafts=True), [(start, end, pinned)])

    def test_the_adapter_includes_the_routine_list_and_the_list_has_only_known_lines(self):
        adapter = (ROOT / 'native/league_engine_adapter.cpp').read_text()
        self.assertIn('#include "league_engine_routines.inc"', adapter)
        self.assertIn('try_modern_league_engine', adapter)
        text = audit.routine_lines()
        lines = [l for l in text.splitlines() if l.strip() and not l.lstrip().startswith(('//', '#include', '/*', '*'))]
        for l in lines:
            self.assertRegex(l, r'LEAGUE_ENGINE_(ROUTINE|DRAFT)\(', l)

    def test_the_checkers_role_table_is_the_audits(self):
        table = (ROOT / 'native/league_engine_checks_roles.inc').read_text()
        self.assertEqual(table, audit.role_table())
        self.assertEqual(len(table.splitlines()), 95 + 48)
        self.assertIn('{english_second, Role::result_points, 0x1052f190, 0x1052f2f4},', table)
        self.assertIn('{serie_c2c, Role::preset_fixtures, 0x105669c0, 0x10569fdc},', table)

    def test_the_audit_lists_its_entries_and_refuses_without_the_export(self):
        import subprocess
        import sys
        listed = subprocess.run([sys.executable, str(ROOT / 'tools/league_engine_audit.py'), '--entries'], capture_output=True,
                                text=True, check=True).stdout.split()
        self.assertEqual([int(e, 16) for e in listed], list(ENTRIES + ENGLISH_ENTRIES))
        with tempfile.TemporaryDirectory() as directory:
            run = subprocess.run([sys.executable, str(ROOT / 'tools/league_engine_audit.py'), '--export', directory],
                                 capture_output=True, text=True)
            self.assertNotEqual(run.returncode, 0)
            self.assertIn('not a pass', run.stderr)


if __name__ == '__main__':
    unittest.main()
