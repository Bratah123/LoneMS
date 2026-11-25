#include <lua.h>

#include <cstdint>
#include <optional>

#include "game/character/character_data.h"
#include "game/profession/profession.h"
#include "script/binding/binding.h"
#include "script/binding/user.h"
#include "user/profession/user_profession.h"
#include "user/user.h"

namespace lonems::script {

namespace {

using game::profession::ProfessionRefusal;

int ReturnProfessionRefusal(const ScriptArgs& args,
                            const std::optional<ProfessionRefusal> refusal) {
  if (refusal) {
    return args.Return(game::profession::ProfessionRefusalText(*refusal));
  }
  lua_pushnil(args.state());
  return 1;
}

}  // namespace

LONEMS_SCRIPT_METHOD(User, professionLevel, "(self, skill: number) -> number") {
  return args.Return(ResolveUser(self, args.state())
                         .profession()
                         .GetMakingSkill(args.CheckInt(1))
                         .level);
}

LONEMS_SCRIPT_METHOD(User, professionProficiency,
                     "(self, skill: number) -> number") {
  return args.Return(ResolveUser(self, args.state())
                         .profession()
                         .GetMakingSkill(args.CheckInt(1))
                         .proficiency);
}

LONEMS_SCRIPT_METHOD(User, professionMaxProficiency,
                     "(self, skill: number) -> number") {
  const int32_t skill = args.CheckInt(1);
  const game::profession::MakingSkillRecord record =
      ResolveUser(self, args.state()).profession().GetMakingSkill(skill);
  return args.Return(record.level > 0 ? game::profession::GetMaxProficiency(
                                            skill, record.level)
                                      : 0);
}

LONEMS_SCRIPT_METHOD(User, learnProfession,
                     "(self, skill: number) -> string?") {
  return ReturnProfessionRefusal(args, ResolveUser(self, args.state())
                                           .profession()
                                           .LearnProfession(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, levelUpProfession,
                     "(self, skill: number) -> string?") {
  return ReturnProfessionRefusal(args,
                                 ResolveUser(self, args.state())
                                     .profession()
                                     .LevelUpProfession(args.CheckInt(1)));
}

LONEMS_SCRIPT_METHOD(User, forgetProfession,
                     "(self, skill: number) -> string?") {
  return ReturnProfessionRefusal(args, ResolveUser(self, args.state())
                                           .profession()
                                           .ForgetProfession(args.CheckInt(1)));
}

LONEMS_SCRIPT_PROPERTY(User, fatigue, "number") {
  return args.Return(int32_t{ResolveUser(self, args.state())
                                 .character_data()
                                 .character_stat()
                                 .fatigue});
}

LONEMS_SCRIPT_METHOD(User, mirrorStudy,
                     "(self, skill: number, tier: number) -> boolean") {
  return args.Return(ResolveUser(self, args.state())
                         .profession()
                         .StartMirrorStudy(args.CheckInt(1), args.CheckInt(2)));
}

}  // namespace lonems::script
