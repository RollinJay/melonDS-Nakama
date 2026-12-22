#pragma once

#include "../types.h"

namespace Plugins {
class GameAccess;
namespace AudioUtils {

using namespace melonDS;

class SSEQMuter {
public:
    SSEQMuter(GameAccess* in_nds, u16 bgmId, u32 songAddress, u32 songSize);

    void muteSongSequence();
    void muteSongSequenceV2();

private:
    void parseSequenceHeader();
    void readTrackEvent(uint32_t& curOffset, uint32_t endOffset);
    uint8_t readByte(const uint32_t offset) const;
    uint16_t readShort(const uint32_t offset) const;
    uint32_t readVarLen(uint32_t &offset, const uint32_t endOffset) const;

private:
    GameAccess* nds = nullptr;
    const u16 m_bgmId = 0;
    const u32 m_songAddress = 0;
    const u32 m_songSize = 0;

    bool m_bSequenceIsValid = false;
};

} // namespace AudioUtils
} // namespace Plugins
