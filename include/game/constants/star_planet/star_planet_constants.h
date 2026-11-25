#ifndef LONEMS_GAME_CONSTANTS_STAR_PLANET_STAR_PLANET_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_STAR_PLANET_STAR_PLANET_CONSTANTS_H_

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

namespace lonems::game::constants {

inline constexpr int32_t kStarPlanetLobbyFirst = 340000000;
inline constexpr int32_t kStarPlanetLobbyLast = 340000009;
inline constexpr int32_t kStarPlanetGateway = 340000009;
inline constexpr int32_t kStarPlanetPlaza = 340000010;
inline constexpr int32_t kStarPlanetMainEntrance = 340000012;
inline constexpr int32_t kStarPlanetLuxuryGoods = 340000019;
inline constexpr int32_t kStarPlanetEventPlaza = 340000100;
inline constexpr int32_t kStarPlanetFallbackReturnField = 100000000;

// is_starplanet_field 0x6A0A80
[[nodiscard]] constexpr bool IsStarPlanetField(const int32_t field_id) {
  if (field_id >= kStarPlanetLobbyFirst && field_id <= kStarPlanetLobbyLast) {
    return false;
  }
  return field_id / 10000000 == 34 ||
         (field_id >= 814040000 && field_id <= 814040020) ||
         (field_id >= 814041000 && field_id <= 814041999);
}

// is_starplanet_waiting_and_gateway_field 0xDD02F0
[[nodiscard]] constexpr bool IsStarPlanetWaitingAndGatewayField(
    const int32_t field_id) {
  return field_id >= kStarPlanetLobbyFirst && field_id <= kStarPlanetLobbyLast;
}

// is_starplanet_game_field 0x12D8D90
[[nodiscard]] constexpr bool IsStarPlanetGameField(const int32_t field_id) {
  return (field_id >= 341001000 && field_id <= 341099999) ||
         (field_id >= 814041000 && field_id <= 814041999);
}

// Star Arena floors: the matching NPCs stand here (Enter_StarArena maps)
[[nodiscard]] constexpr bool IsStarArenaFloor(const int32_t field_id) {
  return (field_id >= 341000001 && field_id <= 341000040) ||
         (field_id >= 814040000 && field_id <= 814040020);
}

// get_starplanet_game_name 0xD42530. 7 and 8 are disabled ids
enum class StarPlanetMiniGame : uint8_t {
  kOneCard = 1,
  kMayhemTyping = 2,
  kYut = 3,
  kMonsteropoly = 4,
  kSpeedRps = 5,
  kAttackTyping = 6,
  kStarStep = 9,
};

// CUser::StarPlanetRank anPoint / anRanking: index 0 is the total Star Point
inline constexpr size_t kStarPlanetRankIndexCount = 10;
inline constexpr uint8_t kStarPlanetRankIndexTotal = 0;
// CUser::StarPlanetRank::Decode 0xCF1B70 index >= 10 reads all ten entries
inline constexpr uint8_t kStarPlanetRankAll = 10;

inline constexpr std::array<StarPlanetMiniGame, 7> kStarPlanetMiniGames = {
    StarPlanetMiniGame::kOneCard,  StarPlanetMiniGame::kMayhemTyping,
    StarPlanetMiniGame::kYut,      StarPlanetMiniGame::kMonsteropoly,
    StarPlanetMiniGame::kSpeedRps, StarPlanetMiniGame::kAttackTyping,
    StarPlanetMiniGame::kStarStep,
};

[[nodiscard]] constexpr std::optional<StarPlanetMiniGame> ToStarPlanetMiniGame(
    const int32_t game_id) {
  for (const StarPlanetMiniGame game : kStarPlanetMiniGames) {
    if (std::cmp_equal(std::to_underlying(game), game_id)) {
      return game;
    }
  }
  return std::nullopt;
}

// Index 0 and the seven game ids, the only ones CP 582 may ask for
[[nodiscard]] constexpr bool IsStarPlanetRankIndex(const int32_t index) {
  return std::cmp_equal(index, kStarPlanetRankIndexTotal) ||
         ToStarPlanetMiniGame(index).has_value();
}

struct StarPlanetGameMaps {
  StarPlanetMiniGame game = StarPlanetMiniGame::kOneCard;
  int32_t arena = 0;
  int32_t exit = 0;
};

// Typing arenas told apart by exit scripts result_Typing / result_TypingT
inline constexpr std::array<StarPlanetGameMaps, 7> kStarPlanetGameMaps = {{
    {.game = StarPlanetMiniGame::kOneCard,
     .arena = 341002000,
     .exit = 341002900},
    {.game = StarPlanetMiniGame::kMayhemTyping,
     .arena = 341006000,
     .exit = 341006900},
    {.game = StarPlanetMiniGame::kYut, .arena = 341001000, .exit = 341001900},
    {.game = StarPlanetMiniGame::kMonsteropoly,
     .arena = 341003000,
     .exit = 341003900},
    {.game = StarPlanetMiniGame::kSpeedRps,
     .arena = 341004000,
     .exit = 341004900},
    {.game = StarPlanetMiniGame::kAttackTyping,
     .arena = 341005000,
     .exit = 341005900},
    {.game = StarPlanetMiniGame::kStarStep,
     .arena = 814041000,
     .exit = 814041900},
}};

[[nodiscard]] constexpr const StarPlanetGameMaps& StarPlanetMapsOf(
    const StarPlanetMiniGame game) {
  for (const StarPlanetGameMaps& maps : kStarPlanetGameMaps) {
    if (maps.game == game) {
      return maps;
    }
  }
  return kStarPlanetGameMaps[0];
}

// get_starplanet_grade_from_starpoint 0xC3E5E0 table 0x1B06828
inline constexpr std::array<int32_t, 12> kStarPlanetGradeThresholds = {
    0, 10, 30, 50, 90, 150, 300, 500, 700, 1000, 1400, 2000};
// CUser::IsShiningStar 0x12D8DC0: grade 12 only while the expiry is ahead
inline constexpr int32_t kStarPlanetShiningStarGrade = 12;
// CUIStatusBar::ProcessToolTip 0x12EE40E shows retention above grade 2
inline constexpr int32_t kStarPlanetRetentionMinGrade = 3;
inline constexpr int32_t kStarPointSettleCap = 2000;

// CUIStarChannelSelect::ValidateViewChannelCount 0x12910A0 keys 2, 3, 4, ...
inline constexpr uint8_t kStarPlanetFirstChannel = 2;
// CUIStarChannelSelect refuses a channel whose count is 56 or more
inline constexpr int32_t kStarPlanetChannelUserCap = 56;
// CUIStarChannelSelect draws five channel slots
inline constexpr int32_t kStarPlanetMaxChannels = 5;
inline constexpr int32_t kStarPlanetMinLevel = 33;

// CUIStarChannelSelect, opened by LP 596 from portal 340000000_SP_IN
inline constexpr int32_t kStarChannelSelectUi = 238;
// CUIStarPlanetRanking, ctx::UI_Open 0x16AFBC0
inline constexpr int32_t kStarPlanetRankingUi = 236;
// CUIStarPlanetSSRanking, ctx::UI_Open 0x16AFBC0
inline constexpr int32_t kStarPlanetSSRankingUi = 237;

// CUserLocal::GetStarPlanetPointFromQR 0x14B4F70 reads keys "0".."9", "RSP"
inline constexpr uint16_t kStarPlanetPointQuestEx = 43710;
// ctx::OpenShiningStarNotice 0x16BB940 reads SSDT, SSUI, SSRS, RK
inline constexpr uint16_t kStarPlanetShiningStarQuestEx = 43711;
// CStarPlanetMatchingMan::OnError 0xCFF0F0 code 14 reads handicap, sec
inline constexpr uint16_t kStarPlanetPenaltyQuestEx = 43611;
// CUIUserInfo_StarPlanet max record tab reads one key per game id
inline constexpr uint16_t kStarPlanetHighScoreQuestEx = 43728;

// CUIStarPlanetNotice_ShiningStar::OnCreate 0x12A62C0 adds a line at 100
inline constexpr int32_t kShiningStarNoticeOtherLists = 100;

// is_dance_skill 0x5610E0
[[nodiscard]] constexpr bool IsDanceSkill(const int32_t skill_id) {
  constexpr std::array<int32_t, 9> kListed = {80001437, 80001438, 80001439,
                                              80001486, 80001512, 80001513,
                                              80001514, 80001515, 80001516};
  return (skill_id >= 80001573 && skill_id <= 80001578) ||
         (skill_id >= 80001603 && skill_id <= 80001608) ||
         skill_id == 80011143 ||
         std::ranges::find(kListed, skill_id) != kListed.end();
}

// is_recordable_in_hub_quest 0xBEF720: the only quests a hub field runs
[[nodiscard]] constexpr bool IsRecordableInHubQuest(const int32_t quest_id) {
  constexpr std::array<int32_t, 4> kListed = {18192, 18363, 18364, 18369};
  return (quest_id >= 43100 && quest_id <= 48999) ||
         (quest_id >= 7905 && quest_id <= 7907) ||
         (quest_id >= 11482 && quest_id <= 11483) ||
         (quest_id >= 58516 && quest_id <= 58518) ||
         std::ranges::find(kListed, quest_id) != kListed.end();
}

// get_cashslot_item_type 0x55A1D0 types 9 (501xxxx) and 6 (516xxxx)
inline constexpr std::array<int32_t, 2> kStarPlanetCashItemTypes = {501, 516};
inline constexpr int32_t kCashSlotItemTypeDivisor = 10000;

// is_starplanet_useable_cashitem 0x6DA8A0: the cash items a hub field takes
[[nodiscard]] constexpr bool IsStarPlanetUseableCashItem(
    const int32_t item_id) {
  return std::ranges::find(kStarPlanetCashItemTypes,
                           item_id / kCashSlotItemTypeDivisor) !=
             kStarPlanetCashItemTypes.end() ||
         (item_id >= 5000408 && item_id <= 5000409) ||
         (item_id >= 1802504 && item_id <= 1802505);
}

// CP 576 kUserRunScript selectors, CUIStatusBar::OnButtonClicked 0x12FFA00
enum class UserRunScriptSelector : uint16_t {
  kStarPlanetTransfer = 3,
  // CUIUserInfo_StarPlanet::_OnButtonClicked_Exp 0x13D2CA0
  kStarPlanetExpGauge = 4,
};

// CP 576 selector 3 u8 dir: YesNo 12543 sends 1, YesNo 12545 sends 0
enum class StarPlanetTransferDirection : uint8_t {
  kToMapleWorld = 0,
  kToStarPlanet = 1,
};

// The NPC-less talk the Exp button of UI 234 starts
inline constexpr std::string_view kStarPlanetExpGaugeScript = "SP_ExpGauge";

// The client asks at most once a minute. The server answers once in 2 s
inline constexpr int64_t kStarPlanetUserCountRequestMillis = 2000;

// CField::OnFieldStateCreate 0x78EC20 types 1-3. 0 is the Lucky Ticket NPC
enum class StarPlanetWorldEventKind : int32_t {
  kLuckyTicket = 0,
  kHundredBingo = 1,
  kHundredRps = 2,
  kPhotography = 3,
};

// Quest.wz 43718 / 43746: QuestEx 43602 good=1, the Star Bingo prize
inline constexpr uint16_t kStarPlanetBingoPrizeQuestEx = 43602;
// Quest.wz 43717 / 43747: QuestEx 43600 good=1, the 1 vs 100 RPS prize
inline constexpr uint16_t kStarPlanetRpsPrizeQuestEx = 43600;
inline constexpr std::string_view kStarPlanetEventPrizeKey = "good";
// Quest.wz 43637: QuestEx 43632 best=1, the Lucky Ticket grand prize
inline constexpr uint16_t kStarPlanetRaffleQuestEx = 43632;
inline constexpr std::string_view kStarPlanetRafflePrizeKey = "best";
// The slot of the last draw and photo, so a channel change gives no second one
inline constexpr std::string_view kStarPlanetTicketSlotKey = "ticket";
inline constexpr std::string_view kStarPlanetPhotoSlotKey = "photo";
// Quest.wz 43635 holds no time, so the server keeps the draw time here
inline constexpr std::string_view kStarPlanetFortuneTimeKey = "at";

// Npc.wz: Floppy, Frilly and the two Photo Op celebrities
inline constexpr int32_t kStarPlanetFloppyNpc = 1540102;
inline constexpr int32_t kStarPlanetFrillyNpc = 1540105;
inline constexpr int32_t kStarPlanetRyanNpc = 1540107;
inline constexpr int32_t kStarPlanetSierraNpc = 1540108;

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_STAR_PLANET_STAR_PLANET_CONSTANTS_H_
