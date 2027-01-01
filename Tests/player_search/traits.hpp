namespace traits {
using namespace owner;
constexpr Word scout = staff + 112, data = staff + 512, coach = staff + 800, positive = cells + 64,
               negative = positive + 2, ratings = fixture + 0xa000;

void setup(Cpu& c) {
    c.put32(toc - 0x7b80, cells + 72);
    c.put32(toc - 0x7b9c, cells + 76);
    c.put32(cells + 76, ratings);
    c.put_f64(constants + 232, 1.5);
    c.put32(staff, 0);
    c.put32(scout, 7);
    c.put32(staff + 20, data);
    c.put32(scout + 28, coach);
    c.put32(scout + 36, clubs);
    c.put32(staff + 36, clubs + 584);
    c.put16(staff + 92, 24);
    c.put8(coach + 57, 15);
}

Reply assessment(Word known, Word days, Word rating) {
    return [=](State& state, Word pc, unsigned) -> Word {
        if (pc == 0x100cdef0) return known;
        if (pc == 0x10718130) return days;
        if (pc == 0x100d2f50) return rating;
        require(pc == 0x10775540, "Trait assessment dependency");
        return std::abs(Int(Cpu(state).r(3)));
    };
}

void assess() {
    auto s = input(0x102ff390);
    Cpu c(*s);
    setup(c);
    c.set({{3, 0}, {4, staff}, {5, 19}});
    runCase(*s, noticesTrait);
    c.set(3, scout);
    c.put32(scout + 28, 0);
    runCase(*s, noticesTrait);
    setup(c);
    for (Word age : {16, 22, 35, 0xff}) {
        c.put16(staff + 92, age);
        for (Word trait : {1, 19, 255}) {
            c.set(5, trait);
            runCase(*s, noticesTrait, assessment(5000, 150, 15));
        }
    }
    c.put32(staff + 36, clubs);
    for (Word known : {2000, 5001, 12000, 65535}) {
        for (Word days : {150, 151, 301}) runCase(*s, noticesTrait, assessment(known, days, 10));
    }
    runCase(*s, noticesTrait, [](State&, Word target, unsigned n) {
        if (target == 0x10718130) return n == 2 ? 151 : 150;
        return 3;
    });
    suite.compare(*s, noticesTrait, {.reply = assessment(2000, 151, 8),
                                    .change = replace(staff + 36, staff, 0x80000000)});
    c.put32(scout + 28, missing);
    suite.compare(*s, noticesTrait, {.reply = assessment(2000, 151, 8), .fault = true});
}

void prepare(Cpu& c, Word skill) {
    setup(c);
    c.set({{3, staff}, {4, scout}, {5, positive}, {6, negative}});
    for (Word field : {32, 33, 34, 41, 47, 56, 68}) c.put8(data + field, skill);
    for (Word field : {100, 101, 102, 103, 105}) c.put8(staff + field, skill);
    c.put8(data + 15, 0);
    c.put8(ratings + 12, 2);
    c.put16(clubs + 492, 4749);
    c.put16(positive, 0xffff);
    c.put16(negative, 0xffff);
}

Reply verdict(Word answer, Word ability = 27) {
    return [=](State&, Word target, unsigned) {
        if (target == 0x100d2a80) return ability;
        return target == 0x102ff390 ? answer : 0;
    };
}

// On the two flagged paths, changing only staff byte 100 changes what
// the original judging routine is asked to assess. Keep the other two
// attributes and the underlying assessment inputs fixed.
void sharedInput(State& s) {
    Cpu c(s);
    for (Word value : {1, 19}) {
        prepare(c, 10);
        c.put8(data + 68, 19);
        c.put8(staff + 103, 19);
        c.put8(staff + 100, value);
        const Reply judge = [=](State& current, Word target, unsigned) {
            if (target != 0x102ff390) return target == 0x100d2a80 ? 27u : 0u;
            Cpu caller(current);
            require(caller.r(5) == value, "Shared trait input");
            auto nested = clone(current);
            nested->pc = target;
            Cpu(*nested).set_lr(return_sentinel);
            auto outcome = suite.compare(*nested, noticesTrait, {.reply = assessment(5000, 0, 15)});
            return Cpu(*outcome).r(3);
        };
        auto out = runCase(s, assessTraits, judge);
        require((Cpu(*out).u16(positive) & 48) == (value == 1 ? 0 : 48), "Shared assessment effect");
    }
}

void check() {
    assess();
    auto s = input(0x102fede0);
    Cpu c(*s);
    prepare(c, 20);
    c.put32(scout + 36, 0);
    runCase(*s, assessTraits);
    prepare(c, 20);
    for (Word language : {4, 5}) runCase(*s, assessTraits, assignment::answer(language));
    c.put32(staff + 20, 0);
    runCase(*s, assessTraits, verdict(1));
    for (Word skill : {1, 20}) {
        prepare(c, skill);
        runCase(*s, assessTraits, verdict(0));
        auto out = runCase(*s, assessTraits, verdict(1));
        require(Cpu(*out).u16(positive) == (skill == 20 ? 0x17ff : 0) &&
                Cpu(*out).u16(negative) == (skill == 1 ? 0x8fe : 0), "Trait masks");
        c.put8(data + 15, 20);
        c.put16(clubs + 492, 4750);
        runCase(*s, assessTraits, verdict(1));
    }
    prepare(c, 20);
    c.put8(ratings + 12, 0);
    for (Word id : {1, 8, 29}) {
        c.put32(staff, id);
        for (Word ability : {2, 15, 28, 30, 40}) runCase(*s, assessTraits, verdict(1, ability));
    }
    prepare(c, 20);
    suite.compare(*s, assessTraits, {.reply = verdict(1), .change = replace(staff + 100, staff + 100, 1, 1)});
    c.put32(toc - 0x7b9c, missing);
    suite.compare(*s, assessTraits, {.reply = verdict(1), .fault = true});
    sharedInput(*s);
}
} // namespace traits
