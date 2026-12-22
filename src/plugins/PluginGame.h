#ifndef PLUGINGAME_H
#define PLUGINGAME_H

#include <atomic>
#include <cstddef>
#include <memory>
#include <vector>

#include "../NDS.h"

namespace Plugins
{

/// The console running the game, as a plugin sees it.
///
/// In an online match, every player's computer runs the same consoles, which
/// must stay identical: a plugin may read the game, but not change it. Writes
/// then do nothing, so a plugin needs no code of its own for online play.
class GameAccess
{
public:
    GameAccess(melonDS::NDS* nds, bool readOnly)
        : GPU(nds->GPU), NDSCartSlot(nds->NDSCartSlot), PowerControl9(nds->PowerControl9),
          Console(nds), ReadOnly(readOnly) {}

    melonDS::u8  ARM7Read8 (melonDS::u32 addr) { return canRead(addr) ? Console->ARM7Read8(addr) : 0; }
    melonDS::u16 ARM7Read16(melonDS::u32 addr) { return canRead(addr) ? Console->ARM7Read16(addr) : 0; }
    melonDS::u32 ARM7Read32(melonDS::u32 addr) { return canRead(addr) ? Console->ARM7Read32(addr) : 0; }
    melonDS::u8  ARM9Read8 (melonDS::u32 addr) { return canRead(addr) ? Console->ARM9Read8(addr) : 0; }
    melonDS::u16 ARM9Read16(melonDS::u32 addr) { return canRead(addr) ? Console->ARM9Read16(addr) : 0; }
    melonDS::u32 ARM9Read32(melonDS::u32 addr) { return canRead(addr) ? Console->ARM9Read32(addr) : 0; }

    void ARM7Write8 (melonDS::u32 addr, melonDS::u8 val)  { if (!ReadOnly) Console->ARM7Write8(addr, val); }
    void ARM7Write16(melonDS::u32 addr, melonDS::u16 val) { if (!ReadOnly) Console->ARM7Write16(addr, val); }
    void ARM7Write32(melonDS::u32 addr, melonDS::u32 val) { if (!ReadOnly) Console->ARM7Write32(addr, val); }
    void ARM9Write8 (melonDS::u32 addr, melonDS::u8 val)  { if (!ReadOnly) Console->ARM9Write8(addr, val); }
    void ARM9Write16(melonDS::u32 addr, melonDS::u16 val) { if (!ReadOnly) Console->ARM9Write16(addr, val); }
    void ARM9Write32(melonDS::u32 addr, melonDS::u32 val) { if (!ReadOnly) Console->ARM9Write32(addr, val); }

    const melonDS::NDSCart::CartCommon* GetNDSCart() const { return NDSCartSlot.GetCart(); }

    /// The console itself, for what changes more than its memory: nullptr when
    /// the plugin may not change the game.
    melonDS::NDS* writableConsole() { return ReadOnly ? nullptr : Console; }

    const melonDS::GPU& GPU;
    const melonDS::NDSCart::NDSCartSlot& NDSCartSlot;
    const melonDS::u16& PowerControl9;

private:
    friend class GameHandle;

    // reading some I/O registers changes them, and a cartridge's answers may
    // depend on what was read before
    bool canRead(melonDS::u32 addr) const
    {
        if (!ReadOnly) return true;
        melonDS::u32 region = addr >> 24;
        return region != 0x04 && !(region >= 0x08 && region <= 0x0A);
    }

    melonDS::NDS* const Console;
    const bool ReadOnly;
};

/// What a plugin's `nds` is: used like a pointer to the console.
class GameHandle
{
public:
    void set(melonDS::NDS* nds, bool readOnly)
    {
        GameAccess* access = nullptr;
        if (nds)
        {
            // the interface's thread may be reading through the one before: keep it
            for (auto& a : All)
            {
                if (a->Console == nds && a->ReadOnly == readOnly)
                    access = a.get();
            }
            if (!access)
            {
                All.push_back(std::make_unique<GameAccess>(nds, readOnly));
                access = All.back().get();
            }
        }
        Current = access;
    }

    GameAccess* get() const { return Current; }
    GameAccess* operator->() const { return Current; }
    bool operator==(std::nullptr_t) const { return Current == nullptr; }
    bool operator!=(std::nullptr_t) const { return Current != nullptr; }

private:
    std::vector<std::unique_ptr<GameAccess>> All;
    std::atomic<GameAccess*> Current {nullptr};
};

}

#endif
