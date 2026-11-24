#include "game/donor/donor.h"
#include "script/binding/binding.h"
#include "script/binding/item.h"
#include "script/binding/user.h"

namespace lonems::script {

LONEMS_SCRIPT_METHOD(Item, togglePetVac, "(self) -> ()") {
  if (self.item_id == game::donor::kTesterSupportBox) {
    game::donor::TogglePetVac(ConversationUser(args.state()), self.position);
  }
  return ScriptArgs::Return();
}

LONEMS_SCRIPT_METHOD(User, refreshDonorBenefits, "(self) -> ()") {
  game::donor::Refresh(ResolveUser(self, args.state()));
  return ScriptArgs::Return();
}

}  // namespace lonems::script
