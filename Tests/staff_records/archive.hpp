struct ArchiveService {
    bool read;
    Word failed = 0;
    Word operator()(State& s, Word target, unsigned n) const {
        Cpu c(s);
        switch (target) {
        case 0x107475b0:
            require(c.r(3) == entryData && c.r(4) == pool + 0xedb && c.r(5) == !read &&
                        c.r(6) == 22 && c.r(7) == 4, "Open staff records");
            return failed == n ? 0 : staffFile;
        case 0x10775550: {
            require(read && c.r(3) == message, "Read version");
            auto version = c.u32(message);
            c.put32(message, version + 1);
            return version;
        }
        case 0x10747a80:
        case 0x10747cc0: {
            require(target == (read ? 0x10747a80u : 0x10747cc0u) && c.r(6) == staffFile, "Archive direction");
            const auto start = c.r(3), size = c.r(4), count = c.r(5);
            if (size == 216 || size == 220) {
                require(count == (read ? 1 : c.u32(profiles) + 16), "Manager transfer count");
            } else if (size == 8) {
                require((start == staffIndex && count == c.u32(staffCount)) ||
                        (start == otherIndex && count == c.u32(clubCount)), "Index counts");
            } else require(size == 2 && count == 1 && (start == object + 20 || start == object + 22), "Stamps");
            if (failed == n) return count - 1;
            if (read) {
                for (Word i = 0; i < size * count; ++i) c.put8(start + i, n);
            }
            c.put32(tries, c.u32(tries) + size * count);
            return count;
        }
        case 0x10747900:
            require(c.r(3) == c.sp() + 0x38 && c.u32(c.r(3)) == staffFile, "Close member by reference");
            c.put32(c.r(3), 0);
            c.put32(tries + 4, 1);
            return 0x76010000;
        default: return service(s, target, n);
        }
    }
};
void archiveChecks() {
    for (bool read : {true, false}) {
        auto s = input(read ? 0x10388e80 : 0x10389270);
        Cpu c(*s);
        const auto fn = read ? owner::load : owner::save;
        c.set(4, entryData);
        c.put32(toc - 0x7b74, active);
        c.put32(active, message);
        c.put32(message, 254000);
        c.put32(toc - 0x7b50, clubCount);
        c.put32(clubCount, 3);
        c.put32(staffCount, 5);
        c.put32(profiles, 1);
        c.put32(totals + 216, 0xdeadbeef);
        auto run = [&](Word failure = 0) {
            return suite.compare(*s, fn, {.reply = ArchiveService{read, failure}, .repeat_unobserved = true});
        };
        auto complete = run();
        Cpu o(*complete);
        require(o.u32(tries) == 220 * 17 + 8 * 8 + (read ? 0 : 4) && o.u32(tries + 4) == 1 &&
                o.r(3) == (read ? 1u : 0x76010000u), "Complete archive");
        if (read) {
            require(o.u32(totals + 212) == 0x03030303 && !o.u32(totals + 216) &&
                    o.u32(season(1) + 216) == 0x05050505 && o.u32(message) == 254017,
                    "A legacy row zeroes just the missing monthly league points");
        }
        auto stop = [&](Word failure, Word i) {
            suite.compare(*s, fn, {.reply = ArchiveService{read, failure}, .stop_at = i});
        };
        for (Word i = 1; i <= (read ? 40u : 7u); ++i) stop(0, i);
        for (Word i : read ? std::vector<Word>{1, 3, 5, 36, 37, 38, 39} : std::vector<Word>{1, 2, 3, 4, 5, 6}) {
            auto error = run(i);
            Cpu e(*error);
            require(!e.u8(running) && !e.u32(tries + 4) && (read ? !e.r(3) : e.r(3) == 0xb0000000 + i + 4),
                    "Stop at the short transfer before close");
            for (Word j = 1; j <= 4; ++j) stop(i, i + j);
        }
        suite.compare(*s, fn, {.reply = ArchiveService{read}, .change = replace(profiles, profiles, 0)});
        c.put32(profiles, Word(-16));
        c.put32(staffCount, 0);
        c.put32(clubCount, 0);
        run();
        c.put32(toc - 0x79f4, missing);
        suite.compare(*s, fn, {.reply = ArchiveService{read}, .fault = true, .repeat_unobserved = true});
    }
}
