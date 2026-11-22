#ifndef LONEMS_USER_PROFESSION_USER_PROFESSION_H_
#define LONEMS_USER_PROFESSION_USER_PROFESSION_H_

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/profession/gather.h"
#include "game/profession/making.h"
#include "game/profession/profession.h"
#include "net/packets/field/decomposer_packet.h"
#include "user/profession/profession_state.h"
#include "user/user.h"

namespace lonems::game::field {
class Field;
class MovePath;
struct SummonedDecoyHit;
struct B2BodyRequest;
}  // namespace lonems::game::field

namespace lonems::wz {
class QuestTemplate;
struct QuestNpcSpeech;
}  // namespace lonems::wz

namespace lonems::user {

class UserProfession {
 public:
  explicit UserProfession(User& user);
  UserProfession(const UserProfession&) = delete;
  UserProfession& operator=(const UserProfession&) = delete;
  UserProfession(UserProfession&&) = delete;
  UserProfession& operator=(UserProfession&&) = delete;
  ~UserProfession() = default;

  // The record of a making skill, level 0 when not learned
  [[nodiscard]] game::profession::MakingSkillRecord GetMakingSkill(
      int32_t skill_id) const;
  // LP 49 for the record. False for an id that is no profession
  [[nodiscard]] bool SetMakingSkill(
      int32_t skill_id,
      const game::profession::MakingSkillRecord& record) const;
  // A master's learn, level up and forget. nullopt when it was done
  [[nodiscard]] std::optional<game::profession::ProfessionRefusal>
  LearnProfession(int32_t skill_id) const;
  [[nodiscard]] std::optional<game::profession::ProfessionRefusal>
  LevelUpProfession(int32_t skill_id) const;
  std::optional<game::profession::ProfessionRefusal> ForgetProfession(
      int32_t skill_id);
  // Gains up to the level's cap, promoting a full level 10 or 11 craft
  int32_t IncProfessionProficiency(int32_t skill_id, int32_t amount) const;
  // Applies the rest first, then the amount, capped at 200, with LP 44
  void IncFatigue(int32_t amount) const;
  void SetFatigue(int32_t fatigue);
  // The hourly rest. notify sends LP 44 and Message 21 when it lowered
  void UpdateFatigueRest(int64_t now_unix_millis, bool notify) const;
  // Rest and recipe expiry before the first SetField, which sends them
  void PrepareProfessionForSetField(int64_t now_unix_millis);
  // The field's per minute profession tick: rest and recipe expiry
  void UpdateProfession(std::chrono::steady_clock::time_point now,
                        int64_t now_unix_millis);
  // A recipe record of uses left until date_expire (0 permanent), LP 49
  bool SetRecipeRecord(int32_t recipe_id, int32_t uses, int64_t date_expire,
                       bool excl_request_sent) const;
  // Deletes expired recipe records, with one LP 49 -1 each when notify
  void ExpireRecipes(int64_t now_unix_millis, bool notify);
  // The Meister box: LP 471 to the field, or to the user alone if refused
  void OnMeisterEffectToggle(bool on,
                             std::chrono::steady_clock::time_point now);
  // The first level 12 craft, as CUserLocal::Init 0x152EE68 picks it
  [[nodiscard]] int32_t GetMeisterSkillId() const;
  [[nodiscard]] bool meister_effect_on() const {
    return profession_state_.meister_effect_on;
  }
  // Takes the user's extractor down, before the user leaves the field
  void CloseDecomposer(net::packets::decomposer::DecomposerLeaveReason reason);
  // Dello's class tier 0-3: LP 684. False when refused
  bool StartMirrorStudy(int32_t skill_id, int32_t tier);
  // Applies the study LP 684 announced, once, for its grade only
  void OnMirrorStudyComplete(int32_t grade);
  // The gauge and the study end with the field
  void ClearProfessionSession();

  // Answered by LP 470 on every path
  void OnMakingSkillRequest(const game::profession::MakingSkillRequest& request,
                            std::chrono::steady_clock::time_point now);
  // Relayed to others as user effect 37
  void OnBroadcastEffectToSplit(std::string_view uol, int32_t period,
                                int32_t option,
                                std::chrono::steady_clock::time_point now);
  // Relayed to others as LP 469. Opens the gauge the next craft needs
  void OnBroadcastOneTimeActionToSplit(
      int32_t action, int32_t period,
      std::chrono::steady_clock::time_point now);
  // Exclusive: LP 49 with the unlock on every path
  void OnRecipeOpenItemUseRequest(int16_t position, int32_t item_id,
                                  std::chrono::steady_clock::time_point now);
  // Takes the user's extractor down when its item left or expired
  void CheckDecomposerItem(int64_t now_unix_millis);
  // Places (item, fee) or takes down (-1) the user's extractor
  void OnDecomposerRequest(int32_t item_id, int32_t fee,
                           std::chrono::steady_clock::time_point now);

  // Exclusive: LP 635 on every path
  void OnGatherRequest(uint32_t reactor_object_id,
                       std::chrono::steady_clock::time_point now);
  // Completes or cancels the claimed gather
  void OnGatherEnd(uint32_t reactor_object_id,
                   std::chrono::steady_clock::time_point now);
  [[nodiscard]] const std::optional<game::profession::GatherSession>& gather()
      const {
    return profession_state_.gather;
  }
  void set_gather(
      const std::optional<game::profession::GatherSession>& gather) {
    profession_state_.gather = gather;
  }

 private:
  User& user_;
  ProfessionState profession_state_;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_PROFESSION_USER_PROFESSION_H_
