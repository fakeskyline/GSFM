#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace gsfm::goldsrc {

struct MdlSummary {
    std::string name;
    std::int32_t version = 0;
    std::int32_t fileLength = 0;
    std::int32_t bones = 0;
    std::int32_t boneControllers = 0;
    std::int32_t sequences = 0;
    std::int32_t textures = 0;
    std::int32_t skinFamilies = 0;
    std::int32_t bodyParts = 0;
    std::int32_t attachments = 0;
};

bool InspectStudioMdl(const std::uint8_t* bytes, std::size_t size,
                      MdlSummary& summary, std::string& error);

} // namespace gsfm::goldsrc
