#pragma once
#include "actor_attributes_io_checks.hpp"
#include "code_fragment_adapter.hpp"
#include "deterministic_world.hpp"
#include <unistd.h>

namespace cm::checks::isolated {
// FSRefs contain native file identities. Rewind the same disposable
// files in place and give each run fresh, deterministic fork numbers.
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
public:
    enum File : std::size_t { staff, annual, teams, clubs, injuries };
    enum class Access { append, read };

private:
    static constexpr std::array names{"staff history.tmp", "past_year_awards.tmp", "past_team_awards.tmp", "club history.tmp",
                                      "injury_history.tmp"};
    using Contents = std::array<std::vector<std::uint8_t>, names.size()>;
    std::filesystem::path root;
    std::filesystem::file_time_type baseline;
    Contents contents;

    auto file(std::size_t i) const { return root / "user/Files" / names.at(i); }
    void restore() const {
        for (std::size_t i = 0; i < names.size(); ++i) {
            std::ofstream out(file(i), std::ios::binary | std::ios::trunc);
            const auto& data = contents[i];
            if (!data.empty()) out.write(reinterpret_cast<const char*>(data.data()), data.size());
            out.close();
            require(bool(out), "Restore starting award history");
            std::filesystem::last_write_time(file(i), baseline);
        }
    }
    Contents capture() const {
        Contents bytes;
        for (std::size_t i = 0; i < names.size(); ++i) {
            std::ifstream data(file(i), std::ios::binary);
            require(bool(data), "Read history after the award");
            bytes[i].assign(std::istreambuf_iterator<char>(data), {});
        }
        return bytes;
    }

public:
    AwardHistory() {
        auto pattern = (std::filesystem::temp_directory_path() / "cm-history-XXXXXX").string();
        require(mkdtemp(pattern.data()), "Create temporary history root");
        root = pattern;
        std::filesystem::create_directory(root / "game");
        std::filesystem::create_directories(file(staff).parent_path());
        for (std::size_t i = 0; i < names.size(); ++i) std::ofstream(file(i), std::ios::binary).close();
        baseline = std::filesystem::last_write_time(file(staff));
    }
    AwardHistory(const AwardHistory&) = delete;
    ~AwardHistory() {
        std::error_code ignored;
        std::filesystem::remove_all(root, ignored);
    }

    Word invoke(auto& world, Word entry, std::initializer_list<Word> args, Access access = Access::append,
                ExpectedCalls expectedCalls = {}) {
        return invoke_with(world, entry, args, access, [](State&, auto call) { return call(); }, expectedCalls);
    }

    // Prepare or read the history through the game itself while each
    // independent world has its own isolated file and fork state.
    Word invoke_with(auto& world, Word entry, std::initializer_list<Word> args, Access access, auto around,
                     ExpectedCalls expectedCalls = {}) {
        Contents expected;
        std::vector<std::string> imports;
        unsigned runs = 0;
        const auto result = world.invoke_with(entry, args, {}, [&](State& s, auto call) {
            restore();
            Files files;
            Scope<CodeFragmentBoundaryObserver> scope(s.code_fragment_observer, &files);
            require(!s.platform, "Fresh award world");
            s.platform = std::make_shared<NativePlatform>(root / "game", root / "user",
                                                          AudioMode::offline, EventMode::isolated);
            const auto value = around(s, call);
            require(files.inputs.references.empty(), "Unclosed history fork");
            s.platform.reset();
            auto bytes = capture();
            if (!runs++) {
                expected = std::move(bytes);
                imports = files.imports;
            } else {
                require(bytes == expected && imports == files.imports, "Award history or import sequence mismatch");
            }
            return value;
        }, expectedCalls);
        require(runs == 3 && !imports.empty(), "Expected three disk-backed routes");
        if (access == Access::read) require(expected == contents, "Loading changed the history");
        else {
            bool grew = false;
            for (std::size_t i = 0; i < names.size(); ++i) {
                require(expected[i].size() >= contents[i].size(), "History shrank");
                grew |= expected[i].size() > contents[i].size();
            }
            require(grew, "History was not written");
        }
        contents = std::move(expected);
        return result;
    }
    Word word(Word offset, File source = staff) const {
        Word value = 0;
        for (Word at = offset; at < offset + 4; ++at) value = (value << 8) | contents.at(source).at(at);
        return value;
    }
    auto size(File source = staff) const { return contents.at(source).size(); }
};
} // namespace cm::checks::isolated
