#include "linked_text/layout.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace cm::engine::linked_text;

void check(bool ok, const char* rule) {
    if (!ok) throw std::runtime_error(rule);
}
void breaks() {
    for (Size length = 1; length <= 500; ++length) {
        const auto hard = wrap(length, no_space);
        check(hard.retry == 1 && hard.keep == length - 1, "Hard break");
        for (Size prefix = 1; prefix < length; ++prefix) {
            const auto soft = wrap(length, prefix - 1);
            check(soft.keep == prefix && soft.retry + prefix == length, "Break after space");
        }
    }
    check(!contains(7, 2, 5) && contains(2, 2, 5) && contains(6, 2, 5), "Row extent");
    check(!contains(1, 2, 5) && !contains(0, 0, 0) && !contains(0, 0, 0x80000000u), "Signed extent");
}
void cursors() {
    LineCursor line;
    check(line.count() == 0 && !line.full(), "Empty paragraph");
    line.length = 1;
    line.new_line();
    check(line.count() == 1 && !line.length && line.space == no_space, "Trailing newline");
    line.length = 500;
    line.input = 501;
    line.space = 498;
    check(line.full() && line.count() == 2, "Character limit");
    auto split = line.overflow();
    check(split.keep == 499 && line.input == 500 && !line.full() && line.count() == 2, "Rewind prefix");
    for (Size row = 2; row < 50; ++row) {
        line.length = 1;
        check(!line.full() && line.count() == row + 1, "Row count");
        check(line.overflow().retry == 1, "Revisit first character");
    }
    check(line.full() && line.count() == 50, "Line limit");
    Occurrence hit(3, 7);
    check(!hit.first.resolve(0, 0, 3) && hit.first.resolve(1, 3, 5), "Exact row boundary");
    check(!hit.first.resolve(2, 0, 1) && hit.first.row == 1 && hit.first.offset == 0, "First match retained");
    check(!hit.last.resolve(1, 3, 5) && hit.last.resolve(2, 8, 2) && hit.last.offset == 1, "Inclusive end");
    Occurrence empty(0, 0);
    check(!empty.last.resolve(0, 0, 5) && !empty.last.found(), "No last character");
}
void columns() {
    for (int width = -4; width <= 150; ++width) {
        const Span area{7, Size(6 + width)};
        for (int text = 0; text <= 160; ++text) {
            auto line = area.centered(Size(text));
            check(line.left == Size(7 + (width - text) / 2) && line.width() == Size(text), "Center");
            check(area.fits(Size(text)) == (text <= width), "Width limit");
            check(area.beside_scrollbar().width() == Size(width - 22), "Scrollbar");
        }
    }
    check(Span{0xfffffffcu, 3}.centered(2).left == 0xffffffffu, "Coordinate wrap");
    check(Span{7, 10}.centered(7).left == 6, "Negative odd half");
}
void visibility() {
    for (Size flags = 0; flags < 65536; ++flags) {
        const Layout layout{flags};
        check(layout.center() == (flags % 2 == 1) && layout.visible(0), "First row");
        for (Size rows : {1u, 2u, 50u}) {
            const Size shown = flags % 4 >= 2 ? 1 : rows;
            check(layout.visible(rows - 1) == (shown == rows), "Later rows");
            check(layout.last_row(11, rows) == 10 + shown, "Last row");
        }
    }
    check(Layout::retry(3, 2, true) && !Layout::retry(2, 2, true) && !Layout::retry(3, 0, true) &&
              !Layout::retry(3, 2, false), "One retry only");
}
} // namespace

int main() try {
    check(fits_label(0) && fits_label(199) && !fits_label(200) && fits_label(0xffffffffu), "Label and terminator");
    check(Destination{1, 2} != Destination{2, 1}, "Destination fields");
    breaks();
    cursors();
    columns();
    visibility();
    std::cout << "Linked text labels, line breaks, positions and all 65536 flag words passed\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
