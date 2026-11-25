#ifndef LONEMS_NET_PACKETS_FIELD_TYPING_GAME_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_TYPING_GAME_PACKET_H_

#include <cstdint>
#include <string_view>

#include "net/packet.h"

namespace lonems::net::packets::typing_game {

// CField_TypingGame::OnEnter 0x876270 builds the team window for 2 only
enum class TypingGameMode : int32_t {
  kSolo = 1,
  kTeam = 2,
};

// CField_TypingGame::OnFieldState 0x86ACD0 acts on 5 only
enum class TypingGameFieldState : int32_t {
  kClearWords = 5,
};

// CField_TypingGame::CreateMarkLayer 0x86CB80 balloonIcon/type<n>
enum class TypingWordType : int32_t {
  kPlain = 0,
  kIconType1 = 1,
  kIconType2 = 2,
  kIconType3 = 3,
  kIconType4 = 4,
  kIconType5 = 5,
  // CField_TypingGame::Update 0x8753D0 sends CP 779 once its time runs out
  kTimed = 7,
  kIconType8 = 8,
  kIconType9 = 9,
};

// CField_TypingGame::ProcessActionBar 0x86BCB0 action ids 90011-90016
enum class TypingSkillType : int32_t {
  kActionBar90011 = 2,
  kActionBar90012 = 3,
  kActionBar90013 = 4,
  // ActionBar.img/24 F3: the others cannot read the words for a while
  kBlind = 5,
  // ActionBar.img/24 F2: recovers 50 HP
  kRecoverHp = 8,
  // ActionBar.img/24 F1: removes every monster of the user's colour
  kEliminateSameColor = 9,
};

// CField_TypingGame::OnTypingEffect 0x874BA0 draws 1 and 9 as a bomb
enum class TypingEffectType : int32_t {
  kBomb = 9,
  kBlind = 5,
};

// CField_TypingGame::OnScoreInfo 0x876150 removes no word for mob id 0
inline constexpr uint32_t kTypingScoreNoWord = 0;

// What LP 1009 carries for one word
struct TypingWordSummon {
  uint32_t mob_id = 0;
  TypingWordType word_type = TypingWordType::kPlain;
  int32_t word_hp = 1;
  // The lifetime of a kTimed word in seconds, else 0
  int32_t bonus_seconds = 0;
  bool random = false;
  std::string_view text;
  // balloon_<n> for 1-3, the plain balloon for 0
  int32_t target_index = 0;
};

// LP 998
[[nodiscard]] OutPacket TypingGameWaveInfo(int32_t wave, bool keep_wave,
                                           int32_t score);
// Send after the start packet: the solo window reads the level
[[nodiscard]] OutPacket TypingGameEnter(TypingGameMode mode);
// LP 1000
[[nodiscard]] OutPacket TypingGameMoveToPortal(std::string_view portal_name);
// LP 1001
[[nodiscard]] OutPacket TypingGameStart(int32_t game_level, int32_t wave_count);
// The word keeps its mob and shows a new text
[[nodiscard]] OutPacket TypingGameResetWord(uint32_t mob_id, int32_t hp,
                                            std::string_view text);
// A nonzero mob id removes its word. Solo hp 0 or less removes every word
[[nodiscard]] OutPacket TypingGameScore(uint32_t character_id, uint32_t mob_id,
                                        int32_t score, int32_t hp);
// LP 1004
[[nodiscard]] OutPacket TypingGameResult(bool fail, int32_t wave,
                                         int32_t score);
// LP 1005
[[nodiscard]] OutPacket TypingGameEffect(TypingEffectType type,
                                         uint32_t mob_id);
// LP 1006
[[nodiscard]] OutPacket TypingGameState(TypingGameFieldState state);
// The point is drawn at the mob, or at x and y once the mob is gone
[[nodiscard]] OutPacket TypingGamePointEffect(uint32_t mob_id, int32_t x,
                                              int32_t y, int32_t point);
// Every client but the caster's blinds the words of the target index
[[nodiscard]] OutPacket TypingGameUserSkillAttack(uint32_t character_id,
                                                  TypingSkillType skill_type,
                                                  int32_t blind_seconds,
                                                  int32_t target_index);
// Send the mob enter first: the client drops the word of an unknown mob
[[nodiscard]] OutPacket TypingGameSummon(const TypingWordSummon& word);

}  // namespace lonems::net::packets::typing_game

#endif  // LONEMS_NET_PACKETS_FIELD_TYPING_GAME_PACKET_H_
