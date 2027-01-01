constexpr Word object = fixture + 0x1000, cells = fixture + 0x7000, constants = cells + 256,
               staff = fixture + 0x8000, clubs = fixture + 0x9000, missing = 0xf0000000;

std::unique_ptr<State> input(Word root) {
    auto state = std::make_unique<State>();
    auto& s = *state;
    s.memory.map(fixture, 0x10000);
    s.memory.map(stack - 0x2000, 0x2100);
    s.memory.map(toc - 0x8000, 0x8000);
    s.pc = root;
    s.budget = 200000;
    Cpu c(s);
    for (unsigned i = 0; i < 32; ++i) c.set(i, random());
    for (Word i = 0; i < 0x400; i += 4) c.put32(object + i, random());
    for (Word i = 0; i < 0x480; i += 4) c.put32(stack - 0x400 + i, random());
    c.set({{1, stack}, {2, toc}, {3, object}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x7be0, cells);
    c.put32(toc - 0x7be4, cells + 4);
    c.put32(toc - 0x507c, constants);
    c.put32(cells, staff);
    c.put32(cells + 4, 8);
    c.put_f64(constants + 8, 4503601774854144.0);
    return state;
}

Change replace(Word trigger, Word field, Word value, unsigned bytes = 4) {
    return [=](State& s, Effects& effects, Word at, unsigned) {
        if (effects.mutated || at != trigger) return;
        effects.mutated = true;
        if (bytes == 1) Cpu(s).put8(field, value);
        else Cpu(s).put32(field, value);
    };
}

// Stop once per continuation, including recursive calls. First compare
// the complete run with and without memory observers.
std::map<Word, std::set<Word>> stopped;
auto runCase(const State& source, Rewrite fn, const Reply& reply = {}) {
    std::vector<unsigned> interrupts;
    const auto record = [&](State& s, Word target, unsigned index) {
        if (stopped[source.pc].insert(Cpu(s).lr()).second) interrupts.push_back(index);
        require(bool(reply), "Unexpected call " + hex_address(target));
        return reply(s, target, index);
    };
    auto out = suite.compare(source, fn, {.reply = record, .mutation = true, .repeat_unobserved = true});
    for (auto index : interrupts) suite.compare(source, fn, {.reply = reply, .stop_at = index});
    return out;
}
