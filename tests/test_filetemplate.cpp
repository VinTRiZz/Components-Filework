#include <gtest/gtest.h>

#include <Components/Filework/FileTemplate.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

namespace {

class MinimalFileTemplate : public Filework::FileTemplate {
public:
    using Filework::FileTemplate::setExpectedHeaderSize;
    using Filework::FileTemplate::setHeaderDelimiter;
    using Filework::FileTemplate::setReadBufferSize;

    std::string readData;
    std::string saveData;
    mutable std::size_t savePos {0};
    mutable int savePartCalls {0};
    int readPartCalls {0};

    bool callProcessReadDataPart(const char* buffer, const std::size_t byteCount) {
        return processReadDataPart(buffer, byteCount);
    }

    std::optional<int64_t> callProcessSaveDataPart(const std::size_t bufferSize,
                                                   std::string* writtenData = nullptr) const {
        std::vector<char> buffer(bufferSize, '\0');
        const auto result = processSaveDataPart(buffer.data(), bufferSize);
        if (writtenData && result.has_value() && result.value() > 0) {
            writtenData->append(buffer.data(), static_cast<std::size_t>(result.value()));
        }
        return result;
    }

protected:
    bool processReadDataPart(const char* readBuffer, const std::size_t byteCount) override {
        ++readPartCalls;
        readData.append(readBuffer, byteCount);
        return true;
    }

    std::optional<int64_t> processSaveDataPart(char* writeBuffer, const std::size_t bufferSize) const override {
        ++savePartCalls;
        if (savePos >= saveData.size()) {
            return std::nullopt;
        }
        const auto chunk = std::min({saveData.size() - savePos, bufferSize, std::size_t{16}});
        std::copy_n(saveData.data() + savePos, chunk, writeBuffer);
        savePos += chunk;
        return static_cast<int64_t>(chunk);
    }
};

class HeaderedFileTemplate : public MinimalFileTemplate {
public:
    Filework::FileTemplate::fileHeader_t generateHeader() const override {
        return {{"HDR", {0x01, 0x02}}};
    }
};

class RecordingFileTemplate : public MinimalFileTemplate {
public:
    bool prepareFails {false};
    bool callbackFails {false};
    int prepareCalls {0};
    int callbackCalls {0};
    int processHeaderCalls {0};

    ExtraClasses::ErrorObject filePrepare(const std::string_view&, bool) override {
        ++prepareCalls;
        if (prepareFails) {
            return {ExtraClasses::SystemFileError, "prepare failed"};
        }
        return ExtraClasses::Ok;
    }

    ExtraClasses::ErrorObject fileCallback(const std::string_view&, bool) override {
        ++callbackCalls;
        if (callbackFails) {
            return {ExtraClasses::SystemFileError, "callback failed"};
        }
        return ExtraClasses::Ok;
    }

    ExtraClasses::ErrorObject processHeader(const fileHeader_t&) override {
        ++processHeaderCalls;
        return ExtraClasses::Ok;
    }
};

} // namespace

class Components_FileworkFileTemplate : public ::testing::Test {
protected:
    const std::string testDir = "filetemplate_test_dir";
    const std::size_t headerSize = 4;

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

    void createFile(const std::string& name, const std::string& content) {
        std::ofstream file(path(name), std::ios_base::binary | std::ios_base::trunc);
        file.write(content.data(), static_cast<std::streamsize>(content.size()));
    }

    // File body that FileTemplate can parse: zero-filled header + payload
    void createTemplatedFile(const std::string& name, const std::string& payload) const {
        std::string content(headerSize, '\0');
        content += payload;
        std::ofstream file(path(name), std::ios_base::binary | std::ios_base::trunc);
        file.write(content.data(), static_cast<std::streamsize>(content.size()));
    }

    std::string readFileBytes(const std::string& name) const {
        std::ifstream file(path(name), std::ios_base::binary | std::ios_base::in);
        return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    }

    void prepareForRead(MinimalFileTemplate& fileTemplate, std::size_t readBufferSize = 4) const {
        fileTemplate.setExpectedHeaderSize(headerSize);
        fileTemplate.setReadBufferSize(readBufferSize);
    }
};

// ---------------- filePrepare ----------------

TEST_F(Components_FileworkFileTemplate, FilePrepare_ReturnsOk) {
    MinimalFileTemplate fileTemplate;

    auto readErr = fileTemplate.filePrepare(path("any.bin"), true);
    ASSERT_TRUE(readErr) << readErr.getDetailText();

    auto writeErr = fileTemplate.filePrepare(path("any.bin"), false);
    ASSERT_TRUE(writeErr) << writeErr.getDetailText();
}

// ---------------- fileCallback ----------------

TEST_F(Components_FileworkFileTemplate, FileCallback_ReturnsOk) {
    MinimalFileTemplate fileTemplate;

    auto readErr = fileTemplate.fileCallback(path("any.bin"), true);
    ASSERT_TRUE(readErr) << readErr.getDetailText();

    auto writeErr = fileTemplate.fileCallback(path("any.bin"), false);
    ASSERT_TRUE(writeErr) << writeErr.getDetailText();
}

// ---------------- generateHeader / processHeader ----------------

TEST_F(Components_FileworkFileTemplate, GenerateHeader_DefaultIsEmpty) {
    MinimalFileTemplate fileTemplate;

    const auto header = fileTemplate.generateHeader();
    ASSERT_TRUE(header.empty());
}

TEST_F(Components_FileworkFileTemplate, ProcessHeader_ReturnsOk) {
    MinimalFileTemplate fileTemplate;

    Filework::FileTemplate::fileHeader_t header;
    header["name"] = {1, 2, 3};
    header["empty"] = {};

    auto err = fileTemplate.processHeader(header);
    ASSERT_TRUE(err) << err.getDetailText();

    auto emptyErr = fileTemplate.processHeader({});
    ASSERT_TRUE(emptyErr) << emptyErr.getDetailText();
}

// ---------------- setters ----------------

TEST_F(Components_FileworkFileTemplate, SetReadBufferSize_NoThrow) {
    MinimalFileTemplate fileTemplate;

    EXPECT_NO_THROW(fileTemplate.setReadBufferSize(16));
    EXPECT_NO_THROW(fileTemplate.setReadBufferSize(0));
    EXPECT_NO_THROW(fileTemplate.setReadBufferSize(4096));
}

TEST_F(Components_FileworkFileTemplate, SetHeaderDelimiter_NoThrow) {
    MinimalFileTemplate fileTemplate;

    EXPECT_NO_THROW(fileTemplate.setHeaderDelimiter({0xAA, 0xBB}));
    EXPECT_NO_THROW(fileTemplate.setHeaderDelimiter({}));
}

TEST_F(Components_FileworkFileTemplate, SetExpectedHeaderSize_NoThrow) {
    MinimalFileTemplate fileTemplate;

    EXPECT_NO_THROW(fileTemplate.setExpectedHeaderSize(0));
    EXPECT_NO_THROW(fileTemplate.setExpectedHeaderSize(4));
}

// ---------------- processReadDataPart / processSaveDataPart ----------------

TEST_F(Components_FileworkFileTemplate, ProcessReadDataPart_AccumulatesData) {
    MinimalFileTemplate fileTemplate;

    ASSERT_TRUE(fileTemplate.callProcessReadDataPart("abc", 3));
    ASSERT_TRUE(fileTemplate.callProcessReadDataPart("de", 2));

    ASSERT_EQ(fileTemplate.readData, "abcde");
    ASSERT_EQ(fileTemplate.readPartCalls, 2);
}

TEST_F(Components_FileworkFileTemplate, ProcessSaveDataPart_ReturnsChunksUntilExhausted) {
    MinimalFileTemplate fileTemplate;
    fileTemplate.saveData = "abcdef";

    std::string written;

    auto first = fileTemplate.callProcessSaveDataPart(2, &written);
    ASSERT_TRUE(first.has_value());
    ASSERT_EQ(first.value(), 2);

    auto second = fileTemplate.callProcessSaveDataPart(2, &written);
    ASSERT_TRUE(second.has_value());
    ASSERT_EQ(second.value(), 2);

    auto third = fileTemplate.callProcessSaveDataPart(2, &written);
    ASSERT_TRUE(third.has_value());
    ASSERT_EQ(third.value(), 2);

    auto end = fileTemplate.callProcessSaveDataPart(2, &written);
    ASSERT_FALSE(end.has_value());
    ASSERT_EQ(fileTemplate.savePartCalls, 4);
    ASSERT_EQ(written, fileTemplate.saveData);
}

// ---------------- saveFile ----------------

TEST_F(Components_FileworkFileTemplate, SaveFile_WritesAllPartsAndCallsCallback) {
    createFile("target.bin", "old content");

    MinimalFileTemplate fileTemplate;
    fileTemplate.saveData = "hello";

    auto err = fileTemplate.saveFile(path("target.bin"));
    ASSERT_TRUE(err) << err.getDetailText();

    ASSERT_EQ(fileTemplate.savePartCalls, 2); // one data part + end marker
    ASSERT_TRUE(fileTemplate.getError().isOk()) << fileTemplate.getError().getDetailText();
}

TEST_F(Components_FileworkFileTemplate, SaveFile_WritesPayloadToTargetFile) {
    createFile("target.bin", "old content");

    MinimalFileTemplate fileTemplate;
    fileTemplate.saveData = "hello";

    auto err = fileTemplate.saveFile(path("target.bin"));
    ASSERT_TRUE(err) << err.getDetailText();

    ASSERT_EQ(readFileBytes("target.bin"), "hello");
}

TEST_F(Components_FileworkFileTemplate, SaveFile_WritesHeaderAndPayloadToTargetFile) {
    createFile("target.bin", "");

    HeaderedFileTemplate fileTemplate;
    fileTemplate.saveData = "payload";
    fileTemplate.setExpectedHeaderSize(5); // "HDR" + 2 header bytes

    auto err = fileTemplate.saveFile(path("target.bin"));
    ASSERT_TRUE(err) << err.getDetailText();

    std::string expected {"HDR"};
    expected.push_back(static_cast<char>(0x01));
    expected.push_back(static_cast<char>(0x02));
    expected += "payload";

    ASSERT_EQ(readFileBytes("target.bin"), expected);
}

TEST_F(Components_FileworkFileTemplate, SaveFile_MissingFileReportsFailure) {
    MinimalFileTemplate fileTemplate;
    fileTemplate.saveData = "hello";

    auto err = fileTemplate.saveFile(path("missing.bin"));
    ASSERT_FALSE(err) << err.getDetailText();
    ASSERT_FALSE(err.getDetailText().empty());
}

TEST_F(Components_FileworkFileTemplate, SaveFile_ReturnsPrepareError) {
    createFile("target.bin", "old content");

    RecordingFileTemplate fileTemplate;
    fileTemplate.saveData = "hello";
    fileTemplate.prepareFails = true;

    auto err = fileTemplate.saveFile(path("target.bin"));
    ASSERT_FALSE(err) << err.getDetailText();
    ASSERT_EQ(fileTemplate.prepareCalls, 1);
    ASSERT_EQ(fileTemplate.callbackCalls, 0);
    ASSERT_EQ(fileTemplate.savePartCalls, 0);
}

TEST_F(Components_FileworkFileTemplate, SaveFile_ReturnsCallbackError) {
    createFile("target.bin", "old content");

    RecordingFileTemplate fileTemplate;
    fileTemplate.saveData = "hello";
    fileTemplate.callbackFails = true;

    auto err = fileTemplate.saveFile(path("target.bin"));
    ASSERT_FALSE(err) << err.getDetailText();
    ASSERT_EQ(fileTemplate.prepareCalls, 1);
    ASSERT_EQ(fileTemplate.callbackCalls, 1);
}

// ---------------- readFile ----------------

TEST_F(Components_FileworkFileTemplate, ReadFile_ReadsPayload) {
    const std::string payload = "abcdefgh";
    createTemplatedFile("source.bin", payload);

    MinimalFileTemplate fileTemplate;
    prepareForRead(fileTemplate, 4);

    auto err = fileTemplate.readFile(path("source.bin"));
    ASSERT_TRUE(err) << err.getDetailText();

    ASSERT_EQ(fileTemplate.readData, payload);
    ASSERT_GE(fileTemplate.readPartCalls, 1);
}

TEST_F(Components_FileworkFileTemplate, ReadFile_ReadsExactBytesFromDisk) {
    std::string payload;
    payload.push_back('\0');
    payload.push_back(static_cast<char>(0x01));
    payload.push_back(static_cast<char>(0xFE));
    payload.push_back(static_cast<char>(0xFF));
    payload += "end";
    createTemplatedFile("source.bin", payload);

    MinimalFileTemplate fileTemplate;
    prepareForRead(fileTemplate, 3);

    auto err = fileTemplate.readFile(path("source.bin"));
    ASSERT_TRUE(err) << err.getDetailText();

    ASSERT_EQ(fileTemplate.readData.size(), payload.size());
    ASSERT_EQ(fileTemplate.readData, payload);
}

TEST_F(Components_FileworkFileTemplate, ReadFile_CallsHooksAndProcessHeader) {
    const std::string payload = "payload";
    createTemplatedFile("source.bin", payload);

    RecordingFileTemplate fileTemplate;
    prepareForRead(fileTemplate);

    auto err = fileTemplate.readFile(path("source.bin"));
    ASSERT_TRUE(err) << err.getDetailText();

    ASSERT_EQ(fileTemplate.readData, payload);
    ASSERT_EQ(fileTemplate.prepareCalls, 1);
    ASSERT_EQ(fileTemplate.callbackCalls, 1);
    ASSERT_EQ(fileTemplate.processHeaderCalls, 1);
}

TEST_F(Components_FileworkFileTemplate, ReadFile_MissingFileReportsFailure) {
    MinimalFileTemplate fileTemplate;
    prepareForRead(fileTemplate);

    auto err = fileTemplate.readFile(path("missing.bin"));
    ASSERT_FALSE(err) << err.getDetailText();
    ASSERT_FALSE(err.getDetailText().empty());
}

TEST_F(Components_FileworkFileTemplate, ReadFile_DirectoryReportsFailure) {
    std::filesystem::create_directories(path("subdir"));

    MinimalFileTemplate fileTemplate;
    prepareForRead(fileTemplate);

    auto err = fileTemplate.readFile(path("subdir"));
    ASSERT_FALSE(err) << err.getDetailText();
}

TEST_F(Components_FileworkFileTemplate, ReadFile_ReturnsCallbackError) {
    createTemplatedFile("source.bin", "payload");

    RecordingFileTemplate fileTemplate;
    prepareForRead(fileTemplate);
    fileTemplate.callbackFails = true;

    auto err = fileTemplate.readFile(path("source.bin"));
    ASSERT_FALSE(err) << err.getDetailText();
    ASSERT_EQ(fileTemplate.prepareCalls, 1);
    ASSERT_EQ(fileTemplate.callbackCalls, 1);
}
