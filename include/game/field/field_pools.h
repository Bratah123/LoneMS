#ifndef LONEMS_GAME_FIELD_FIELD_POOLS_H_
#define LONEMS_GAME_FIELD_FIELD_POOLS_H_

#include "game/field/field.h"
#include "game/field/pool/affected_area_pool.h"
#include "game/field/pool/debuff_obj_pool.h"
#include "game/field/pool/decomposer_pool.h"
#include "game/field/pool/drop_pool.h"
#include "game/field/pool/employee_pool.h"
#include "game/field/pool/falling_catcher_pool.h"
#include "game/field/pool/field_attack_obj_pool.h"
#include "game/field/pool/mini_room_pool.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/pool/npc_pool.h"
#include "game/field/pool/obtacle_atom_pool.h"
#include "game/field/pool/open_gate_pool.h"
#include "game/field/pool/reactor_pool.h"
#include "game/field/pool/rune_stone_pool.h"
#include "game/field/pool/summoned_pool.h"
#include "game/field/pool/tagged_object_pool.h"
#include "game/field/pool/town_portal_pool.h"
#include "game/mob/elite_mob/elite_mob.h"
#include "game/mob/escort.h"
#include "game/mob/mob_behavior.h"
#include "game/mob/mob_teleport.h"
#include "game/mob/mob_zone_effects.h"
#include "util/fixed_vector.h"

namespace lonems::game::field {

struct Field::Pools {
  explicit Pools(Field& field) : mini_room_pool(field) {}

  NpcPool npc_pool;
  MobPool mob_pool;
  DropPool drop_pool;
  ReactorPool reactor_pool;
  TaggedObjectPool tagged_object_pool;
  SummonedPool summoned_pool;
  FieldAttackObjPool field_attack_obj_pool;
  AffectedAreaPool affected_area_pool;
  ObtacleAtomPool obtacle_atom_pool;
  DebuffObjPool debuff_obj_pool;
  FallingCatcherPool falling_catcher_pool;
  mob::MobZoneDrain mob_zone_drain;
  TownPortalPool town_portal_pool;
  RuneStonePool rune_stone_pool;
  OpenGatePool open_gate_pool;
  EmployeePool employee_pool;
  DecomposerPool decomposer_pool;
  mini_room::MiniRoomPool mini_room_pool;
  mob::MobActionQueue mob_actions;
  util::FixedVector<PendingReactorScript, kMaxPendingReactorScripts>
      pending_reactor_scripts;
  mob::FieldEliteState elite_state;
  mob::MobTeleportQueue pending_mob_teleports;
  util::FixedVector<FieldEscort, mob::kMaxFieldEscorts> escorts;
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_FIELD_POOLS_H_
