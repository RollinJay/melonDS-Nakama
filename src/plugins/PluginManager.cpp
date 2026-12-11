#include "PluginManager.h"

#include "PluginKingdomHeartsDays.h"
#include "PluginKingdomHeartsReCoded.h"
#include "PluginHarvestMoonDsCute.h"
#include "PluginMetroidPrimeHunters.h"
#include "PluginTemplateLua.h"

#define LOAD_PLUGINS \
    LOAD_PLUGIN(PluginKingdomHeartsDays) \
    LOAD_PLUGIN(PluginKingdomHeartsReCoded) \
    LOAD_PLUGIN(PluginHarvestMoonDsCute) \
    LOAD_PLUGIN(PluginMetroidPrimeHunters) \
    LOAD_PLUGIN(PluginTemplateLua)

namespace Plugins
{

struct IFactory { 
    virtual ~IFactory() = default;
    virtual bool isCart(u32 gameCode) = 0;
    virtual Plugin* create(u32 gameCode) = 0;
};

template< typename Type > struct Factory : public IFactory {
   bool isCart(u32 gameCode) override {
      return Type::isCart(gameCode);
   }
   Type* create(u32 gameCode) override {
      return new Type(gameCode);
   }
};

#define LOAD_PLUGIN(x) new Factory<x>,
IFactory* factories[] = {LOAD_PLUGINS};
#undef LOAD_PLUGIN

Plugin* PluginManager::load(u32 gameCode) {
    Plugin* plugin = nullptr;
    // 0: no game, or a homebrew without a game code (and the value plugins give
    // to the regions they do not support)
    if (gameCode != 0) {
        for (IFactory* factory : factories) {
            if (factory->isCart(gameCode)) {
                plugin = factory->create(gameCode);
                break;
            }
        }
    }
    if (plugin == nullptr) {
        plugin = new PluginDefault(gameCode);
    }

    return plugin;
}

}