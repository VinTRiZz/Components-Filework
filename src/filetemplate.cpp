#include "filetemplate.hpp"

#include "temporaryfile.hpp"
#include "common.hpp"

#include <fstream>
#include <filesystem>

#include <cstring>

namespace Filework {

ExtraClasses::ErrorObject FileTemplate::filePrepare([[maybe_unused]] const std::string_view &iFile,
                               [[maybe_unused]] bool isReading)
{
    return ExtraClasses::Ok;
}

ExtraClasses::ErrorObject FileTemplate::fileCallback([[maybe_unused]] const std::string_view &iFile,
                                [[maybe_unused]] bool isReading)
{
    return ExtraClasses::Ok;
}

FileTemplate::fileHeader_t FileTemplate::generateHeader() const
{
    return {};
}

ExtraClasses::ErrorObject FileTemplate::processHeader([[maybe_unused]] const fileHeader_t &hdr)
{
    return ExtraClasses::Ok;
}

ExtraClasses::ErrorObject FileTemplate::saveFile(const std::string_view &filePath, bool secureSave)
{
    auto prepareResult = filePrepare(filePath, false);
    if (!prepareResult.isOk()) { return prepareResult; }

    // Check file for validance
    auto isacc = Common::isAccessable(filePath);
    if (!isacc.isOk()) {
        return isacc;
    }
    if (std::filesystem::status(filePath).type() == std::filesystem::file_type::directory) {
        return {ExtraClasses::SystemFileError,
                std::string("Is directory. Path: \"") + std::string(filePath) + "\""};
    }
    if (!Common::isReadable(filePath)) {
        return {ExtraClasses::SystemFileError,
                std::string("File not readable. Path: \"") + std::string(filePath) + "\""};
    }

    TemporaryFile outputFile;
    outputFile.setSecureMode(secureSave);
    if (!outputFile.setTargetFile(std::string(filePath), false)) {
        m_error = {ExtraClasses::ErrorCode::SystemFileError,
                   std::string("FileTemplate: Failed to open target file for save: ") + strerror(errno)};
        return m_error;
    }

    std::size_t currentHeaderSize {};
    for (auto& [name, value] : generateHeader()) {
        currentHeaderSize += name.size() + value.size();
        if (currentHeaderSize > m_expectedHeaderSize) {
            m_error = {ExtraClasses::ErrorCode::LogicalInvalidValue,
                       "FileTemplate: Expected header size exceed"};
            return m_error;
        }
        outputFile.write(name.data(), name.size());
        outputFile.write(reinterpret_cast<char*>(value.data()), value.size());
        outputFile.flush();
    }

    char buffer [m_bufferSize];
    while (!outputFile.bad()) {
        auto bytesToWriteOpt = processSaveDataPart(buffer, m_bufferSize);
        if (!bytesToWriteOpt.has_value()) { break; }
        if (bytesToWriteOpt.value() >= m_bufferSize ||
            bytesToWriteOpt.value() <= 0) {
            m_error = {ExtraClasses::ErrorCode::LogicalInvalidValue,
                       "FileTemplate: Internal error (invalid byte count to write)"};
            return m_error;
        }
        outputFile.write(buffer, bytesToWriteOpt.value());
        outputFile.flush();
    }
    outputFile.accept();
    return fileCallback(filePath, false);
}

ExtraClasses::ErrorObject FileTemplate::readFile(const std::string_view &filePath)
{
    auto prepareResult = filePrepare(filePath, true);
    if (!prepareResult.isOk()) { return prepareResult; }

    // Check file for validance
    auto isacc = Common::isAccessable(filePath);
    if (!isacc.isOk()) {
        return isacc;
    }
    if (std::filesystem::status(filePath).type() == std::filesystem::file_type::directory) {
        return {ExtraClasses::SystemFileError,
                std::string("Is directory. Path: \"") + std::string(filePath) + "\""};
    }
    if (!Common::isReadable(filePath)) {
        return {ExtraClasses::SystemFileError,
                std::string("File not readable. Path: \"") + std::string(filePath) + "\""};
    }

    std::ifstream iFile(std::string(filePath), std::ios::binary | std::ios::in);
    if (!iFile.is_open()) {
        return {ExtraClasses::SystemFileError,
                std::string("File open error. Path: \"") + std::string(filePath) + "\""};
    }

    // Read header
    {
        char headerBuffer [m_expectedHeaderSize];
        auto readCnt = iFile.readsome(headerBuffer, m_expectedHeaderSize);
        if (readCnt < 0) {
            m_error = {ExtraClasses::ErrorCode::SystemFileError,
                       std::string("FileTemplate: I/O error: ") + strerror(errno)};
            return m_error;
        } else if (readCnt != m_expectedHeaderSize) {
            m_error = {ExtraClasses::ErrorCode::SystemFileError,
                       "FileTemplate: Invalid header size"};
            return m_error;
        }

        fileHeader_t header;
        auto currentDelim =
            std::search(
                headerBuffer, headerBuffer + m_expectedHeaderSize,
                m_headerDelimiter.data(), m_headerDelimiter.data() + m_headerDelimiter.size(),
                std::equal_to{}
                );
        auto nextDelim =
            std::search(
                currentDelim + m_headerDelimiter.size(), headerBuffer + m_expectedHeaderSize,
                m_headerDelimiter.data(), m_headerDelimiter.data() + m_headerDelimiter.size(),
                std::equal_to{}
                );
        bool isInPairValue {false};
        std::string currentName;
        while (nextDelim != headerBuffer + m_expectedHeaderSize) {
            nextDelim =
                std::search(
                    headerBuffer, headerBuffer + m_expectedHeaderSize,
                    m_headerDelimiter.data(), m_headerDelimiter.data() + m_headerDelimiter.size(),
                    std::equal_to{}
                    );
            if (isInPairValue) {
                header[currentName] = {currentDelim, nextDelim};
            } else {
                currentName = std::string(currentDelim, nextDelim);
            }
            isInPairValue = !isInPairValue;
            currentDelim =
                std::search(
                    headerBuffer, headerBuffer + m_expectedHeaderSize,
                    m_headerDelimiter.data(), m_headerDelimiter.data() + m_headerDelimiter.size(),
                    std::equal_to{}
                    );
        }
        if (!processHeader(header)) {
            return m_error;
        }
    }

    // If error with size occurs here, set COMPONENTS_READ_BUFFER_SIZE in CMake to 65535 or other size
    std::array<char, COMPONENTS_READ_BUFFER_SIZE> buffer;
    while (iFile) {
        iFile.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
        const std::streamsize bytesRead = iFile.gcount();

        if ((bytesRead <= 0) || !processReadDataPart(buffer.data(), bytesRead)) {
            break;
        }
    }
    if (iFile.bad()) {
        return {ExtraClasses::SystemFileError,
                std::string("Critical I/O error. Path: \"") + std::string(filePath) + "\""};
    }
    if (iFile.fail() && !iFile.eof()) {
        return {ExtraClasses::SystemFileError,
                std::string("Logical read error. Path: \"") + std::string(filePath) + "\""};
    }

    iFile.close();
    return fileCallback(filePath, true);
}

void FileTemplate::setReadBufferSize(const std::size_t bufferSize)
{
    m_bufferSize = bufferSize;
}

void FileTemplate::setHeaderDelimiter(std::vector<uint8_t> &&delim)
{
    m_headerDelimiter = std::move(delim);
}

void FileTemplate::setExpectedHeaderSize(const std::size_t headerSize)
{
    m_expectedHeaderSize = headerSize;
}



}