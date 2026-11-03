#include <gtest/gtest.h>

#include <Components/Filework/Common.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

class Components_FileworkCommon : public ::testing::Test {
protected:
    const std::string testDir = "filework_test_dir";

    void SetUp() override {
        if (std::filesystem::exists(testDir)) {
            std::filesystem::remove_all(testDir);
        }
        std::filesystem::create_directories(testDir);
    }

    void TearDown() override {
        if (std::filesystem::exists(testDir)) {
            std::filesystem::remove_all(testDir);
        }
    }

    std::string path(const std::string& name) const {
        return std::filesystem::path(testDir) / name;
    }

    void createFile(const std::string& name, const std::string& content = "") {
        std::ofstream f(path(name), std::ios_base::binary | std::ios_base::trunc);
        f << content;
    }

    void createDir(const std::string& name) {
        std::filesystem::create_directories(path(name));
    }

    static std::string makeContent(std::size_t size) {
        std::string content;
        content.reserve(size);
        for (std::size_t i = 0; i < size; ++i) {
            content.push_back(static_cast<char>('a' + (i % 26)));
        }
        return content;
    }
};

// ---------------- Filework::Common::getBufferSize ----------------

TEST_F(Components_FileworkCommon, GetBufferSize_Positive) {
    ASSERT_GT(Filework::Common::getBufferSize(), 0);
}

// ---------------- Filework::Common::objectExist / Filework::Common::contains ----------------

TEST_F(Components_FileworkCommon, ObjectExist_FileAndDirAndMissing) {
    createFile("a.txt");
    createDir("subdir");

    ASSERT_TRUE(Filework::Common::objectExist(path("a.txt")));
    ASSERT_TRUE(Filework::Common::objectExist(path("subdir")));
    ASSERT_FALSE(Filework::Common::objectExist(path("missing.txt")));
}

TEST_F(Components_FileworkCommon, Contains_PresentAndAbsent) {
    createFile("a.txt");
    ASSERT_TRUE(Filework::Common::contains(testDir, "a.txt"));
    ASSERT_FALSE(Filework::Common::contains(testDir, "b.txt"));
}

TEST_F(Components_FileworkCommon, Contains_NotADirectory) {
    createFile("a.txt");
    ASSERT_FALSE(Filework::Common::contains(path("a.txt"), "a.txt"));
    ASSERT_FALSE(Filework::Common::contains(path("missing_dir"), "a.txt"));
}

// ---------------- Filework::Common::isReadable / isWritable ----------------

TEST_F(Components_FileworkCommon, IsReadable_FileAndDir) {
    createFile("a.txt", "data");
    createDir("subdir");

    ASSERT_TRUE(Filework::Common::isReadable(path("a.txt")));
    ASSERT_TRUE(Filework::Common::isReadable(path("subdir")));
}

TEST_F(Components_FileworkCommon, IsReadable_WriteOnlyFile) {
    createFile("a.txt", "data");
    std::filesystem::permissions(
        path("a.txt"),
        std::filesystem::perms::owner_write,
        std::filesystem::perm_options::replace);

    ASSERT_FALSE(Filework::Common::isReadable(path("a.txt")));

    std::filesystem::permissions(
        path("a.txt"),
        std::filesystem::perms::owner_all,
        std::filesystem::perm_options::replace);
}

TEST_F(Components_FileworkCommon, IsWritable_FileAndDir) {
    createFile("a.txt", "data");
    createDir("subdir");

    ASSERT_TRUE(Filework::Common::isWritable(path("a.txt")));
    ASSERT_TRUE(Filework::Common::isWritable(path("subdir")));
}

TEST_F(Components_FileworkCommon, IsWritable_ReadOnlyFile) {
    createFile("a.txt", "data");
    std::filesystem::permissions(
        path("a.txt"),
        std::filesystem::perms::owner_read,
        std::filesystem::perm_options::replace);

    ASSERT_TRUE(Filework::Common::isReadable(path("a.txt")));
    ASSERT_FALSE(Filework::Common::isWritable(path("a.txt")));

    std::filesystem::permissions(
        path("a.txt"),
        std::filesystem::perms::owner_all,
        std::filesystem::perm_options::replace);
}

// ---------------- Filework::Common::isAccesable ----------------

TEST_F(Components_FileworkCommon, IsAccesable_ExistingFileAndDir) {
    createFile("a.txt", "data");
    createDir("subdir");

    auto fileErr = Filework::Common::isAccesable(path("a.txt"));
    ASSERT_TRUE(fileErr) << fileErr.getDetailText();

    auto dirErr = Filework::Common::isAccesable(path("subdir"));
    ASSERT_TRUE(dirErr) << dirErr.getDetailText();
}

TEST_F(Components_FileworkCommon, IsAccesable_Missing) {
    auto err = Filework::Common::isAccesable(path("missing.txt"));
    ASSERT_FALSE(err) << err.getDetailText();
    ASSERT_FALSE(err.getDetailText().empty());
}

// ---------------- Counts ----------------

TEST_F(Components_FileworkCommon, ObjectCount_MixedContent) {
    createFile("a.txt");
    createFile("b.txt");
    createFile("c.txt");
    createFile("d.txt");
    createFile("e.txt");
    createDir("dir1");
    createDir("dir2");
    createDir("dir3");

    // 5 files, 3 dirs. In count error must be 10, 6, or 4
    ASSERT_EQ(static_cast<int>(Filework::Common::objectCount(testDir)), 8);
}

TEST_F(Components_FileworkCommon, ObjectCount_EmptyDir) {
    ASSERT_EQ(static_cast<int>(Filework::Common::objectCount(testDir)), 0);
}

TEST_F(Components_FileworkCommon, Counts_NonexistentDir) {
    ASSERT_EQ(static_cast<int>(Filework::Common::objectCount(path("missing"))), 0);
    ASSERT_EQ(static_cast<int>(Filework::Common::fileCount(path("missing"))), 0);
    ASSERT_EQ(static_cast<int>(Filework::Common::dirCount(path("missing"))), 0);
}

TEST_F(Components_FileworkCommon, FilesCount_OnlyRegularFiles) {
    createFile("a.txt");
    createFile("b.txt");
    createFile("c.txt");
    createFile("d.txt");
    createFile("e.txt");
    createDir("subdir1");
    createDir("subdir2");
    ASSERT_EQ(static_cast<int>(Filework::Common::fileCount(testDir)), 5);
}

TEST_F(Components_FileworkCommon, DirsCount_OnlyDirs) {
    createFile("a.txt");
    createFile("b.txt");
    createFile("c.txt");
    createDir("dir1");
    createDir("dir2");
    createDir("dir3");
    createDir("dir4");
    createDir("dir5");
    ASSERT_EQ(static_cast<int>(Filework::Common::dirCount(testDir)), 5);
}

// ---------------- getContentNames / getContentPaths ----------------

TEST_F(Components_FileworkCommon, GetContentNames_AllNames) {
    createFile("a.txt");
    createFile("b.log");
    createDir("subdir");

    auto names = Filework::Common::getContentNames(testDir);
    ASSERT_EQ(names.size(), 3);
    ASSERT_EQ(names[0], "a.txt");
    ASSERT_EQ(names[1], "b.log");
    ASSERT_EQ(names[2], "subdir");
}

TEST_F(Components_FileworkCommon, GetContentNames_WithRegexpFilter) {
    createFile("a.txt");
    createFile("b.txt");
    createFile("c.log");

    auto names = Filework::Common::getContentNames(testDir, ".*\\.txt");
    ASSERT_EQ(names.size(), 2);
    for (const auto& n : names) {
        ASSERT_NE(n.find(".txt"), std::string::npos);
    }
}

TEST_F(Components_FileworkCommon, GetContentNames_NonexistentDir) {
    auto names = Filework::Common::getContentNames(path("missing"));
    ASSERT_TRUE(names.empty());
}

TEST_F(Components_FileworkCommon, GetContentPaths_AllPaths) {
    createFile("a.txt");
    createFile("b.log");
    createDir("subdir");

    auto paths = Filework::Common::getContentPaths(testDir);
    ASSERT_EQ(paths.size(), 3u);
    for (const auto& p : paths) {
        ASSERT_TRUE(std::filesystem::exists(p));
        ASSERT_EQ(p.rfind(testDir, 0), 0); // префикс каталога
    }
}

TEST_F(Components_FileworkCommon, GetContentPaths_SortedAndNonexistentDir) {
    createFile("c.txt");
    createFile("a.txt");
    createDir("b_dir");

    auto paths = Filework::Common::getContentPaths(testDir);
    ASSERT_EQ(paths.size(), 3u);
    ASSERT_TRUE(std::is_sorted(paths.begin(), paths.end()));
    ASSERT_EQ(paths[0], path("a.txt"));
    ASSERT_EQ(paths[1], path("b_dir"));
    ASSERT_EQ(paths[2], path("c.txt"));

    ASSERT_TRUE(Filework::Common::getContentPaths(path("missing")).empty());
}

// ---------------- readFileData / saveFileData / appendFileData ----------------

TEST_F(Components_FileworkCommon, ReadData) {
    const std::string content = "hello world";
    createFile("test.txt", content);

    std::string out;
    auto err = Filework::Common::readFileData(path("test.txt"), out);
    ASSERT_TRUE(err) << err.getDetailText();
    ASSERT_EQ(out, content);
}

TEST_F(Components_FileworkCommon, ReadData_EmptyFile) {
    createFile("empty.txt");

    std::string out = "stale";
    auto err = Filework::Common::readFileData(path("empty.txt"), out);
    ASSERT_TRUE(err) << err.getDetailText();
    ASSERT_TRUE(out.empty());
}

TEST_F(Components_FileworkCommon, ReadData_DirectoryReportsFailure) {
    createDir("subdir");
    std::string out;
    auto err = Filework::Common::readFileData(path("subdir"), out);
    ASSERT_FALSE(err) << err.getDetailText();
    ASSERT_FALSE(err.getDetailText().empty());
}

TEST_F(Components_FileworkCommon, ReadData_NotReadableReportsFailure) {
    createFile("a.txt", "data");
    std::filesystem::permissions(
        path("a.txt"),
        std::filesystem::perms::owner_write,
        std::filesystem::perm_options::replace);

    std::string out;
    auto err = Filework::Common::readFileData(path("a.txt"), out);
    ASSERT_FALSE(err) << err.getDetailText();

    std::filesystem::permissions(
        path("a.txt"),
        std::filesystem::perms::owner_all,
        std::filesystem::perm_options::replace);
}

TEST_F(Components_FileworkCommon, SaveData) {
    const std::string content = "hello world";
    auto err = Filework::Common::saveFileData(path("f.txt"), content);
    ASSERT_TRUE(err) << err.getDetailText();

    std::string out;
    err = Filework::Common::readFileData(path("f.txt"), out);
    ASSERT_TRUE(err) << err.getDetailText();
    ASSERT_EQ(out, content);
}

TEST_F(Components_FileworkCommon, SaveData_EmptyContent) {
    auto err = Filework::Common::saveFileData(path("f.txt"), "");
    ASSERT_TRUE(err) << err.getDetailText();
    ASSERT_TRUE(std::filesystem::exists(path("f.txt")));
    ASSERT_EQ(std::filesystem::file_size(path("f.txt")), 0u);
}

TEST_F(Components_FileworkCommon, SaveData_LargerThanBuffer) {
    const auto content = makeContent(static_cast<std::size_t>(Filework::Common::getBufferSize()) * 2 + 5);
    auto err = Filework::Common::saveFileData(path("big.txt"), content);
    ASSERT_TRUE(err) << err.getDetailText();

    std::string out;
    err = Filework::Common::readFileData(path("big.txt"), out);
    ASSERT_TRUE(err) << err.getDetailText();
    ASSERT_EQ(out, content);
}

TEST_F(Components_FileworkCommon, SaveData_DirectoryReportsFailure) {
    createDir("subdir");
    auto err = Filework::Common::saveFileData(path("subdir"), "data");
    ASSERT_FALSE(err) << err.getDetailText();
    ASSERT_FALSE(err.getDetailText().empty());
}

TEST_F(Components_FileworkCommon, SaveData_ReadOnlyFileReportsFailure) {
    createFile("f.txt", "data");
    std::filesystem::permissions(
        path("f.txt"),
        std::filesystem::perms::owner_read,
        std::filesystem::perm_options::replace);

    auto err = Filework::Common::saveFileData(path("f.txt"), "new data");
    ASSERT_FALSE(err) << err.getDetailText();

    std::filesystem::permissions(
        path("f.txt"),
        std::filesystem::perms::owner_all,
        std::filesystem::perm_options::replace);
}

TEST_F(Components_FileworkCommon, ReadNonexistentFile_ReportsFailure) {
    std::string out;
    auto err = Filework::Common::readFileData(path("missing.txt"), out);
    ASSERT_FALSE(err) << err.getDetailText();
}

TEST_F(Components_FileworkCommon, ReplaceFileData_Overwrites) {
    auto err = Filework::Common::saveFileData(path("f.txt"), "original");
    ASSERT_TRUE(err) << err.getDetailText();
    std::string out;
    err = Filework::Common::readFileData(path("f.txt"), out);
    ASSERT_TRUE(err) << err.getDetailText();
    ASSERT_EQ(out, "original");

    // Replacement check
    out.clear();
    err = Filework::Common::saveFileData(path("f.txt"), "replaced");
    ASSERT_TRUE(err) << err.getDetailText();
    err = Filework::Common::readFileData(path("f.txt"), out);
    ASSERT_TRUE(err) << err.getDetailText();
    ASSERT_EQ(out, "replaced");
}

TEST_F(Components_FileworkCommon, AppendFileData_Appends) {
    auto err = Filework::Common::saveFileData(path("f.txt"), "first");
    ASSERT_TRUE(err) << err.getDetailText();
    std::string out;
    err = Filework::Common::readFileData(path("f.txt"), out);
    ASSERT_TRUE(err) << err.getDetailText();
    ASSERT_EQ(out, "first");

    out.clear();
    err = Filework::Common::appendFileData(path("f.txt"), " second");
    ASSERT_TRUE(err) << err.getDetailText();
    err = Filework::Common::readFileData(path("f.txt"), out);
    ASSERT_TRUE(err) << err.getDetailText();
    ASSERT_EQ(out, "first second");
}

TEST_F(Components_FileworkCommon, AppendFileData_CreatesMissingFile) {
    auto err = Filework::Common::appendFileData(path("new.txt"), "created");
    ASSERT_TRUE(err) << err.getDetailText();

    std::string out;
    err = Filework::Common::readFileData(path("new.txt"), out);
    ASSERT_TRUE(err) << err.getDetailText();
    ASSERT_EQ(out, "created");
}

TEST_F(Components_FileworkCommon, AppendFileData_DirectoryReportsFailure) {
    createDir("subdir");
    auto err = Filework::Common::appendFileData(path("subdir"), "data");
    ASSERT_FALSE(err) << err.getDetailText();
    ASSERT_FALSE(err.getDetailText().empty());
}

// ---------------- streamReadFileData ----------------

TEST_F(Components_FileworkCommon, StreamReadFileData_ReadsAllInChunks) {
    const auto content = makeContent(static_cast<std::size_t>(Filework::Common::getBufferSize()) * 2 + 17);
    createFile("big.txt", content);

    std::string out;
    std::size_t callCount = 0;
    auto err = Filework::Common::streamReadFileData(
        path("big.txt"),
        [&out, &callCount](const char* data, std::streamsize count) -> bool {
            ++callCount;
            out.append(data, static_cast<std::size_t>(count));
            return true;
        });

    ASSERT_TRUE(err) << err.getDetailText();
    ASSERT_EQ(out, content);
    ASSERT_GE(callCount, 3u);
}

TEST_F(Components_FileworkCommon, StreamReadFileData_EmptyFile) {
    createFile("empty.txt");

    std::string out;
    std::size_t callCount = 0;
    auto err = Filework::Common::streamReadFileData(
        path("empty.txt"),
        [&out, &callCount](const char* data, std::streamsize count) -> bool {
            ++callCount;
            out.append(data, static_cast<std::size_t>(count));
            return true;
        });

    ASSERT_TRUE(err) << err.getDetailText();
    ASSERT_TRUE(out.empty());
    ASSERT_EQ(callCount, 0u);
}

TEST_F(Components_FileworkCommon, StreamReadFileData_CallbackStopsReading) {
    const auto bufferSize = static_cast<std::size_t>(Filework::Common::getBufferSize());
    const auto content = makeContent(bufferSize * 2 + 5);
    createFile("big.txt", content);

    std::string out;
    auto err = Filework::Common::streamReadFileData(
        path("big.txt"),
        [&out](const char* data, std::streamsize count) -> bool {
            out.append(data, static_cast<std::size_t>(count));
            return false;
        });

    ASSERT_TRUE(err) << err.getDetailText();
    ASSERT_EQ(out.size(), bufferSize);
    ASSERT_EQ(out, content.substr(0, bufferSize));
}

TEST_F(Components_FileworkCommon, StreamReadFileData_DirectoryReportsFailure) {
    createDir("subdir");
    auto err = Filework::Common::streamReadFileData(
        path("subdir"),
        [](const char*, std::streamsize) -> bool { return true; });
    ASSERT_FALSE(err) << err.getDetailText();
    ASSERT_FALSE(err.getDetailText().empty());
}

TEST_F(Components_FileworkCommon, StreamReadFileData_MissingReportsFailure) {
    auto err = Filework::Common::streamReadFileData(
        path("missing.txt"),
        [](const char*, std::streamsize) -> bool { return true; });
    ASSERT_FALSE(err) << err.getDetailText();
}

// ---------------- streamWriteFileData ----------------

TEST_F(Components_FileworkCommon, StreamWriteFileData_WritesAll) {
    const std::string content = "hello stream";
    std::size_t written = 0;
    auto err = Filework::Common::streamWriteFileData(
        path("f.txt"),
        [&content, &written](char* buffer, std::streamsize& writeCount) -> bool {
            const auto left = std::min<std::size_t>(
                static_cast<std::size_t>(Filework::Common::getBufferSize()),
                content.size() - written);
            std::copy_n(content.data() + written, left, buffer);
            written += left;
            writeCount = static_cast<std::streamsize>(left);
            return left > 0;
        });

    ASSERT_TRUE(err) << err.getDetailText();

    std::string out;
    err = Filework::Common::readFileData(path("f.txt"), out);
    ASSERT_TRUE(err) << err.getDetailText();
    ASSERT_EQ(out, content);
}

TEST_F(Components_FileworkCommon, StreamWriteFileData_LargerThanBuffer) {
    const auto content = makeContent(static_cast<std::size_t>(Filework::Common::getBufferSize()) * 2 + 9);
    std::size_t written = 0;
    auto err = Filework::Common::streamWriteFileData(
        path("big.txt"),
        [&content, &written](char* buffer, std::streamsize& writeCount) -> bool {
            const auto left = std::min<std::size_t>(
                static_cast<std::size_t>(Filework::Common::getBufferSize()),
                content.size() - written);
            std::copy_n(content.data() + written, left, buffer);
            written += left;
            writeCount = static_cast<std::streamsize>(left);
            return left > 0;
        });

    ASSERT_TRUE(err) << err.getDetailText();

    std::string out;
    err = Filework::Common::readFileData(path("big.txt"), out);
    ASSERT_TRUE(err) << err.getDetailText();
    ASSERT_EQ(out, content);
}

TEST_F(Components_FileworkCommon, StreamWriteFileData_ReplacesExistingContent) {
    createFile("f.txt", "old content");

    const std::string content = "new";
    std::size_t written = 0;
    auto err = Filework::Common::streamWriteFileData(
        path("f.txt"),
        [&content, &written](char* buffer, std::streamsize& writeCount) -> bool {
            const auto left = content.size() - written;
            std::copy_n(content.data() + written, left, buffer);
            written += left;
            writeCount = static_cast<std::streamsize>(left);
            return left > 0;
        });

    ASSERT_TRUE(err) << err.getDetailText();

    std::string out;
    err = Filework::Common::readFileData(path("f.txt"), out);
    ASSERT_TRUE(err) << err.getDetailText();
    ASSERT_EQ(out, content);
}

TEST_F(Components_FileworkCommon, StreamWriteFileData_DirectoryReportsFailure) {
    createDir("subdir");
    auto err = Filework::Common::streamWriteFileData(
        path("subdir"),
        [](char*, std::streamsize& writeCount) -> bool {
            writeCount = 0;
            return false;
        });
    ASSERT_FALSE(err) << err.getDetailText();
    ASSERT_FALSE(err.getDetailText().empty());
}
