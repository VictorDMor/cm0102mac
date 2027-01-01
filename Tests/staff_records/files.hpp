struct History {
    bool club = false;
    Word mask = 0;
    Word file() const { return club ? otherFile : staffFile; }
    Word pair() const { return (club ? otherIndex : staffIndex) + 3 * 8; }
    static constexpr Word kinds[]{0, 49, 50, 99, 100, 149, 150, 199, 200, 255};

    void read(bool noList = false) const {
        auto s = input(club ? 0x10386be0 : 0x10386a40);
        const auto fn = club ? owner::readClubs : owner::readStaff;
        Cpu c(*s);
        c.set(5, mask);
        c.put32(pair(), 0x3421);
        c.put32(pair() + 4, 0x4421);
        c.put32(list + 4, 0x3254);
        for (Word i = 0; i < std::size(kinds); ++i) c.put8(items + i * 64 + (club ? 8 : 12), kinds[i]);
        bool changed = false;
        auto reply = [=, this, &changed](State& state, Word target, unsigned) {
            Cpu cpu(state);
            if (target == 0x10749fd0) {
                require(cpu.r(3) == file() && cpu.r(4) == 0x3421 && cpu.r(5) == (changed ? 0x6543u : 0x4421u), "Read offset pair");
                return noList ? 0u : list;
            }
            require(cpu.r(3) == list && cpu.u32(list + 12) == 0x3254, "Rewind the result");
            const auto visited = cpu.u32(list + 16);
            if (target == 0x10738e00) {
                cpu.put32(list + 16, visited + 1);
                return visited < std::size(kinds) ? items + 64 * visited : 0u;
            }
            require(target == 0x10738e60 && visited && visited <= std::size(kinds), "Remove this event");
            cpu.put32(list + 20, cpu.u32(list + 20) | (1u << (visited - 1)));
            return 0u;
        };
        const auto result = suite.compare(*s, fn, {.reply = reply, .repeat_unobserved = true});
        Cpu out(*result);
        Word removed = 0;
        if (mask && !noList) {
            for (Word i = 0; i < std::size(kinds); ++i)
                if (kinds[i] >= 200 || !(mask & (1u << (kinds[i] / 50)))) removed |= 1u << i;
        }
        require(out.r(3) == (noList ? 0 : list) && out.u32(list + 20) == removed &&
                    out.u32(list + 16) == (mask && !noList ? 11 : 0), "History filter groups");
        if (mask != 1 || noList) return;
        for (unsigned stop : {1, 2, 6}) suite.compare(*s, fn, {.reply = reply, .stop_at = stop});
        changed = true;
        suite.compare(*s, fn, {.reply = reply, .change = replace(pair(), pair() + 4, 0x6543)});
        c.set(4, missing);
        suite.compare(*s, fn, {.fault = true, .repeat_unobserved = true});
        c.set(4, 0);
        for (unsigned stop = 0; stop <= 4; ++stop) suite.compare(*s, fn, {.reply = service, .stop_at = stop});
    }

    void write(bool detach) const {
        auto s = input(detach ? 0x10388cc0 : club ? 0x10388920 : 0x10388860);
        const auto fn = detach ? owner::detach : club ? owner::appendClub : owner::appendStaff;
        Cpu c(*s);
        bool changed = false;
        auto reply = [=, this, &changed](State& state, Word target, unsigned i) {
            if (target != 0x10748ce0 && target != 0x10749fc0) return service(state, target, i);
            Cpu cpu(state);
            require(target == (detach ? 0x10749fc0 : 0x10748ce0) && cpu.r(3) == (changed ? file() + 8 : file()) &&
                        cpu.r(4) == pair() &&
                        cpu.r(5) == pair() + 4 && (detach || cpu.r(6) == entryData), "Staff key and offset pointers");
            return Word(911);
        };
        auto result = suite.compare(*s, fn, {.reply = reply, .repeat_unobserved = true});
        require(Cpu(*result).r(3) == 911, "Linked file result");
        suite.compare(*s, fn, {.stop_at = 1});
        changed = true;
        suite.compare(*s, fn, {.reply = reply, .change = replace(person, object + (club ? 4 : 0), file() + 8)});
        changed = false;
        c.set(4, missing);
        suite.compare(*s, fn, {.fault = true, .repeat_unobserved = true});
        c.set(4, 0);
        for (unsigned stop = 1; stop <= (detach ? 5u : 4u); ++stop)
            suite.compare(*s, fn, {.reply = reply, .stop_at = stop});
        if (detach) {
            // The fatal call normally exits. Exercise the continuation
            // independently with a returning service and readable low page.
            s->memory.map(0, 16);
            c.put32(0, 3);
            suite.compare(*s, fn, {.reply = reply});
        } else {
            auto bad = suite.compare(*s, fn, {.reply = reply});
            require(!Cpu(*bad).u8(running), "Stopped after missing key");
            c.set({{4, person}, {5, 0}});
            suite.compare(*s, fn, {.reply = reply});
        }
    }
};

void histories() {
    for (bool club : {false, true}) {
        for (Word mask = 0; mask <= 16; ++mask) History{club, mask}.read();
        History{club, 1}.read(true);
        History{club}.write(false);
    }
    History{}.write(true);
}
