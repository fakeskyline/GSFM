#include "gsfm/goldsrc_mdl.h"

#include <algorithm>
#include <cstring>
#include <limits>

namespace gsfm::goldsrc {
namespace {

constexpr std::uint32_t kStudioMagic = 0x54534449U; // "IDST" on disk
constexpr std::int32_t kStudioVersion = 10;
constexpr std::size_t kHeaderBytes = 244;

// GoldSrc Studio v10 header offsets (little-endian).
constexpr std::size_t kNameOffset = 8;
constexpr std::size_t kLengthOffset = 72;
constexpr std::size_t kBonesCountOffset = 140;
constexpr std::size_t kBonesIndexOffset = 144;
constexpr std::size_t kControllersCountOffset = 148;
constexpr std::size_t kControllersIndexOffset = 152;
constexpr std::size_t kSequencesCountOffset = 164;
constexpr std::size_t kSequencesIndexOffset = 168;
constexpr std::size_t kTexturesCountOffset = 180;
constexpr std::size_t kTexturesIndexOffset = 184;
constexpr std::size_t kSkinFamiliesOffset = 196;
constexpr std::size_t kBodyPartsCountOffset = 204;
constexpr std::size_t kBodyPartsIndexOffset = 208;
constexpr std::size_t kAttachmentsCountOffset = 212;
constexpr std::size_t kAttachmentsIndexOffset = 216;

bool ReadU32(const std::uint8_t* bytes, std::size_t size,
             std::size_t offset, std::uint32_t& value) {
    if (offset > size || size - offset < 4) return false;
    value = static_cast<std::uint32_t>(bytes[offset]) |
            (static_cast<std::uint32_t>(bytes[offset + 1]) << 8U) |
            (static_cast<std::uint32_t>(bytes[offset + 2]) << 16U) |
            (static_cast<std::uint32_t>(bytes[offset + 3]) << 24U);
    return true;
}

bool ReadI32(const std::uint8_t* bytes, std::size_t size,
             std::size_t offset, std::int32_t& value) {
    std::uint32_t raw = 0;
    if (!ReadU32(bytes, size, offset, raw)) return false;
    value = static_cast<std::int32_t>(raw);
    return true;
}

bool ValidateTable(const std::uint8_t* bytes, std::size_t length,
                   std::size_t countOffset, std::size_t indexOffset,
                   std::size_t recordSize, std::int32_t maxCount,
                   const char* label, std::string& error) {
    std::int32_t count = 0;
    std::int32_t index = 0;
    if (!ReadI32(bytes, length, countOffset, count) ||
        !ReadI32(bytes, length, indexOffset, index)) {
        error = std::string("Truncated ") + label + " table descriptor";
        return false;
    }
    if (count < 0 || count > maxCount) {
        error = std::string("Invalid ") + label + " count";
        return false;
    }
    if (count == 0) return true;
    if (index < static_cast<std::int32_t>(kHeaderBytes)) {
        error = std::string("Invalid ") + label + " table offset";
        return false;
    }
    const auto start = static_cast<std::size_t>(index);
    const auto records = static_cast<std::size_t>(count);
    if (records > (std::numeric_limits<std::size_t>::max() / recordSize)) {
        error = std::string("Oversized ") + label + " table";
        return false;
    }
    const auto bytesNeeded = records * recordSize;
    if (start > length || bytesNeeded > length - start) {
        error = std::string("Out-of-file ") + label + " table";
        return false;
    }
    return true;
}

std::string ReadModelName(const std::uint8_t* bytes, std::size_t size) {
    const auto available = std::min<std::size_t>(64, size - kNameOffset);
    const char* start = reinterpret_cast<const char*>(bytes + kNameOffset);
    std::size_t length = 0;
    while (length < available && start[length] != '\0') ++length;
    return std::string(start, length);
}

} // namespace

bool InspectStudioMdl(const std::uint8_t* bytes, std::size_t size,
                      MdlSummary& summary, std::string& error) {
    summary = {};
    error.clear();
    if (bytes == nullptr || size < kHeaderBytes) {
        error = "File is too small to contain a GoldSrc Studio header";
        return false;
    }

    std::uint32_t magic = 0;
    std::int32_t version = 0;
    std::int32_t declaredLength = 0;
    if (!ReadU32(bytes, size, 0, magic) ||
        !ReadI32(bytes, size, 4, version) ||
        !ReadI32(bytes, size, kLengthOffset, declaredLength)) {
        error = "Truncated Studio header";
        return false;
    }
    if (magic != kStudioMagic) {
        error = "Not a GoldSrc Studio MDL (missing IDST signature)";
        return false;
    }
    if (version != kStudioVersion) {
        error = "Unsupported Studio version: " + std::to_string(version) +
                " (expected GoldSrc v10)";
        return false;
    }
    if (declaredLength < static_cast<std::int32_t>(kHeaderBytes) ||
        static_cast<std::size_t>(declaredLength) > size) {
        error = "Invalid MDL file length";
        return false;
    }

    const auto length = static_cast<std::size_t>(declaredLength);
    if (!ValidateTable(bytes, length, kBonesCountOffset, kBonesIndexOffset,
                       112, 128, "bone", error) ||
        !ValidateTable(bytes, length, kControllersCountOffset, kControllersIndexOffset,
                       24, 32, "bone controller", error) ||
        !ValidateTable(bytes, length, kSequencesCountOffset, kSequencesIndexOffset,
                       176, 256, "sequence", error) ||
        !ValidateTable(bytes, length, kTexturesCountOffset, kTexturesIndexOffset,
                       80, 256, "texture", error) ||
        !ValidateTable(bytes, length, kBodyPartsCountOffset, kBodyPartsIndexOffset,
                       76, 32, "body part", error) ||
        !ValidateTable(bytes, length, kAttachmentsCountOffset, kAttachmentsIndexOffset,
                       88, 64, "attachment", error)) {
        return false;
    }

    summary.name = ReadModelName(bytes, length);
    summary.version = version;
    summary.fileLength = declaredLength;
    ReadI32(bytes, length, kBonesCountOffset, summary.bones);
    ReadI32(bytes, length, kControllersCountOffset, summary.boneControllers);
    ReadI32(bytes, length, kSequencesCountOffset, summary.sequences);
    ReadI32(bytes, length, kTexturesCountOffset, summary.textures);
    ReadI32(bytes, length, kSkinFamiliesOffset, summary.skinFamilies);
    ReadI32(bytes, length, kBodyPartsCountOffset, summary.bodyParts);
    ReadI32(bytes, length, kAttachmentsCountOffset, summary.attachments);
    return true;
}

} // namespace gsfm::goldsrc
