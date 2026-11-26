#ifndef LONEMS_GAME_FIELD_COOK_COOK_H_
#define LONEMS_GAME_FIELD_COOK_COOK_H_

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace lonems::user {
class User;
}  // namespace lonems::user

namespace lonems::game::field {

class Field;

// CField::FieldFactory 0x7BBB60 -> CField_Cook
inline constexpr int32_t kCookFieldType = 52;
// CUserLocal::OnOpenUIWithOption 0x14D6660 -> UI_Open case 76, CUIRecipeSummon
inline constexpr int32_t kCookRecipeUiType = 122;
// CUserLocal::OnOpenUIWithOption 0x14D6660 -> CUICookMiniGame, fieldType 52
inline constexpr int32_t kCookTasteUiType = 123;
// CUIRecipeSummon::SetRecipes 0xE39510 fills the 5 icon layers at +0x12E0
inline constexpr size_t kCookRecipeSlots = 5;
// CUIRecipeSummon::SetDishTitle 0xE38F60 -> UIWindow2.img/Tangyoon/title 0-4
inline constexpr int32_t kCookDishTitles = 5;
// SetRecipes loads UIWindow2.img/Tangyoon/monster/%07d, 9300654-9300678 only
inline constexpr int32_t kCookRecipeMobFirst = 9300654;
inline constexpr int32_t kCookRecipeMobLast = 9300678;
// CUICookMiniGame::ProcessGame 0xE3AB90 sends 11 seconds past 11000 ms
inline constexpr int32_t kCookTasteMaxSeconds = 11;
// The gauge reaches 1-10 before the client fails the game itself
inline constexpr int32_t kCookTasteMinTarget = 1;
inline constexpr int32_t kCookTasteMaxTarget = 10;
// CUICookMiniGame ctor 0xE3A020 waits 2000 ms before the count-in
inline constexpr std::chrono::milliseconds kCookTasteWait{2000};
// The shortest count-in: one Tangyoon_taste/count digit 700 ms, start 1000 ms
inline constexpr std::chrono::milliseconds kCookCountIn{1700};
inline constexpr std::chrono::milliseconds kCookTasteSlack{1500};
// Well over the longest game (2 + 3.1 + 11 + 1.7 s)
inline constexpr std::chrono::milliseconds kCookTasteTimeout{30000};
// Above PQuest.img 1327's 3 members, a full table only refuses a window
inline constexpr size_t kCookMaxTasters = 6;

// The first byte of CP 716
enum class CookRequestType : uint8_t {
  // CUIRecipeSummon::OnButtonClicked 0xE38BF0, button 2000
  kRecipePick = 0,
  // CUICookMiniGame::SetRewardPhase 0xE3A760
  kTasteResult = 1,
};

// What the server promised the client in a fieldType 52 instance copy
class CookState {
 public:
  // onSignal("cookPick", characterId, mobId)
  static constexpr std::string_view kPickSignal = "cookPick";
  // onSignal("cookTaste", characterId, seconds, won), seconds -1 unanswered
  static constexpr std::string_view kTasteSignal = "cookTaste";

  // LP 598 122 then LP 920, replacing any offer a user holds here
  bool OpenRecipes(const Field& field, const user::User& user, int32_t dish,
                   std::span<const int32_t> mob_ids);
  // LP 598 123. False with a game open for the user or a mob alive
  bool OpenTaste(const Field& field, const user::User& user, int32_t target,
                 std::chrono::steady_clock::time_point now);
  void OnRecipePick(const Field& field, const user::User& user, int32_t mob_id);
  void OnTasteResult(const Field& field, const user::User& user,
                     int32_t seconds, bool client_success,
                     uint32_t character_id,
                     std::chrono::steady_clock::time_point now);
  void Update(const Field& field, std::chrono::steady_clock::time_point now);
  void OnUserLeave(const Field& field, const user::User& user);

 private:
  struct RecipeOffer {
    uint32_t character_id = 0;
    int32_t dish = 0;
    std::array<int32_t, kCookRecipeSlots> mob_ids{};
    size_t mob_count = 0;
    bool refusal_logged = false;

    [[nodiscard]] std::span<const int32_t> mobs() const {
      return std::span(mob_ids).first(mob_count);
    }
  };

  struct TasteGame {
    uint32_t character_id = 0;
    int32_t target = 0;
    std::chrono::steady_clock::time_point opened;
  };

  [[nodiscard]] TasteGame* FindGame(uint32_t character_id);
  // Frees the slot first, so the signal is the game's only answer
  static void EndTaste(const Field& field, TasteGame& game, int32_t seconds,
                       bool won);

  std::optional<RecipeOffer> offer_;
  std::array<TasteGame, kCookMaxTasters> games_{};
};

}  // namespace lonems::game::field

#endif  // LONEMS_GAME_FIELD_COOK_COOK_H_
