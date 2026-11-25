#include "net/packets/field/typing_game_packet.h"

#include <cstdint>
#include <string_view>
#include <utility>

#include "net/opcodes.h"
#include "net/packet.h"

namespace lonems::net::packets::typing_game {

namespace {

// CField_TypingGame::OnWaveInfo 0x86F320 reads the 4th i32 and drops it
constexpr uint32_t kUnknownTypingWaveInfoTail = 0;
// CField_TypingGame::OnEnter 0x876270 reads the 1st i32 and drops it
constexpr uint32_t kUnknownTypingEnterHead = 0;
// CField_TypingGame::OnEnter 0x876270 reads the 3rd i32 and drops it
constexpr uint32_t kUnknownTypingEnterTail = 0;
// CField_TypingGame::OnResultInfo 0x8707B0 reads the 3rd i32 and drops it
constexpr uint32_t kUnknownTypingResultThird = 0;
// CField_TypingGame::OnTypingEffect 0x874BA0 drops the 3rd to 6th i32
constexpr uint32_t kUnknownTypingEffectArg = 0;
constexpr int kUnknownTypingEffectArgCount = 4;
// CField_TypingGame::OnTypingEffect 0x874BA0 reads the list into an unused
constexpr uint32_t kTypingEffectNoListEntries = 0;
// CField_TypingGame::OnUserSkillAttackResult 0x875290 drops the 3rd i32
constexpr uint32_t kUnknownTypingSkillAttackThird = 0;

}  // namespace

OutPacket TypingGameWaveInfo(const int32_t wave, const bool keep_wave,
                             const int32_t score) {
  OutPacket packet(opcode::Server::kTypingGameWaveInfo);
  packet.Encode4(static_cast<uint32_t>(wave));
  packet.Encode4(keep_wave ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(score));
  packet.Encode4(kUnknownTypingWaveInfoTail);
  return packet;
}

OutPacket TypingGameEnter(const TypingGameMode mode) {
  OutPacket packet(opcode::Server::kTypingGameEnter);
  packet.Encode4(kUnknownTypingEnterHead);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(mode)));
  packet.Encode4(kUnknownTypingEnterTail);
  return packet;
}

OutPacket TypingGameMoveToPortal(const std::string_view portal_name) {
  OutPacket packet(opcode::Server::kTypingGameMoveToPortal);
  packet.EncodeStr(portal_name);
  return packet;
}

OutPacket TypingGameStart(const int32_t game_level, const int32_t wave_count) {
  OutPacket packet(opcode::Server::kTypingGameStart);
  packet.Encode4(static_cast<uint32_t>(game_level));
  packet.Encode4(static_cast<uint32_t>(wave_count));
  return packet;
}

OutPacket TypingGameResetWord(const uint32_t mob_id, const int32_t hp,
                              const std::string_view text) {
  OutPacket packet(opcode::Server::kTypingGameResetWord);
  packet.Encode4(mob_id);
  packet.Encode4(static_cast<uint32_t>(hp));
  packet.EncodeStr(text);
  return packet;
}

OutPacket TypingGameScore(const uint32_t character_id, const uint32_t mob_id,
                          const int32_t score, const int32_t hp) {
  OutPacket packet(opcode::Server::kTypingGameScore);
  packet.Encode4(character_id);
  packet.Encode4(mob_id);
  packet.Encode4(static_cast<uint32_t>(score));
  packet.Encode4(static_cast<uint32_t>(hp));
  return packet;
}

OutPacket TypingGameResult(const bool fail, const int32_t wave,
                           const int32_t score) {
  OutPacket packet(opcode::Server::kTypingGameResult);
  packet.Encode4(fail ? 1 : 0);
  packet.Encode4(static_cast<uint32_t>(wave));
  packet.Encode4(kUnknownTypingResultThird);
  packet.Encode4(static_cast<uint32_t>(score));
  return packet;
}

OutPacket TypingGameEffect(const TypingEffectType type, const uint32_t mob_id) {
  OutPacket packet(opcode::Server::kTypingGameEffect);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(type)));
  packet.Encode4(mob_id);
  for (int i = 0; i < kUnknownTypingEffectArgCount; ++i) {
    packet.Encode4(kUnknownTypingEffectArg);
  }
  packet.Encode4(kTypingEffectNoListEntries);
  return packet;
}

OutPacket TypingGameState(const TypingGameFieldState state) {
  OutPacket packet(opcode::Server::kTypingGameState);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(state)));
  return packet;
}

OutPacket TypingGamePointEffect(const uint32_t mob_id, const int32_t x,
                                const int32_t y, const int32_t point) {
  OutPacket packet(opcode::Server::kTypingGamePointEffect);
  packet.Encode4(mob_id);
  packet.Encode4(static_cast<uint32_t>(x));
  packet.Encode4(static_cast<uint32_t>(y));
  packet.Encode4(static_cast<uint32_t>(point));
  return packet;
}

OutPacket TypingGameUserSkillAttack(const uint32_t character_id,
                                    const TypingSkillType skill_type,
                                    const int32_t blind_seconds,
                                    const int32_t target_index) {
  OutPacket packet(opcode::Server::kTypingGameUserSkillAttack);
  packet.Encode4(character_id);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(skill_type)));
  packet.Encode4(kUnknownTypingSkillAttackThird);
  packet.Encode4(static_cast<uint32_t>(blind_seconds));
  packet.Encode4(static_cast<uint32_t>(target_index));
  return packet;
}

OutPacket TypingGameSummon(const TypingWordSummon& word) {
  OutPacket packet(opcode::Server::kTypingGameSummon);
  packet.Encode4(word.mob_id);
  packet.Encode4(static_cast<uint32_t>(std::to_underlying(word.word_type)));
  packet.Encode4(static_cast<uint32_t>(word.word_hp));
  packet.Encode4(static_cast<uint32_t>(word.bonus_seconds));
  packet.Encode4(word.random ? 1 : 0);
  packet.EncodeStr(word.text);
  packet.Encode4(static_cast<uint32_t>(word.target_index));
  return packet;
}

}  // namespace lonems::net::packets::typing_game
