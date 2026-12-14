#pragma once
#include "commentary_file.hpp"
#include "engine/match/catalog_import.hpp"
#include "allocator_adapter.hpp"
#include "integer_parsing_adapter.hpp"
#include "stream_io_adapter.hpp"
#include "string_core_adapter.hpp"
#include <array>

namespace cm::aot::match_event::native::detail {
namespace imported = engine::match::commentary;

// The file cursor and the shared field buffer remain in guest memory.
// Calls can move a line table, replace a pointer or set the EOF byte.
class CatalogInput : protected CommentaryFile {
protected:
    using CommentaryFile::CommentaryFile;
    using Field = imported::Field;
    using LineText = imported::LineText;

    template<Word Entry> void allocate(Word back) {
        auto& s = c.s;
        call.service<Entry, try_modern_allocator, allocator_entries>(
            back, s.allocator_original, s.allocator_entry_original, s.allocator_original_resume, s.allocator_observer);
    }
    template<Word Entry> void string_service(Word back) {
        auto& s = c.s;
        call.service<Entry, try_modern_string_core, string_core_entries>(
            back, s.string_original, s.string_entry_original, s.string_original_resume, s.string_observer);
    }
    template<Word Entry> void number(Word back) {
        auto& s = c.s;
        call.service<Entry, try_modern_integer_parsing, integer_parsing_entries>(
            back, s.integer_parsing_original, s.integer_parsing_entry_original,
            s.integer_parsing_original_resume, s.integer_parsing_observer);
    }

    enum class Issue {
        open, empty, no_playback, bad_index, inconsistent, orphan_variant, no_table,
        orphan_live, missing_live, duplicate_live, no_live_memory, live_token,
        orphan_report, missing_report, duplicate_report, no_report_memory, report_token, fallback
    };
    void issue(Issue which) {
        // The error locations have separate pairs of stack buffers. Some
        // alerts only clear the assertion flag and allow parsing to continue.
        struct Location { Word line, back; };
        static constexpr std::array locations{
            Location{0xcaf, 0x10204fe8}, Location{0xcca, 0x102050e8}, Location{0xcd5, 0x10205174},
            Location{0xce6, 0x1020527c}, Location{0xd2b, 0x10205754}, Location{0xd34, 0x102057b0},
            Location{0xd3b, 0x10205834}, Location{0xd6b, 0x10205b10}, Location{0xd6d, 0x10205b80},
            Location{0xd6f, 0x10205bf8}, Location{0xd82, 0x10205cd0}, Location{0xdae, 0x10205d90},
            Location{0xdba, 0x10205e00}, Location{0xdbc, 0x10205e70}, Location{0xdbe, 0x10205ee8},
            Location{0xdd1, 0x10205fc4}, Location{0xdfd, 0x10206084}, Location{0xe31, 0x102061a8}
        };
        const auto index = Word(which);
        const auto [line, back] = locations[index];
        const bool fatal = which != Issue::inconsistent && which != Issue::fallback &&
                           which != Issue::live_token && which != Issue::report_token;
        error({0x2e8 - 32 * index, 0xc0 - 8 * index, line, back}, c.r(30), c.r(27), c.r(24),
              fatal ? std::optional<Word>(UINT32_MAX) : std::nullopt);
        if (fatal) call.external(0x1076f7d0, back + 0x40);
    }
    void row_issue(Issue which, Word pattern, Word row, Word back) {
        c.set({{3, c.r(26)}, {5, row}, {4, c.r(30) + pattern}});
        format(back);
        issue(which);
    }

    Word jump(std::int32_t slot, Word index) {
        c.set(3, c.toc(slot));
        c.set(0, index * 4);
        c.set(3, c.u32(c.r(3) + c.r(0)));
        c.s.wr<4>(guest::reg::ctr, c.r(3));
        return c.r(3);
    }

    int get(Word back) {
        c.set(3, c.r(31));
        auto& s = c.s;
        call.service<0x10775c10, try_modern_stream_io, stream_io_entries>(
            back, s.stream_io_original, s.stream_io_entry_original, s.stream_io_original_resume, s.stream_io_observer);
        return std::int32_t(c.r(3));
    }
    bool ended(int ch) {
        c.compare(0, ch, ch == '\n' ? '\n' : -1);
        return ch == '\n' || ch == -1;
    }

private:
    // Each field has four continuations for the first byte, skipped
    // whitespace, remaining bytes and the conversion of the terminated field.
    struct Sites { Word first, skip, more, convert; };
    static constexpr std::array sites{
        Sites{0x51d4, 0x51e4, 0x521c, 0x5244}, Sites{0x52c8, 0x52d4, 0x530c, 0x5334},
        Sites{0x534c, 0x535c, 0x5394, 0x53bc}, Sites{0x53cc, 0x53dc, 0x5414, 0x543c},
        Sites{0x5450, 0x545c, 0x5494, 0x54bc}, Sites{0x54cc, 0x54dc, 0x5514, 0x553c},
        Sites{0x557c, 0x558c, 0x55c4, 0x55ec}, Sites{0x55fc, 0x560c, 0x5644, 0x566c},
        Sites{0x567c, 0x568c, 0x56c4, 0x56f0}, Sites{0x5884, 0x5890, 0x58c8, 0x58f0},
        Sites{0x592c, 0x5938, 0x5970, 0x5998}, Sites{0x5c44, 0x5c50, 0x5c88, 0x5ca8},
        Sites{0x5f34, 0x5f44, 0x5f7c, 0x5f9c}
    };
    struct Scanner {
        CatalogInput& file;
        guest::Cpu& c;
        Field field;
        const Sites& site;
        unsigned size, cursor;
        int read(Word back) {
            const int byte = file.get(0x10200000 + back);
            if (field == Field::attribute7) c.set(20, std::uint32_t(byte));
            return byte;
        }
        int first(Field) {
            c.set(size, 0);
            return read(site.first);
        }
        int skip() {
            c.compare(0, std::int32_t(c.r(3)), -1);
            return read(site.skip);
        }
        void begin() { c.set(cursor, c.r(26)); }
        void append(int byte) {
            c.compare(0, byte, -1);
            c.put8(c.r(cursor), std::uint32_t(byte));
            c.set(size, c.r(size) + 1);
            c.set(cursor, c.r(cursor) + 1);
        }
        int more() { return read(site.more); }
        void finish(int delimiter) {
            c.compare(0, delimiter, delimiter);
            c.set({{0, 0}, {3, c.r(26)}});
            c.put8(c.r(26) + c.r(size), 0);
            const auto back = 0x10200000 + site.convert;
            if (field == Field::index) file.number<0x1077f6a0>(back);
            else if (imported::is_text(field)) file.string_service<0x1077dbd0>(back);
            else file.number<0x1077f670>(back);
        }
    };

protected:
    Word read_field(Field field) {
        const unsigned count = field >= Field::duration ? 20 : 19;
        Scanner scanner{*this, c, field, sites[unsigned(field)], count, count - 1};
        imported::read_field(scanner, field);
        return c.r(3);
    }

public:
    bool at_end() {
        c.set(0, c.u8(c.r(31) + 12));
        c.compare_logical(0, c.r(0), 0);
        return c.r(0) != 0;
    }
    int marker() { return get(0x10205038); }
    void discard_line(int marker) {
        while (!ended(marker)) marker = get(0x102060e0);
    }
};
} // namespace cm::aot::match_event::native::detail
