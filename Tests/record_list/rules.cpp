#include "records/list.hpp"

#include <array>
#include <cstddef>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
namespace records = cm::engine::records;
void check(bool condition) {
    if (!condition) throw std::runtime_error("Record list rule");
}

struct Link {
    int item;
    Link* before = nullptr;
    Link* after = nullptr;
};
struct List {
    Link* head = nullptr;
    Link* tail = nullptr;
    Link* cursor = nullptr;
    int count = 0;

    void add(Link& node) {
        node.before = tail;
        if (tail)
            tail->after = &node;
        else
            head = &node;
        tail = &node;
        ++count;
    }
};
struct Removal {
    List& list;
    Link* node;
    bool at_head() const { return node == list.head; }
    void advance_head() { list.head = node->after; }
    void join_predecessor() { node->before->after = node->after; }
    bool at_tail() const { return node == list.tail; }
    void retreat_tail() { list.tail = node->before; }
    void join_successor() { node->after->before = node->before; }
    void decrement() { --list.count; }
    bool at_cursor() const { return node == list.cursor; }
    void advance_cursor() { list.cursor = node->after; }
};
struct Search {
    List& list;
    int wanted;
    Link* node = nullptr;
    void start() { node = list.head; }
    Link* current() const { return node; }
    void advance() { node = node->after; }
    bool matches() const { return node->item == wanted; }
    void erase() {
        Removal links{list, node};
        records::unlink(links);
    }
};

void removals() {
    for (int size = 0; size <= 5; ++size)
        for (int selected = -1; selected < size; ++selected)
            for (int wanted = -1; wanted < 4; ++wanted) {
                std::array<Link, 5> items{{{0}, {1}, {2}, {1}, {0}}};
                List list;
                std::vector<Link*> expected;
                Link* removed = nullptr;
                for (int i = 0; i < size; ++i) {
                    auto& item = items[i];
                    list.add(item);
                    if (!removed && item.item == wanted)
                        removed = &item;
                    else
                        expected.push_back(&item);
                }
                list.cursor = selected < 0 ? nullptr : &items[selected];
                auto* cursor = removed && list.cursor == removed ? removed->after : list.cursor;
                Search search{list, wanted};
                check(records::erase_first(search) == bool(removed));
                check(list.count == int(expected.size()) && list.cursor == cursor);
                auto* next = list.head;
                for (auto* item : expected) {
                    check(next == item);
                    next = next->after;
                }
                check(!next);
                auto* previous = list.tail;
                for (auto i = expected.rbegin(); i != expected.rend(); ++i) {
                    check(previous == *i);
                    previous = previous->before;
                }
                check(!previous);
            }
}

struct Collection {
    std::vector<int> records;
    std::size_t cursor = 0;
    int rejected = 0;
    void clear() {
        records.clear();
        cursor = 0;
    }
    void rewind() { cursor = 0; }
    int take() { return cursor == records.size() ? 0 : records.at(cursor++); }
    bool append(int value) {
        if (value == rejected) return false;
        records.push_back(value);
        return true;
    }
};

void copies() {
    Collection from{{4, 2, 6, 0, 3}, 1}, to{{3, 1}, 1, 2};
    records::assign(to, from);
    check(to.records == std::vector{4, 6} && to.cursor == 0 && from.cursor == 4);
    records::assign(from, from);
    check(from.records.empty() && from.cursor == 0);
    records::assign(to, from);
    check(to.records.empty());
}
} // namespace

int main() try {
    removals();
    copies();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
