#ifndef LONEMS_GAME_CONSTANTS_MOB_MONSTER_BOOK_CONSTANTS_H_
#define LONEMS_GAME_CONSTANTS_MOB_MONSTER_BOOK_CONSTANTS_H_

#include <chrono>
#include <cstdint>
#include <string_view>
#include <utility>

#include "game/item/body_part.h"

namespace lonems::game::constants {

// CMonsterBookAccessor::SetCount 0x14A7990 keeps a card as id minus this
inline constexpr int32_t kMonsterCardIdBase = 2380000;
// Every card id is below kMonsterCardIdBase plus this
inline constexpr int32_t kMonsterCardIdRange = 10000;
// SetCount 0x14A7990 stores only 0 or 1, so a card is held once
inline constexpr uint8_t kMonsterCardMaxCount = 1;
// CUser::OnEffect 0x14659E0 case 18 asks for MonsterBook/cardGet, WZ has 0
inline constexpr std::string_view kMonsterCardGetEffectPath =
    "Effect/BasicEff.img/0/cardGet";

// Character/MonsterBook/01172000.img, the equip the Codex stats live on
inline constexpr int32_t kCodexItemId = 1172000;
// LP 137 0x16ACB17: GetItem(1, position) of equipped body part 55
inline constexpr int16_t kCodexPosition =
    -static_cast<int16_t>(std::to_underlying(item::BodyPart::kMonsterBook));

// CWvsContext::IsMonsterBookTutorialDone 0x16E7310 mode 0: tutorial UI 505
inline constexpr uint16_t kMonsterCardTutorialQuestId = 50195;
// CWvsContext::IsMonsterBookTutorialDone 0x16E7310 mode 1: tutorial UI 506
inline constexpr uint16_t kMonsterBookSetTutorialQuestId = 50197;
// CP 130's tutorial as a CWvsContext::IsMonsterBookTutorialDone 0x16E7310 mode
inline constexpr uint32_t kMonsterCardTutorialMode = 0;
inline constexpr uint32_t kMonsterBookSetTutorialMode = 1;
// CWvsContext::IsMonsterBookTutorialDone 0x16E7310: shown when atoi is above 0
inline constexpr std::string_view kMonsterBookTutorialShown = "1";
// UI_Open 0x16B068D: mQuestRecord of the granted medal bits, sent on mismatch
inline constexpr uint16_t kMonsterBookMedalQuestId = 50198;

// CP 129 and 131 carry no exclusive flag, so the server spaces them itself
inline constexpr std::chrono::milliseconds kMonsterBookRequestInterval{500};
// Half of SendMobInfoRequest 0x1110BC0's 200 ms gate, for network jitter
inline constexpr std::chrono::milliseconds kMonsterBookMobInfoInterval{100};

}  // namespace lonems::game::constants

#endif  // LONEMS_GAME_CONSTANTS_MOB_MONSTER_BOOK_CONSTANTS_H_
