#pragma once
#include "actor_attributes_io_checks.hpp"
#include "code_fragment_adapter.hpp"
#include "deterministic_world.hpp"
#include <unistd.h>

namespace cm::checks::isolated {
// FSRefs contain native file identities. Rewind the same disposable
// file in place and give each run fresh, deterministic fork numbers.
class AwardHistory {
    struct Files final : CodeFragmentBoundaryObserver {
        ActorAttributesForkInputs inputs;
        std::vector<std::string> imports;
        void enter(const State&, Word, bool) override {}
        void leave(State&, Word, bool) override {}
        bool import_fixture(State& s, const char* name) override {
            imports.emplace_back(name);
            return inputs.dispatch(s, name, s.platform->writable_directory());
        }
    };
    std::filesystem::path root;
    std::filesystem::file_time_type baseline;
    std::vector<std::uint8_t> contents;

    auto file() const { return root / "user/Files/staff history.tmp"; }

public:
    AwardHistory() {
        auto pattern = (std::filesystem::temp_directory_path() / "cm-history-XXXXXX").string();
        require(mkdtemp(pattern.data()), "Create temporary history root");
        root = pattern;
        std::filesystem::create_directory(root / "game");
        std::filesystem::create_directories(file().parent_path());
        std::ofstream(file(), std::ios::binary).close();
        baseline = std::filesystem::last_write_time(file());
    }
    AwardHistory(const AwardHistory&) = delete;
    ~AwardHistory() {
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
    }

    Word invoke(auto& world, Word entry, std::initializer_list<Word> args) {
        std::vector<std::uint8_t> expected;
        std::vector<std::string> imports;
        unsigned runs = 0;
        const auto result = world.invoke_with(entry, args, {}, [&](State& s, auto call) {
            std::ofstream out(file(), std::ios::binary | std::ios::trunc);
            if (!contents.empty()) out.write(reinterpret_cast<const char*>(contents.data()), contents.size());
            out.close();
            require(bool(out), "Restore starting award history");
            std::filesystem::last_write_time(file(), baseline);

            Files files;
            Scope<CodeFragmentBoundaryObserver> scope(s.code_fragment_observer, &files);
            require(!s.platform, "Fresh award world");
            s.platform = std::make_shared<NativePlatform>(root / "game", root / "user",
                                                          AudioMode::offline, EventMode::isolated);
            const auto value = call();
            require(files.inputs.references.empty(), "Unclosed history fork");
            s.platform.reset();
            std::ifstream data(file(), std::ios::binary);
            require(bool(data), "Read history after the award");
            std::vector<std::uint8_t> bytes(std::istreambuf_iterator<char>(data), {});
            if (!runs++) {
                expected = bytes;
                imports = files.imports;
            } else {
                require(bytes == expected && imports == files.imports, "Award history or import sequence mismatch");
            }
            return value;
        });
        require(runs == 3 && !imports.empty() && expected.size() > contents.size(), "History was not written");
        contents = std::move(expected);
        return result;
    }
    Word word(Word offset) const {
        Word value = 0;
        for (Word at = offset; at < offset + 4; ++at) value = (value << 8) | contents.at(at);
        return value;
    }
    auto size() const { return contents.size(); }
};
} // namespace cm::checks::isolated
