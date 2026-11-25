#include "server/channel/npc_shop.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "game/field/field.h"
#include "game/field/field_manager.h"
#include "game/field/pool/npc_pool.h"
#include "game/npc/npc.h"
#include "game/shop/shop.h"
#include "script/script_engine.h"
#include "script/script_library.h"
#include "script/script_resolver.h"
#include "script/script_type.h"
#include "server/channel/channel_server.h"
#include "user/inventory/user_shop.h"
#include "user/script/user_conversation.h"
#include "user/user.h"
#include "util/log.h"
#include "wz/npc_info.h"

namespace lonems::server {

namespace {

bool HasNpcScript(ChannelServer& server, const int32_t template_id) {
  const script::ScriptSnapshot& scripts =
      server.field_manager().script_engine().snapshot();
  const std::vector<std::string> names = script::NpcScriptNames(
      template_id, wz::NpcInfo::Get().GetNpcTemplate(template_id),
      script::ScriptDate(std::chrono::system_clock::now()));
  for (const std::string& name : names) {
    if (scripts.Find({.type = script::ScriptType::kNpc, .name = name}) !=
        nullptr) {
      return true;
    }
  }
  return false;
}

bool Open(ChannelServer& server, user::User& user,
          const game::shop::NpcShop& shop, const int32_t npc_template_id,
          const std::optional<uint32_t> npc_object_id) {
  if (!user.shop().OpenShop(server.shops(), shop, npc_template_id,
                            npc_object_id)) {
    util::LogDebug("[Shop] {} could not open shop {}: one is already open",
                   user.character_id(), shop.shop_id);
    return false;
  }
  util::LogDebug("[Shop] {} opened shop {} (npc {})", user.character_id(),
                 shop.shop_id, npc_template_id);
  return true;
}

}  // namespace

bool OpenNpcShop(ChannelServer& server, user::User& user,
                 const int32_t npc_template_id,
                 const std::optional<int32_t> shop_id) {
  const game::shop::ShopInfo& shops = *server.shops();
  const game::shop::NpcShop* shop =
      shop_id ? shops.GetShop(*shop_id) : shops.GetShopByNpc(npc_template_id);
  if (shop == nullptr) {
    util::LogWarn("[Shop] npc {} has no shop {} (add data/shop/{}.toml)",
                  npc_template_id, shop_id.value_or(npc_template_id),
                  shop_id.value_or(npc_template_id));
    return false;
  }
  std::optional<uint32_t> object_id;
  if (const game::field::Field* field = user.field(); field != nullptr) {
    const game::npc::Npc* npc =
        field->npc_pool().Find(user.conversation().selected_npc_object_id());
    if (npc != nullptr && npc->template_id() == npc_template_id) {
      object_id = user.conversation().selected_npc_object_id();
    }
  }
  const int32_t header_npc =
      npc_template_id != 0 ? npc_template_id : shop->default_npc();
  return Open(server, user, *shop, header_npc, object_id);
}

bool TryOpenShopForNpc(ChannelServer& server, user::User& user,
                       const int32_t npc_template_id,
                       const std::optional<uint32_t> npc_object_id) {
  const game::shop::NpcShop* shop =
      server.shops()->GetShopByNpc(npc_template_id);
  if (shop == nullptr || HasNpcScript(server, npc_template_id)) {
    return false;
  }
  std::ignore = Open(server, user, *shop, npc_template_id, npc_object_id);
  return true;
}

}  // namespace lonems::server
