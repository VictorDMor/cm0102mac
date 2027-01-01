// Archive tests use a private world and writable volume for every invocation.
// A captured temporary-directory mapping must never point at the user's files.
struct ArchiveScene : TransferScene {
    std::string root, tmp;
    std::filesystem::path aux;
    unsigned buffer{};
    ArchiveScene(const char* snapshot, const std::filesystem::path& folder)
        : TransferScene(snapshot, folder), root(std::filesystem::canonical(folder).string() + "/") {
        buffer = invoke(0x107735f0, {256});
        require(buffer, "Archive path allocation");
        const auto key = duplicate("temp");
        const auto directory = duplicate("CM User Data:Temp:");
        invoke(0x1074df30, {c.toc(-0x3e70), key, directory});
        const auto strings = c.toc(-0x4e18);
        tmp = text(invoke(0x10746280, {strings + 0x1101, strings + 0x130}));
        require(tmp == "CM User Data:Temp:", "Archive auxiliary volume");
        aux = host(tmp + "Note.tmp");
        std::filesystem::create_directories(aux.parent_path());
        std::ofstream marker(aux);
        marker << "auxiliary";
        require(bool(marker), "Archive auxiliary marker");
    }
    std::string text(unsigned at) {
        std::string result;
        while (at && c.u8(at)) {
            require(result.size() < 255, "Unterminated archive path");
            result += char(c.u8(at++));
        }
        return result;
    }
    std::filesystem::path host(const std::string& name) {
        auto target = s.platform->guest_file_path(name);
        require(target && std::filesystem::weakly_canonical(*target).string().starts_with(root),
                "Archive path must stay under the temporary root");
        return *target;
    }
    static std::vector<char> readFile(const std::filesystem::path& source) {
        std::ifstream stream(source, std::ios::binary);
        require(bool(stream), "Archive file");
        std::vector<char> data(std::filesystem::file_size(source));
        stream.read(data.data(), data.size());
        require(bool(stream), "Archive read");
        return data;
    }
    void assign(const std::string& name) {
        require(name.size() < 256, "Guest path bounds");
        for (unsigned i = 0; i <= name.size(); ++i) c.put8(buffer + i, name[i]);
    }
    unsigned duplicate(const std::string& name) {
        assign(name);
        return invoke(0x107395f0, {buffer});
    }
    // DATABASE.CPP serializes these incoming stack bytes in index.dat.
    // Supply identical input to the second save only. Earlier filesystem
    // operations can leave different scratch data even on the same route.
    std::vector<std::uint8_t> seedIndex() {
        const auto block = c.sp() - 0x1790 - 0x40 - 0xe00 + 0x600;
        std::vector<std::uint8_t> incoming(0x1cc);
        for (unsigned i = 0; i < incoming.size(); ++i) incoming[i] = std::uint8_t(i * 17 + 11);
        s.memory.copy_in(block, incoming);
        return incoming;
    }
    unsigned runArchive(unsigned entry, unsigned kind = 0) {
        c.set(3, buffer);
        if (kind) c.set(4, kind);
        s.budget = s.executed + 8000000000ull;
        c.call(entry, return_sentinel);
        return c.r(3);
    }
};
