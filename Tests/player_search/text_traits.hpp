namespace text_traits {
using namespace owner;
constexpr Word destination = fixture + 0x6000;
Word format(State& s, Word target, unsigned index) {
    require(target == 0x10727890, "Format a scouting phrase");
    Cpu c(s);
    c.put32(c.r(3), c.r(4));
    c.put8(c.r(3) + 4, 0);
    return index + 20;
}

void check() {
    auto s = input(0x102ff590);
    Cpu c(*s);
    c.put32(toc - 0x5078, constants);
    c.set({{3, 1}, {4, 2}, {5, 6250}, {6, 24}, {7, 0}, {8, staff}, {9, staff + 64}});
    runCase(*s, formatTraits, format);
    c.set(7, destination);
    auto exercise = [&](Word positive, Word negative, Word level, Word age) {
        c.set({{3, positive}, {4, negative}, {5, level}, {6, age}});
        auto out = runCase(*s, formatTraits, format);
        return Cpu(*out).u32(destination);
    };
    for (Word m : {0u, 1u, 2u, 4u, 8u, 16u, 32u, 64u, 128u, 256u, 512u, 1024u, 2048u, 4096u,
                   8192u, 0x8000u, 0xffffffffu}) {
        exercise(m, 0, 0, 20);
        exercise(0, m, 2500, 21);
    }
    for (Word level : {3249, 3250, 6249, 6250, 0x8000}) for (Word age : {20, 21, 22, 23, 25, 26}) {
        exercise(0, 2, level, age);
        exercise(0x121, 0x7e, level, age);
    }
    require(exercise(0x101, 0, 0, 32) == constants + 0x5355, "Description and strengths");
    require(exercise(1, 8, 0, 32) == constants + 0x55d8, "Strengths and concerns");
    require(exercise(0x200, 8, 0, 32) == constants + 0x56b2, "Description and concerns");
    exercise(0, 4, 0, 20);
    exercise(0x400, 24, 0, 26);
    exercise(3, 2, 0, 25);
    exercise(0x120, 3, 0, 23);
    exercise(0xffff, 0xffff, 2200, 22);
    suite.compare(*s, formatTraits, {.reply = format, .change = replace(toc - 0x5078, stack - 16, 0xff112233)});
    c.set({{3, 0}, {4, 0}, {7, missing}});
    suite.compare(*s, formatTraits, {.reply = format, .fault = true});
}
} // namespace text_traits
