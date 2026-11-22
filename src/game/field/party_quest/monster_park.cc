#include "game/field/monster_park/monster_park.h"

#include <cstddef>

#include "game/constants/instance/monster_park_constants.h"
#include "game/field/party_quest/party_quest.h"

namespace lonems::game::field {

namespace {

template <size_t Course>
class MonsterParkCourseRules final : public MonsterParkRules {
 public:
  MonsterParkCourseRules()
      : MonsterParkRules(constants::kMonsterParkCourses[Course]) {}
};

template <size_t Extreme>
class MonsterParkExtremeRules final : public MonsterParkRules {
 public:
  MonsterParkExtremeRules()
      : MonsterParkRules(constants::kMonsterParkExtremes[Extreme]) {}
};

}  // namespace

LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<0>,
                         "monster_park_temple_of_darkness");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<1>,
                         "monster_park_snowy_mountain");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<2>, "monster_park_silent_sea");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<3>,
                         "monster_park_black_mountain");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<4>,
                         "monster_park_grays_hideout");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<5>,
                         "monster_park_scorching_sand");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<6>,
                         "monster_park_auto_security");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<7>, "monster_park_mossy_tree");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<8>, "monster_park_sky_forest");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<9>,
                         "monster_park_pirate_hideout");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<10>, "monster_park_otherworld");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<11>,
                         "monster_park_isolated_forest");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<12>,
                         "monster_park_forbidden_time");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<13>,
                         "monster_park_clandestine_ruins");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<14>,
                         "monster_park_ruined_city");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<15>, "monster_park_dead_tree");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<16>,
                         "monster_park_watchmans_tower");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<17>,
                         "monster_park_dragon_nest");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<18>,
                         "monster_park_temple_of_oblivion");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<19>,
                         "monster_park_knight_stronghold");
LONEMS_PARTY_QUEST_RULES(MonsterParkCourseRules<20>,
                         "monster_park_spirit_valley");
LONEMS_PARTY_QUEST_RULES(MonsterParkExtremeRules<0>,
                         "monster_park_extreme_witch_snowfield");
LONEMS_PARTY_QUEST_RULES(MonsterParkExtremeRules<1>,
                         "monster_park_extreme_altar_of_darkness");
LONEMS_PARTY_QUEST_RULES(MonsterParkExtremeRules<2>,
                         "monster_park_extreme_hunting_house");
LONEMS_PARTY_QUEST_RULES(MonsterParkExtremeRules<3>,
                         "monster_park_extreme_grays_hideout");
LONEMS_PARTY_QUEST_RULES(MonsterParkExtremeRules<4>,
                         "monster_park_extreme_secret_laboratory");
LONEMS_PARTY_QUEST_RULES(MonsterParkExtremeRules<5>,
                         "monster_park_extreme_mossy_tree");
LONEMS_PARTY_QUEST_RULES(MonsterParkExtremeRules<6>,
                         "monster_park_extreme_fog_path");
LONEMS_PARTY_QUEST_RULES(MonsterParkExtremeRules<7>,
                         "monster_park_extreme_forbidden_time");

}  // namespace lonems::game::field
