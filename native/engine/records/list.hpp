#pragma once

// Linked records store a cursor in the list, independent of the traversal
// used for removal. Links describe the node being removed. They are live:
// each update precedes the next decision, even for a one-element list.
namespace cm::engine::records {

template <class Links> void unlink(Links& links) {
    if (links.at_head())
        links.advance_head();
    else
        links.join_predecessor();

    if (links.at_tail())
        links.retreat_tail();
    else
        links.join_successor();

    links.decrement();
    if (links.at_cursor()) links.advance_cursor();
}

template <class Search> bool erase_first(Search& items) {
    for (items.start(); items.current(); items.advance()) {
        if (!items.matches()) continue;
        items.erase();
        return true;
    }
    return false;
}

// Always empty the destination first, including on self-assignment.
// Take advances the source before checking for a null payload. A failed
// append drops that one record but does not terminate the copy.
template <class Destination, class Source> void assign(Destination& destination, Source& source) {
    destination.clear();
    source.rewind();
    while (auto record = source.take()) destination.append(record);
}
} // namespace cm::engine::records
