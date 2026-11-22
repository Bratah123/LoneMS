#include <lua.h>

#include <algorithm>
#include <cstdint>
#include <optional>

#include "game/character/character_data.h"
#include "game/character/character_records.h"
#include "game/commerce/commerce.h"
#include "game/constants/instance/commerce_constants.h"
#include "game/field/field.h"
#include "game/field/voyage/voyage.h"
#include "script/binding/binding.h"
#include "script/binding/user.h"
#include "script/conversation.h"
#include "script/script_engine.h"
#include "user/social/user_party.h"
#include "user/user.h"
#include "util/time.h"
#include "world/party/party.h"

namespace lonems::script {

namespace {

using game::commerce::CommerceRefusal;

int ReturnCommerceRefusal(const ScriptArgs& args,
                          const std::optional<CommerceRefusal> refusal) {
  if (refusal) {
    return args.Return(game::commerce::CommerceRefusalMessage(*refusal));
  }
  lua_pushnil(args.state());
  return 1;
}

bool IsInCommerceField(const user::User& user, const int32_t field_id) {
  const game::field::Field* field = user.field();
  return field != nullptr && field->field_id() == field_id;
}

bool HoldsVoyageLicense(const user::User& user, const uint8_t destination) {
  return std::ranges::any_of(
      user.character_data().records().voyage_licenses,
      [destination](const game::character::VoyageLicense& license) {
        return license.destination == destination;
      });
}

size_t CountPartyInField(const user::User& user) {
  const game::field::Field* field = user.field();
  if (field == nullptr) {
    return 0;
  }
  return static_cast<size_t>(std::ranges::count_if(
      user.party().party_members().character_ids,
      [field](const uint32_t member) {
        return member != 0 && field->user_pool().Find(member) != nullptr;
      }));
}

std::optional<CommerceRefusal> CheckMerchantUnionLeader(
    const user::User& user) {
  if (!IsInCommerceField(user, game::constants::kMerchantUnionDockField)) {
    return CommerceRefusal::kWrongPlace;
  }
  const world::party::PartyMembers& party = user.party().party_members();
  if (party.party_id == 0 || party.leader_id != user.character_id()) {
    return CommerceRefusal::kNotLeader;
  }
  if (CountPartyInField(user) != game::constants::kMerchantUnionMembers) {
    return CommerceRefusal::kPartySize;
  }
  return game::commerce::CheckMerchantUnionMember(user, util::NowUnixMillis());
}

}  // namespace

LONEMS_SCRIPT_METHOD(User, openCommerce, "(self) -> string?") {
  return ReturnCommerceRefusal(
      args, game::commerce::OpenCommerce(ResolveUser(self, args.state())));
}

LONEMS_SCRIPT_METHOD(User, openVessel, "(self) -> string?") {
  return ReturnCommerceRefusal(
      args, game::commerce::OpenVessel(ResolveUser(self, args.state())));
}

LONEMS_SCRIPT_METHOD(User, claimVoyage, "(self) -> string?") {
  return ReturnCommerceRefusal(
      args, game::commerce::ClaimVoyage(ResolveUser(self, args.state())));
}

LONEMS_SCRIPT_PROPERTY(User, voyageReceipt,
                       "{ destination: number, denaros: number, mesos: "
                       "number, exp: number, items: number }?") {
  const user::User& user = ResolveUser(self, args.state());
  const game::character::CharacterData& character = user.character_data();
  const game::character::VoyageSettlement& settlement =
      character.ex().voyage_settlement;
  lua_State* state = args.state();
  if (settlement.settlement_state() !=
      game::character::VoyageSettlementState::kPayable) {
    lua_pushnil(state);
    return 1;
  }
  lua_createtable(state, 0, 5);
  lua_pushnumber(state, settlement.destination);
  lua_setfield(state, -2, "destination");
  lua_pushnumber(state, settlement.denaro_due);
  lua_setfield(state, -2, "denaros");
  lua_pushnumber(state, static_cast<double>(settlement.meso_due));
  lua_setfield(state, -2, "mesos");
  lua_pushnumber(state, static_cast<double>(settlement.character_exp_due));
  lua_setfield(state, -2, "exp");
  lua_pushnumber(
      state,
      static_cast<double>(character.records().voyage_settlement_items.size()));
  lua_setfield(state, -2, "items");
  return 1;
}

LONEMS_SCRIPT_PROPERTY(User, inVoyage, "boolean") {
  return args.Return(game::field::IsInVoyage(ResolveUser(self, args.state())));
}

LONEMS_SCRIPT_METHOD(User, merchantUnionStartsLeft, "(self) -> number") {
  return args.Return(game::commerce::MerchantUnionStartsLeft(
      ResolveUser(self, args.state()), util::NowUnixMillis()));
}

LONEMS_SCRIPT_METHOD(User, enterMerchantUnionDock, "(self) -> string?") {
  const user::User& user = ResolveUser(self, args.state());
  if (!IsInCommerceField(user, game::constants::kTradingPostField)) {
    return ReturnCommerceRefusal(args, CommerceRefusal::kWrongPlace);
  }
  if (!HoldsVoyageLicense(user, game::constants::kMerchantUnionLicense)) {
    return ReturnCommerceRefusal(args, CommerceRefusal::kNoLicense);
  }
  return ScriptEngine::From(args.state())
      .End(args.state(),
           WarpAction{.field_id = game::constants::kMerchantUnionDockField,
                      .portal = {}});
}

// The leader's own checks here, every member's when the conversation ends
LONEMS_SCRIPT_METHOD(User, startMerchantUnionVoyage, "(self) -> string?") {
  if (const auto refusal =
          CheckMerchantUnionLeader(ResolveUser(self, args.state()))) {
    return ReturnCommerceRefusal(args, refusal);
  }
  return ScriptEngine::From(args.state())
      .End(args.state(), StartMerchantUnionVoyageAction{});
}

LONEMS_SCRIPT_METHOD(User, retreatVoyage, "(self) -> boolean") {
  if (!game::field::IsInVoyage(ResolveUser(self, args.state()))) {
    return args.Return(false);
  }
  return ScriptEngine::From(args.state())
      .End(args.state(), RetreatVoyageAction{});
}

}  // namespace lonems::script
