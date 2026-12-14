#pragma once
#include "commentary_input.hpp"

namespace cm::aot::match_event::native {
namespace detail {

// The export pins all three jump tables. If a guest write redirects a
// branch outside the known arms, resume at its actual CTR without
// repeating the prologue, file operations or allocations.
struct CatalogBranch { std::uint32_t target; };

class CatalogLoader : public CatalogInput {
    bool loaded() {
        c.set(0, std::uint32_t(c.i8(c.r(2) - 0x3903)));
        call.record(c.r(0));
        return c.r(0) != 0;
    }

    void clear_rows() {
        constexpr auto size = imported::catalog_size;
        c.s.wr<4>(guest::reg::ctr, size);
        c.set({{0, 0}, {3, UINT32_MAX}});
        for (int row = 0; row < size; ++row) {
            const auto at = c.r(23) + offset(row);
            c.set({{5, at}, {4, offset(row + 1)}});
            c.put8(at, 0xff);
            for (unsigned field : {1u, 2u, 3u, 7u, 4u, 5u, 6u}) c.put8(at + field, 0);
            c.put32(at + 8, 0);
            c.put16(at + 12, 0);
            // Bytes 14 and 15 are padding and survive language changes.
            c.put32(at + 16, 0);
            c.s.wr<4>(guest::reg::ctr, size - row - 1);
        }
    }
    void open(Word back) {
        call.external(0x10746280, back);
        c.set(4, c.r(30) + 0xd7);
        call.external(0x10739de0, back + 8);
        c.set(31, c.r(3));
        call.record(c.r(31));
    }
    void localized(Word language) {
        c.compare_logical(0, language, 10);
        if (language > 10) return;
        // Language six follows the last localized path in the Mac table.
        const auto target = jump(-0x52b4, language);
        if (target == 0x10204fa0) return;
        static constexpr std::array<Word, 9> paths{
            0xc8, 0xd9, 0xe8, 0xf7, 0x106, 0x115, 0x124, 0x133, 0x142
        };
        const auto distance = target - 0x10204e3c;
        if (distance % 40 || distance / 40 >= paths.size()) [[unlikely]] throw CatalogBranch{target};
        c.set({{3, c.r(30) + 0xbf}, {4, c.r(30) + paths[distance / 40]}});
        open(target + 12);
        if (c.r(31)) {
            c.set(0, 1);
            c.put8(c.r(2) - 0x3903, 1);
        }
    }
    void standard_file() {
        // The fallback marks the catalog as loaded before the open.
        c.set({{0, 1}, {3, c.r(30) + 0xbf}});
        c.put8(c.r(2) - 0x3903, 1);
        c.set(4, c.r(30) + 0x151);
        open(0x10204fc0);
        if (!c.r(31)) issue(Issue::open);
    }
    Word row_address() {
        c.set(0, offset(std::int32_t(c.r(25))));
        return c.r(23) + c.r(0);
    }
    void check_depth() {
        const auto address = c.r(28) + 4;
        c.set(4, address);
        const auto depth = c.i8(address);
        c.set(0, std::uint32_t(depth));
        call.record(c.r(0));
        if (depth < 0) {
            c.set(0, imported::history_depth(depth));
            c.put8(address, c.r(0));
        }
        const auto updated = c.i8(address);
        c.set(0, std::uint32_t(updated));
        c.compare(0, updated, 12);
        if (updated >= 12) {
            c.set(0, imported::history_depth(updated));
            c.put8(address, c.r(0));
        }
    }
    void end_header() {
        while (!ended(std::int32_t(c.r(20)))) c.set(20, get(0x10205700));
        c.set(0, std::uint32_t(c.i8(c.r(29))));
        call.record(c.r(0));
        if (!c.r(0)) return;
        c.set(0, std::uint32_t(c.i8(c.r(28))));
        call.record(c.r(0));
        if (!c.r(0)) row_issue(Issue::inconsistent, 0x22f, c.r(25), 0x1020573c);
    }

    // The count can change during a service or an observed access. Each
    // use of the current variant reads it again, including the final two
    // pointer stores and the increment that publishes a complete variant.
    Word variant_index() {
        c.set(0, std::uint32_t(c.i16(c.r(29))));
        return line(std::int32_t(c.r(0)));
    }
    void sound_path(Word back) {
        const auto variant = variant_index();
        c.set({{3, c.r(30) + 1}, {4, c.r(28) + variant + 4}});
        call.external(0x10746280, back);
    }
    void check_sound() {
        string_service<0x1077dda0>(0x10205a50);
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return;
        c.compare(0, std::int32_t(c.r(20)), 0);
        if (!c.r(20)) return;
        sound_path(0x10205a78);
        call.external(0x10739d60, 0x10205a7c);
        c.set(0, std::uint32_t(std::int8_t(c.r(3))));
        call.record(c.r(0));
        if (c.r(0)) return;
        sound_path(0x10205a9c);
        c.set({{5, c.r(3)}, {3, c.r(26)}, {4, c.r(30) + 0x286}});
        format(0x10205aac);
        alert(c.r(30), c.r(26), 0x10205abc);
    }
    void sound_name() {
        int ch = get(0x102059b4);
        c.set(4, variant_index());
        c.set({{5, 0}, {6, std::uint32_t(ch)}, {0, c.r(4) + 4}});
        c.put8(c.r(28) + c.r(0), 0);
        while (ch == ' ' || ch == '\r') {
            c.compare(0, ch, -1);
            ch = get(0x102059d8);
            c.set(6, std::uint32_t(ch));
        }
        while (!ended(ch)) {
            c.set(0, variant_index());
            c.set({{3, c.r(31)}, {4, c.r(0) + c.r(20)}, {20, c.r(20) + 1}});
            c.set(0, c.r(4) + 4);
            c.put8(c.r(28) + c.r(0), std::uint32_t(ch));
            ch = get(0x10205a18);
            c.set(6, std::uint32_t(ch));
        }
        c.set(0, variant_index());
        c.set({{6, 0}, {3, c.r(22)}, {4, c.r(30) + 0x278}, {5, c.r(0) + c.r(20)}});
        c.set(0, c.r(5) + 4);
        c.put8(c.r(28) + c.r(0), 0);
        check_sound();
    }
    void grow_table() {
        c.set(20, row_address());
        c.set(29, c.r(20) + 12);
        c.set(4, std::uint32_t(c.i16(c.r(29))));
        c.set(18, c.r(20) + 8);
        c.set(3, c.u32(c.r(18)));
        c.set(0, c.r(4) + 1);
        c.set(4, line(std::int32_t(c.r(0))));
        allocate<0x107751b0>(0x10205814);
        c.set(28, c.r(3));
        call.record(c.r(28));
        if (!c.r(28)) issue(Issue::no_table);
        c.put32(c.r(18), c.r(28));
    }
    void frequency_and_duration() {
        read_field(Field::frequency);
        const auto position = variant_index();
        c.set({{4, c.r(20) + 16}, {0, position}});
        c.put16(c.r(28) + position, c.r(3));
        const auto current = variant_index();
        c.set(3, c.u32(c.r(4)));
        c.set(0, current);
        const auto value = c.i16(c.r(28) + current);
        const auto maximum = std::int32_t(c.r(3));
        c.compare(0, maximum, value);
        c.set(0, std::uint32_t(std::max(maximum, std::int32_t(value))));
        c.put32(c.r(4), c.r(0));
        read_field(Field::duration);
        c.set(4, variant_index());
        c.set({{20, 0}, {0, c.r(4) + 2}});
        c.put16(c.r(28) + c.r(0), c.r(3));
    }

    void check_token(bool live) {
        const auto code = c.i8(c.r(4) + 1);
        c.set(5, std::uint32_t(code));
        const auto index = c.r(5) - 'C';
        c.set(0, index);
        c.compare_logical(0, index, 'y' - 'C');
        if (index <= 'y' - 'C') {
            const auto target = jump(live ? -0x52b8 : -0x52bc, index);
            const auto accepted = live ? 0x10205dc8u : 0x102060bcu;
            const auto rejected = live ? 0x10205d6cu : 0x10206060u;
            const auto valid = imported::known_token(code);
            if (target != (valid ? accepted : rejected)) [[unlikely]] {
                if (target == accepted) return;
                if (target != rejected) throw CatalogBranch{target};
            } else if (valid) return;
        }
        c.set({{3, c.r(26)}, {4, c.r(30) + 0x2b8}});
        call.external(0x10727890, live ? 0x10205d78 : 0x1020606c);
        issue(live ? Issue::live_token : Issue::report_token);
    }
    void validate_text(bool live) {
        for (Word pos = 0;; ++pos) {
            c.set(20, pos);
            c.set(4, c.r(19) + pos);
            const auto ch = c.u8(c.r(4));
            c.set({{3, ch}, {0, std::uint32_t(std::int8_t(ch))}});
            call.record(c.r(0));
            if (!ch) return;
            if (ch == '<') {
                c.compare(0, ch, '<');
                check_token(live);
            }
        }
    }

public:
    explicit CatalogLoader(EventCall& call) : CatalogInput(call) {}

    bool start() {
        call.external(0x10727880, 0x10204da0);
        c.set(0, std::uint32_t(c.i8(c.r(2) - 0x390c)));
        c.set(3, std::uint32_t(std::int8_t(c.r(3))));
        c.compare(0, std::int32_t(c.r(0)), std::int32_t(c.r(3)));
        if (c.r(0) != c.r(3)) call.engine(0x101fee90, 0x10204db8);
        if (loaded()) return false;
        clear_rows();
        call.external(0x10727880, 0x10204e14);
        c.put8(c.r(2) - 0x390c, c.r(3));
        c.set(0, std::uint32_t(c.i8(c.r(2) - 0x390c)));
        localized(c.r(0));
        if (!loaded()) standard_file();
        c.set(25, UINT32_MAX);
        return true;
    }
    bool has_previous() {
        c.compare(0, std::int32_t(c.r(25)), -1);
        return c.r(25) != UINT32_MAX;
    }
    void check_previous() {
        c.set(20, row_address());
        c.set(29, c.r(20) + 8);
        c.set(0, c.u32(c.r(29)));
        c.compare_logical(0, c.r(0), 0);
        if (!c.r(0)) row_issue(Issue::empty, 0x160, c.r(25), 0x102050d0);
        for (int n = 0;; ++n) {
            c.set({{19, Word(n)}, {28, line(n)}});
            const auto count = c.i16(c.r(20) + 12);
            c.set(0, Word(count));
            c.compare(0, n, count);
            if (n >= count) break;
            c.set(3, c.u32(c.r(29)));
            c.set(0, c.r(28) + 0x104);
            c.set(0, c.u32(c.r(3) + c.r(0)));
            c.compare_logical(0, c.r(0), 0);
            if (!c.r(0)) row_issue(Issue::no_playback, 0x19a, c.r(25), 0x1020515c);
        }
    }
    void header() {
        const auto index = std::int32_t(read_field(Field::index));
        c.set(25, Word(index));
        call.record(c.r(25));
        if (index >= 0) c.compare(0, index, imported::catalog_size);
        if (!imported::valid_index(index)) row_issue(Issue::bad_index, 0x1e0, c.r(25), 0x10205264);
        for (unsigned i = 0; i < 8; ++i) {
            const auto field = Field(unsigned(Field::type) + i);
            const auto value = read_field(field);
            if (field == Field::type) {
                c.set(28, row_address());
                c.set(19, 0);
            }
            c.put8(c.r(28) + i, value);
            if (field == Field::announce) c.set(29, c.r(28) + i);
            if (field == Field::depth) check_depth();
        }
        end_header();
    }
    void variant() {
        if (!has_previous()) issue(Issue::orphan_variant);
        grow_table();
        frequency_and_duration();
        sound_name();
        for (const auto field : {0x104u, 0x108u}) {
            c.set(3, variant_index());
            c.set({{4, 0}, {0, c.r(3) + field}});
            c.put32(c.r(28) + c.r(0), 0);
        }
        c.set(3, std::uint32_t(c.i16(c.r(29))));
        c.set(0, c.r(3) + 1);
        c.put16(c.r(29), c.r(0));
    }
    void text(LineText kind) {
        const bool live = kind == LineText::playback;
        const Word distance = live ? 8 : 4;
        if (!has_previous()) issue(live ? Issue::orphan_live : Issue::orphan_report);
        c.set(18, row_address());
        c.set(28, c.r(18) + 12);
        c.set(0, std::uint32_t(c.i16(c.r(28))));
        c.compare(0, std::int32_t(c.r(0)), 0);
        if (!c.r(0)) issue(live ? Issue::missing_live : Issue::missing_report);
        c.set(0, std::uint32_t(c.i16(c.r(28))));
        c.set(29, c.r(18) + 8);
        c.set(4, c.u32(c.r(29)));
        c.set(3, line(std::int32_t(c.r(0))));
        c.set(0, c.r(3) - distance);
        c.set(0, c.u32(c.r(4) + c.r(0)));
        c.compare_logical(0, c.r(0), 0);
        if (c.r(0)) issue(live ? Issue::duplicate_live : Issue::duplicate_report);

        const auto length = read_field(live ? Field::playback : Field::history);
        c.set(3, length + 1);
        allocate<0x10775130>(live ? 0x10205cb0 : 0x10205fa4);
        c.set(19, c.r(3));
        call.record(c.r(19));
        if (!c.r(19)) issue(live ? Issue::no_live_memory : Issue::no_report_memory);
        c.set(0, std::uint32_t(c.i16(c.r(28))));
        c.set(3, c.r(19));
        c.set(6, c.u32(c.r(29)));
        c.set({{4, c.r(26)}, {5, line(std::int32_t(c.r(0)))}});
        c.set(0, c.r(5) - distance);
        c.put32(c.r(6) + c.r(0), c.r(19));
        string_service<0x1077dbf0>(live ? 0x10205d30 : 0x10206024);
        validate_text(live);
    }

    bool has_variants(int row) {
        c.set({{20, Word(row)}, {22, offset(row)}});
        if (row) c.compare(0, row, imported::catalog_size);
        c.set(6, c.r(23) + c.r(22));
        c.set(7, c.r(6) + 8);
        c.set(0, c.u32(c.r(7)));
        c.compare_logical(0, c.r(0), 0);
        return c.r(0) != 0;
    }
    void fallback(int row) {
        c.put32(c.r(7), c.r(21));
        c.set({{0, 1}, {3, c.r(26)}, {5, Word(row)}});
        c.put16(c.r(6) + 12, 1);
        row_issue(Issue::fallback, 0x160, row, 0x10206190);
    }
    void scale() {
        c.set({{8, c.r(6) + 16}, {10, 0}});
        c.set(0, c.u32(c.r(8)));
        c.set({{9, 0}, {5, 0}, {0, imported::scale_frequency(c.r(0))}});
        c.put32(c.r(8), c.r(0));
    }
    int count(int variant, Word running) {
        c.set({{9, Word(variant)}, {5, line(variant)}, {10, running}});
        const auto result = c.i16(c.r(6) + 12);
        c.set(0, Word(result));
        c.compare(0, variant, result);
        return result;
    }
    std::int32_t limit(int variant) {
        c.set(4, c.u32(c.r(7)));
        c.set(9, variant + 1);
        c.set(3, c.u32(c.r(8)));
        return std::int32_t(c.r(3));
    }
    std::int16_t frequency() {
        const auto divisor = c.i16(c.r(4) + c.r(5));
        c.set(0, Word(divisor));
        return divisor;
    }
    [[noreturn]] void zero_frequency() {
        c.s.pc = 0x10206148;
        throw std::runtime_error("Signed division by zero in translated code");
    }
    int publish(Word value) {
        c.set(0, value);
        c.put16(c.r(4) + c.r(5), value);
        c.set(3, c.u32(c.r(7)));
        c.set(0, Word(c.i16(c.r(3) + c.r(5))));
        return std::int32_t(c.r(0));
    }
    void total(Word value) { c.put32(c.r(8), value); }
    void close() {
        c.set({{20, imported::catalog_size}, {22, offset(imported::catalog_size)}});
        c.compare(0, imported::catalog_size, imported::catalog_size);
        c.set(3, c.r(31));
        close_file(0x102061f8);
    }
};
} // namespace detail

inline void load_catalog(State& state, SemanticDependencyDispatch* dependencies) {
    detail::EventCall call(state, 0x10204d70, dependencies);
    auto& c = call.cpu;
    const auto back = c.lr();
    call.save<18>();
    c.set(22, c.toc(-0x7410));
    c.set(26, c.toc(-0x7bb8));
    c.set(24, c.toc(-0x7bac));
    c.set(27, c.toc(-0x7ba8));
    c.set(30, c.toc(-0x52a0));
    c.set(21, c.toc(-0x529c));
    c.set(23, c.toc(-0x5298));
    call.push(0x340);
    detail::CatalogLoader loader(call);
    try {
        if (loader.start()) {
            engine::match::commentary::parse_catalog(loader);
            engine::match::commentary::finalize_catalog(loader);
            loader.close();
        }
    } catch (const detail::CatalogBranch& branch) {
        state.pc = branch.target;
        return run_until(state, back);
    }
    call.finish<18>(0x340, c.r(3));
}
} // namespace cm::aot::match_event::native
