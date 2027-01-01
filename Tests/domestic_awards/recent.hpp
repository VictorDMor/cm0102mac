// Exercise every first match, a complete miss and each optional slot
// with the lower divisions enabled and disabled.
void team(Word entry, Rewrite fn, std::initializer_list<Word> positions, unsigned extra = 0) {
    const auto service = [](State& state, Word target, unsigned i) {
        Cpu c(state);
        require(target == 0x10446510 && i == 1 && c.r(3) == group && c.r(4) == 14 && c.r(5) == candidate,
                "Team of the week competition");
        c.put32(output, candidate);
        return 0x73u;
    };
    auto s = input(entry);
    Cpu c(*s);
    Word index = 0;
    for (auto position : positions) {
        c.put32(awards + position * 4, candidate);
        for (auto flag : {0xfb, 0x04}) {
            c.put8(nation + 0x120, flag);
            auto actual = suite.compare(*s, fn, {.reply = service, .repeat_unobserved = true});
            const bool eligible = index < positions.size() - extra || (flag & 4);
            require(Cpu(*actual).u32(output) == (eligible ? candidate : 0), "Weekly award slot");
        }
        c.put32(awards + position * 4, 0);
        ++index;
    }
    suite.compare(*s, fn, {.repeat_unobserved = true});
    auto live = suite.compare(*s, fn, {.reply = service, .change = replace(group + 4, awards + *positions.begin() * 4, candidate)});
    require(Cpu(*live).u32(output) == candidate, "Fresh award pointer");
    c.put32(awards + *positions.begin() * 4, candidate);
    suite.compare(*s, fn, {.stop_at = 1});
    c.put32(candidate + 12, missing);
    suite.compare(*s, fn, {.fault = true});
}

void collect(Word entry, Rewrite fn) {
    auto s = input(entry);
    auto filter = [](Word result) -> Reply {
        return [=](State& state, Word target, unsigned i) {
            Cpu c(state);
            if (i == 1) {
                require(target == 0x104646d0 && c.r(3) == 14, "Competition filter");
                return result;
            }
            require(target == 0x10444550 && i == 2 && c.r(3) == group && c.r(4) == candidate && c.r(5) == file,
                    "Forward eligible match");
            c.put32(output, 1);
            return 13u;
        };
    };
    for (Word test : {0x100u, 1u, 0x80u}) {
        auto actual = suite.compare(*s, fn, {.reply = filter(test), .repeat_unobserved = true});
        require(Cpu(*actual).u32(output) == bool(test & 255), "Result is a byte");
    }
    for (unsigned i : {1, 2}) suite.compare(*s, fn, {.reply = filter(1), .stop_at = i});
    Cpu(*s).put32(competition, 0);
    suite.compare(*s, fn, {.reply = filter(1), .change = replace(candidate + 20, competition, 14)});
    Cpu(*s).put32(candidate + 20, missing);
    suite.compare(*s, fn, {.fault = true});
}

void recentChecks() {
    team(0x10435b40, owner::recent<owner::argentinaTeam>, {0, 1});
    team(0x1043a7e0, owner::recent<owner::belgiumTeam>, {2, 6, 9});
    team(0x1043c8a0, owner::recent<owner::brazilTeam>, {0, 5, 10, 14, 18, 22, 26, 30, 34, 38, 42, 46, 50, 54});
    team(0x1043d100, owner::recent<owner::denmarkTeam>, {1, 4, 7});
    team(0x1043e530, owner::recent<owner::englandTeam>, {2, 8, 14, 20, 26}, 1);
    team(0x1043f2f0, owner::recent<owner::franceTeam>, {6, 11, 16});
    team(0x1043fdf0, owner::recent<owner::germanyTeam>, {6, 10});
    team(0x104405d0, owner::recent<owner::hollandTeam>, {3, 7});
    team(0x10442200, owner::recent<owner::italyTeam>, {0, 10, 15, 20, 25, 30, 35}, 3);
    team(0x104428d0, owner::recent<owner::japanTeam>, {4, 6});
    team(0x10447aa0, owner::recent<owner::norwayTeam>, {5, 8});
    team(0x10448350, owner::recent<owner::portugalTeam>, {0, 6});
    team(0x104496b0, owner::recent<owner::scotlandTeam>, {3, 9, 15, 21});
    team(0x10449d90, owner::recent<owner::spainTeam>, {2, 5});
    team(0x1044a580, owner::recent<owner::swedenTeam>, {7, 9});
    team(0x106ae840, owner::recent<owner::australiaTeam>, {0});
    team(0x106aef00, owner::recent<owner::croatiaTeam>, {0, 3, 6});
    team(0x106afa20, owner::recent<owner::finlandTeam>, {8, 13});
    team(0x106b0180, owner::recent<owner::greeceTeam>, {2, 6});
    team(0x106b0ee0, owner::recent<owner::irelandTeam>, {4, 11});
    team(0x106b19c0, owner::recent<owner::northernIrelandTeam>, {1, 7});
    team(0x106b22c0, owner::recent<owner::oldFinlandTeam>, {7, 10});
    team(0x106b2ce0, owner::recent<owner::oldFranceTeam>, {6, 10});
    team(0x106b3f70, owner::recent<owner::oldIrelandTeam>, {3, 10});
    team(0x106b4790, owner::recent<owner::polandTeam>, {0, 5});
    team(0x106b4d50, owner::recent<owner::russiaTeam>, {1, 4});
    team(0x106b53d0, owner::recent<owner::turkeyTeam>, {2, 4});
    team(0x106b5af0, owner::recent<owner::walesTeam>, {0});
    suite.compare(*input(0x10435b90), owner::noMonthlyAwards, {.repeat_unobserved = true});
    collect(0x10435ab0, owner::collect<0x10435ab0>);
    collect(0x1043bdb0, owner::collect<0x1043bdb0>);
    collect(0x1043ded0, owner::collect<0x1043ded0>);
    collect(0x1043fa50, owner::collect<0x1043fa50>);
    collect(0x104426d0, owner::collect<0x104426d0>);
    collect(0x10447700, owner::collect<0x10447700>);
    collect(0x10448080, owner::collect<0x10448080>);
    collect(0x10448f20, owner::collect<0x10448f20>);
    collect(0x10449b40, owner::collect<0x10449b40>);
    collect(0x1044a2c0, owner::collect<0x1044a2c0>);
    collect(0x1044c540, owner::collect<0x1044c540>);
    collect(0x106ae530, owner::collect<0x106ae530>);
    collect(0x106af650, owner::collect<0x106af650>);
    collect(0x106b0a40, owner::collect<0x106b0a40>);
    collect(0x106b15d0, owner::collect<0x106b15d0>);
    collect(0x106b1ff0, owner::collect<0x106b1ff0>);
    collect(0x106b3af0, owner::collect<0x106b3af0>);
    collect(0x106b4bd0, owner::collect<0x106b4bd0>);
    collect(0x106b5230, owner::collect<0x106b5230>);
    collect(0x106b5860, owner::collect<0x106b5860>);
}
