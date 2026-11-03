#pragma once

#include <optional>
#include <string>
#include <vector>
#include <unordered_map>

#include <stdint.h>

#include <Components/ExtraClasses/Error.h>

namespace Filework {

/**
 * @brief The FileTemplate class File
 */
class FileTemplate : public ExtraClasses::ErrorUserBase<ExtraClasses::ErrorObject>
{
public:
    using byteArray_t = std::vector<uint8_t>;
    using fileHeader_t = std::unordered_map<std::string, byteArray_t>;

    // Called before / after file opening / closing
    virtual ExtraClasses::ErrorObject filePrepare(const std::string_view& iFile, bool isReading);

    // Called after file reading completing or error during process
    virtual ExtraClasses::ErrorObject fileCallback(const std::string_view& iFile, bool isReading);

    // Generate map with file metadata contents
    virtual fileHeader_t                generateHeader() const;
    virtual ExtraClasses::ErrorObject   processHeader(const fileHeader_t& hdr);

    // Used to save / load file
    ExtraClasses::ErrorObject saveFile(const std::string_view& filePath, bool secureSave = false);
    ExtraClasses::ErrorObject readFile(const std::string_view& filePath);

private:
    std::size_t m_bufferSize {9128};
    std::vector<uint8_t> m_headerDelimiter {0x0, 0x0, 0x0, 0x0};
    std::size_t m_expectedHeaderSize {0};

protected:
    void setReadBufferSize(const std::size_t bufferSize);
    void setHeaderDelimiter(std::vector<uint8_t>&& delim);
    void setExpectedHeaderSize(const std::size_t headerSize);

    /**
     * @brief processReadDataPart   Process data part read from file
     * @param readBuffer            Buffer with data read
     * @param byteCount             Count of bytes read
     * @return                      Must return true if read succeed
     */
    virtual bool processReadDataPart(const char* readBuffer,
                                     const std::size_t byteCount) = 0;

    /**
     * @brief processSaveDataPart   Requrest bytes to save
     * @param writeBuffer
     * @param bufferSize
     * @return
     */
    virtual std::optional<int64_t> processSaveDataPart(const char* writeBuffer,
                                     const std::size_t bufferSize) const = 0;
};

}