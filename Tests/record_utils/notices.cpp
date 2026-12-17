#include "fixture.hpp"
#include "compat/record_utils/notice_io.hpp"
namespace cm::checks::record_utils {
namespace {
constexpr Word store = 0x102cb4b0, load = 0x102cb570, make_date = 0x107156b0;
struct Codec {
    Word writer, reader;
    Rewrite write, read;
    Word bad_write, bad_read;
    std::vector<Word> words;
    unsigned size;
    auto setup(bool reading, Word index, Word at = cursor) const {
        auto s = reading ? input(reader, notice, at, record) : input(writer, record, notice, at);
        guest::Cpu c(*s);
        for (unsigned i = 0; i < size; ++i) c.put8(record + i, reading ? 0x55 : 0x80 + i);
        if (at) c.put8(at, index);
        for (unsigned i = 0; i < 50; ++i) c.put32(notice + 8 + 4 * i, 0xffff8030 + i);
        return s;
    }
    void errors() const {
        fails(*input(writer, 0, notice, cursor), write, {bad_write, 0x68, 0x40});
        fails(*input(writer, record, 0, cursor), write, {bad_write + 8, 0x48, 0x38});
        const bool two_dates = words.size() == 5;
        fails(*input(reader, 0, cursor, record), read,
              {bad_read, two_dates ? 0x78u : 0x70u, two_dates ? 0x50u : 0x48u});
        fails(*input(reader, notice, cursor, 0), read,
              {bad_read + 8, two_dates ? 0x58u : 0x50u, two_dates ? 0x48u : 0x40u});
    }
    void check(bool reading, Word index) const {
        auto s = setup(reading, index);
        auto out = check_calls(suite, *s, reading ? read : write, reply, index == 3);
        guest::Cpu c(*out);
        require(c.r(3) == 1 && c.u8(cursor) == std::uint8_t(index + words.size()), "Notice record length");
        if (!reading) {
            for (unsigned i = 0; i < words.size(); ++i) {
                auto slot = std::uint8_t(index + i);
                if (slot < 50)
                    require(c.u32(notice + 8 + 4 * slot) == words[i], "Wrong stored record field " + std::to_string(i));
            }
        } else if (index == 3) {
            if (words.size() == 11)
                require(c.u16(record) == 0x8033 && c.u16(record + 2) == 0x8034 && c.u32(record + 4) == 0x74555555 &&
                            c.u32(record + 8) == 0xffff8035 && c.u16(record + 12) == 0x8036 &&
                            c.u16(record + 14) == 0x8037 && c.u8(record + 16) == 0x38 &&
                            c.u32(record + 20) == 0xffff8039 && c.u32(record + 24) == 0xffff803a &&
                            c.u16(record + 28) == 0x3b3c && c.u32(record + 32) == 0xffff803d,
                        "Match fields and signed narrowing");
            else if (words.size() == 6)
                require(c.u32(record) == 0xffff8033 && c.u32(record + 12) == 0xffff8036 &&
                            c.u32(record + 16) == 0x80378038 && c.u32(record + 20) == 0x74555555,
                        "Person date and surviving padding");
            else
                require(c.u32(record) == 0xffff8033 && c.u32(record + 4) == 0x80348035 &&
                            c.u32(record + 8) == 0x74555555 && c.u32(record + 12) == 0x80368037 &&
                            c.u32(record + 16) == 0x74555555,
                        "Two reconstructed dates");
        }
    }
    static Word reply(State& s, Word target, unsigned) {
        guest::Cpu c(s);
        if (target == make_date) {
            require(c.r(4) == Word(std::int16_t(c.r(4))) && c.r(5) <= 0xffff, "Day or year width");
            c.put16(c.r(3), c.r(4));
            c.put16(c.r(3) + 2, c.r(5));
            c.put8(c.r(3) + 4, 0x74);
            return c.r(3);
        }
        require((target == store || target == load) && c.r(3) == notice && c.r(4) <= 255, "Word service arguments");
        if (c.r(4) >= 50) return 0;
        const auto at = notice + 8 + 4 * c.r(4);
        if (target == load) return c.u32(at);
        c.put32(at, c.r(5));
        return 1;
    }
    void overlap() const {
        // Put the destination year on top of the temporary day. A
        // preloaded day or a bulk copy would keep two distinct values.
        auto s = setup(true, 3);
        const Word first_date = words.size() == 11 ? 0 : words.size() == 6 ? 16 : 4;
        const Word day = stack - 0xb0 + (words.size() == 5 ? 0x40 : 0x38);
        guest::Cpu(*s).set(5, day - 2 - first_date);
        auto out = check_calls(suite, *s, read, reply, false);
        guest::Cpu c(*out);
        const auto year = 0x8034 + first_date / 4;
        require(c.u16(day - 2) == year && c.u16(day) == year, "Copy year before loading the day");
    }
    void exercise() const {
        errors();
        overlap();
        for (bool reading : {false, true}) {
            auto run = reading ? read : write;
            for (unsigned i : {3, 48, 126, 254}) check(reading, i);
            for (bool prologue : {false, true}) {
                auto broken = setup(reading, 3);
                // Let the saves complete, then fail at the first global or
                // when storing the back chain below the mapped stack.
                if (prologue)
                    guest::Cpu(*broken).set(1, fixture + 0x30);
                else
                    guest::Cpu(*broken).set(2, invalid);
                suite.compare(*broken, run, {.fault = true});
            }
            // The second index is read again even when the first service changes it.
            auto s = setup(reading, 2);
            auto shifted = [](State& state, Word entry, unsigned n) {
                if (n == 1) guest::Cpu(state).put8(cursor, 27);
                return reply(state, entry, n);
            };
            const auto result = check_calls(suite, *s, run, shifted, false);
            require(guest::Cpu(*result).u8(cursor) == 26 + words.size(), "Cursor moved inside the service");
            suite.compare(*s, run, {.reply = reply, .change = change_byte(cursor, notice + 16, 0x17)});
            suite.compare(*setup(reading, 0, 0), run, {.reply = reply, .fault = true});
            check_calls(suite, *setup(reading, 1, record), run, reply, false);
            guest::Cpu(*s).set(reading ? 5 : 3, invalid);
            suite.compare(*s, run, {.reply = reply, .fault = true});
        }
    }
};
} // namespace
void check_notices() {
    Codec{0x1030dcd0,
          0x1030dee0,
          owner::write_match,
          owner::read_match,
          0x160,
          0x18e,
          {0xffff8081, 0x8283, 0x88898a8b, 0xffff8c8d, 0xffff8e8f, 0xffffff90, 0x94959697, 0x98999a9b, 0xffffff9c,
           0xffffff9d, 0xa0a1a2a3},
          36}
        .exercise();
    Codec{0x1030e110,
          0x1030e2a0,
          owner::write_person,
          owner::read_person,
          0x1bb,
          0x1e4,
          {0x80818283, 0x84858687, 0x88898a8b, 0x8c8d8e8f, 0xffff9091, 0x9293},
          24}
        .exercise();
    Codec{0x1030e450,
          0x1030e5d0,
          owner::write_total,
          owner::read_total,
          0x20c,
          0x234,
          {0x80818283, 0xffff8485, 0x8687, 0xffff8c8d, 0x8e8f},
          20}
        .exercise();
}
} // namespace cm::checks::record_utils
