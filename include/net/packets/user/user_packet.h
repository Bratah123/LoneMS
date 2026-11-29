#ifndef LONEMS_NET_PACKETS_USER_USER_PACKET_H_
#define LONEMS_NET_PACKETS_USER_USER_PACKET_H_

#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "net/packet.h"

namespace lonems::game::combat {
struct AttackPoint;
}  // namespace lonems::game::combat

namespace lonems::game::field {
struct B2BodyCreateRequest;
struct B2BodyRequest;
}  // namespace lonems::game::field

namespace lonems::game::pet {
enum class PetEffect : uint8_t;
}  // namespace lonems::game::pet

namespace lonems::game::rune_stone {
enum class RuneResultType : int32_t;
enum class RuneStoneType : int32_t;
}  // namespace lonems::game::rune_stone

namespace lonems::game::skill {
struct FinalAttackGrant;
}  // namespace lonems::game::skill

namespace lonems::game::stat {
struct LarknessState;
}  // namespace lonems::game::stat

namespace lonems::game::summoned {
struct SummonedBounds;
}  // namespace lonems::game::summoned

namespace lonems::net::packets::user {

// CHATLOG_ADD types (KMST CHAT_TYPE_*, IDB enum CHAT_TYPE). Each has its own
// font in CUIStatusBar::_CreateFont_ChatLog 0x12E98B0
enum class ChatLogType : uint16_t {
  // CUser::OnChat 0x145FB80 for a user who is not an admin
  kNormal = 0,
  // CField::OnWhisper
  kWhisper = 1,
  // CField::PartyChatProcess
  kGroupParty = 2,
  // the friend chat handler CChatSocket::OnFriendChatMessage 0x601BA0
  kGroupFriend = 3,
  // the guild chat handler CChatSocket::OnGuildChatMessage 0x6019A0
  kGroupGuild = 4,
  // KMST CHAT_TYPE_GROUPALLIANCE, the same font color
  kGroupAlliance = 5,
  // CField::OnCoupleMessage 0x7B11E5, GMS only
  kCouple = 6,
  // KMST CHAT_TYPE_GAMEDESC 6, from here KMST + 1
  kGameDesc = 7,
  // CUser::OnChat 0x145FB80 swindle warning, CChatHelper::TryChat mutes
  kTip = 8,
  // CField::OnAdminResult, CField::OnPlayJukeBox
  kNotice = 9,
  // CWvsContext::OnBroadcastMsg 0x16F4DE0 types 0, 6, 28, 29 and 31
  kNotice2 = 10,
  // CUser::OnChat 0x145FB80 for an admin, black on a white bar
  kAdminChat = 11,
  // CField::SendChatMsg 0x7AADEF refusal, light pink
  kSystem = 12,
  // OnBroadcastMsg type 2, dark blue on a light blue bar
  kSpeakerChannel = 13,
  // OnBroadcastMsg types 3 and 10
  kSpeakerWorld = 14,
  // OnBroadcastMsg type 23 (KMST BM_SPEAKERWORLD_GUILDSKILL)
  kSpeakerWorldGuildSkill = 15,
  // OnBroadcastMsg type 33, black on a red bar, GMS only
  kUnknown16 = 16,
  // OnBroadcastMsg types 8 and 9, item megaphones
  kItemSpeaker = 17,
  // KMST CHAT_TYPE_ITEMSPEAKER_ITEM 16 by position, no caller found
  kItemSpeakerItem = 18,
  // OnBroadcastMsg type 24 with an item, StringPool 5890 / 5891 (gachapon)
  kGachaponItem = 19,
  // OnBroadcastMsg type 24 without an item
  kGachapon = 20,
  // blue text with no bar and no caller found, GMS only
  kUnknown21 = 21,
  // OnBroadcastMsg type 25, black on a tomato bar, GMS only
  kUnknown22 = 22,
  // OnBroadcastMsg type 26, StringPool 6697 "from the Twin Dragon's Egg"
  kTwinDragonEgg = 23,
  // OnBroadcastMsg type 27, StringPool 6698 "duplicated a(n) #item#"
  kTwinDragonEggDuplicate = 24,
  // KMST CHAT_TYPE_SPEAKERBRIDGE 17 by its font color, no caller found
  kSpeakerBridge = 25,
  // CSpeakerWorldDlgEx::OnButtonClicked 0xE7E7F0: preview, gray with no bar
  kSpeakerWorldExPreview = 26,
  // CMob::TrySpeaking, CMob::ShowTimeResist (KMST 19, from here KMST + 8)
  kMob = 27,
  // CField::OnGroupMessage
  kExpedition = 28,
  // OnBroadcastMsg type 11
  kItemMessage = 29,
  // OnBroadcastMsg type 15
  kMiracleTime = 30,
  // OnBroadcastMsg types 17 and 19
  kLotteryItemSpeaker = 31,
  // OnBroadcastMsg type 18
  kLotteryItemSpeakerWorld = 32,
  // KMST CHAT_TYPE_AVATARMEGAPHONE, the same font and bar
  kAvatarMegaphone = 33,
  // OnBroadcastMsg types 21 and 22
  kPickupSpeakerWorld = 34,
  // KMST CHAT_TYPE_WORLDNAME, the same font color
  kWorldName = 35,
  // CWvsContext::OnBossArenaMatchSuccess
  kBossArenaNotice = 36,
  // CField::BlowWeather, CPet::DoAction
  kClaim = 37,
  // CChatSocket::AddChatRoomMessage 0x603790 (KMST CHAT_TYPE_AFREECATV 30)
  kAfreecaTv = 38,
  // OnBroadcastMsg type 34, black on a pink bar, GMS only
  kUnknown39 = 39,
  // OnBroadcastMsg type 35, black on a yellow bar, GMS only
  kUnknown40 = 40,
  // black on a white bar with no caller found, GMS only
  kUnknown41 = 41,
  kNo = 42,
};

// CUser::OnEffect 0x14659E0 types (KMST UserEffect_*, IDB enum UserEffect)
enum class UserEffectType : uint8_t {
  // Effect/BasicEff.img/LevelUp (StringPool 2891) and its sound, no body
  kLevelUp = 0,
  kSkillUse = 1,
  kSkillUseBySummoned = 2,
  kSkillAffected = 3,
  kSkillAffectedEx = 4,
  kSkillAffectedSelect = 5,
  kSkillSpecialAffected = 6,
  // u8 count, then (u32 item, i32 count) lines in the chat log
  kQuest = 7,
  kPet = 8,
  kSkillSpecial = 9,
  kResist = 10,
  // StringPool 3690 / 3691, the Safety Charm messages
  kProtectOnDieItemUse = 11,
  // The Portal game sound (StringPool 12800), no body
  kPlayPortalSe = 12,
  // no body
  kJobChanged = 13,
  // Effect/BasicEff.img/QuestClear (StringPool 2896) and its sound, no body
  kQuestComplete = 14,
  kIncDecHpEffect = 15,
  kBuffItemEffect = 16,
  kSquibEffect = 17,
  kMonsterBookCardGet = 18,
  kLotteryUse = 19,
  kItemLevelUp = 20,
  kItemMaker = 21,
  kExpItemConsumed = 22,
  // KMST 24, v162.4 has no KMST 23 FieldExpItemConsumed
  kReservedEffect = 23,
  // no case, the client draws nothing
  kUnknown24 = 24,
  // u8 left, StringPool 6203 (Wheel of Destiny)
  kUpgradeTombItemUse = 25,
  // FILETIME, StringPool 6204 (Premium Wheel of Destiny), GMS only
  kPremiumUpgradeTombItemUse = 26,
  kBattlefieldItemUse = 27,
  kAvatarOriented = 28,
  // v162.4 has no KMST 29 AvatarOrientedMultipleRepeat
  kAvatarOrientedRepeat = 29,
  kIncubatorUse = 30,
  kPlaySoundWithMuteBgm = 31,
  kPlayExclSoundWithDownBgm = 32,
  kSoulStoneUse = 33,
  // u32 amount to CUser::MakeIncDecHPEffect
  kIncDecHpEffectEx = 34,
  // u32, u32 to CUser::TryRegisterIncDecHPEffect (KMST 66)
  kIncDecHpEffectDelayed = 35,
  // u32 amount to MakeIncDecHPEffect, raised 20 px by IsTryHPRecoveryJust
  kIncDecHpRegenEffect = 36,
  kEffectUol = 37,
  kPvpRage = 38,
  kPvpChampion = 39,
  kPvpGradeUp = 40,
  kPvpRevive = 41,
  kJobEffect = 42,
  kFadeInOut = 43,
  kMobSkillHit = 44,
  kAswanSiegeAttack = 45,
  kBlindEffect = 46,
  kBossShieldCount = 47,
  kResetOnStateForOnOffSkill = 48,
  kJewelCraft = 49,
  kConsumeEffect = 50,
  // Effect/BasicEff.img/PetBuff (StringPool 10712) on the user, no body
  kPetBuff = 51,
  kLotteryUiResult = 52,
  kLeftMonsterNumber = 53,
  kReservedEffectRepeat = 54,
  kRobbinsBomb = 55,
  kSkillMode = 56,
  kActQuestComplete = 57,
  kPoint = 58,
  kSpeechBalloon = 59,
  kTextEffect = 60,
  kSkillPreLoopEnd = 61,
  kAiming = 62,
  // u32 result, u32 from item, u32 to item, StringPool 11832 (stat transfer)
  kSuccessionResult = 63,
  // u32 skill, u32 character: Skill/%03d.img/skill/%07d/moveEffect on them
  kSkillMoveEffect = 64,
  // u32 item: Effect/ItemEff.img/%d/arrive then wait (StringPool 8205)
  kItemEffectArrive = 65,
  // ends kItemEffectArrive, no body
  kItemEffectArriveEnd = 66,
  // CUIStatusBar::StartUserEffect67Timer 0x12D8C60: no body, a 10 s timer
  kUnknown67 = 67,
  // Effect/BasicEff.img/MonsterBook/setComplete (StringPool 8935)
  kMonsterBookSetComplete = 68,
  // "Familiar Escape!" (StringPool 9185) as a chat log line
  kFamiliarEscape = 69,
  // CUser::OnFoxManActionSetUsed (KMST User_ActionSetUsed 68)
  kActionSetUsed = 70,
};

// What CUser::OnChat 0x145FB80 reads after the character id
struct UserChatMessage {
  uint32_t character_id = 0;
  bool admin = false;
  std::string_view text;
  bool only_balloon = false;
  bool show_world_name = false;
  uint8_t world_id = 0;
};

// CUserPool::OnUserCommonPacket 0x155CF40 -> CUser::OnChat 0x145FB80
[[nodiscard]] OutPacket UserChat(const UserChatMessage& message);

// CUserPool::OnUserRemotePacket -> CUser::OnEffect 0x14659E0
[[nodiscard]] OutPacket UserEffectRemote(uint32_t character_id,
                                         UserEffectType type);

// What CUser::OnEffect 0x14659E0 case 37 reads after the type
struct EffectUol {
  std::string_view uol;
  // Played over the face layer instead of above the head
  bool on_face = false;
  int32_t duration = 0;
  // 1 raises a remote's layer 25 px, 2 adds a u32 item for play_item_sound
  int32_t option = 0;
};

// 0x14659E0 case 37 for others, the relay of a CP 388
[[nodiscard]] OutPacket UserEffectRemoteEffectUol(uint32_t character_id,
                                                  const EffectUol& effect);

// LP 469, CUser::OnSetOneTimeAction 0x1412E10, the relay of a CP 389
[[nodiscard]] OutPacket UserSetOneTimeAction(uint32_t character_id,
                                             int32_t action, int32_t duration);

// CUserLocal::OnPacket -> CUser::OnEffect 0x14659E0, no character id
[[nodiscard]] OutPacket UserEffectLocal(UserEffectType type);

// 0x14659E0 case 8: u8 effect, u32 slot, then CPet::ShowEffect 0xBC44C0
[[nodiscard]] OutPacket UserEffectLocalPet(game::pet::PetEffect effect,
                                           uint8_t slot);
[[nodiscard]] OutPacket UserEffectRemotePet(uint32_t character_id,
                                            game::pet::PetEffect effect,
                                            uint8_t slot);

// What CUser::OnEffect 0x14659E0 case 7 reads per line
struct QuestEffectItem {
  int32_t item_id = 0;
  int32_t count = 0;
};

// 0x14659E0 case 7 locally: u8 count, then (item id, count) per line
[[nodiscard]] OutPacket UserEffectLocalQuest(
    std::span<const QuestEffectItem> items);

// What CUser::OnEffect 0x14659E0 case 11 reads after a Safety Charm
struct ProtectOnDieItemUse {
  // StringPool 3690 with the counts, else 3691 with the item's name
  bool show_counts = false;
  uint8_t times_left = 0;
  uint8_t days_left = 0;
  int32_t item_id = 0;
};

// 0x14659E0 case 11: u8 show counts, u8 times, u8 days, u32 item
[[nodiscard]] OutPacket UserEffectLocalProtectOnDieItemUse(
    const ProtectOnDieItemUse& used);
// 0x14659E0 case 25: u8 Respawn Tokens left, StringPool 6203
[[nodiscard]] OutPacket UserEffectLocalUpgradeTombItemUse(uint8_t left);
// 0x14659E0 case 26: the Respawn Pass's FILETIME expiry, StringPool 6204
[[nodiscard]] OutPacket UserEffectLocalPremiumUpgradeTombItemUse(
    int64_t date_expire);

// CUserLocal::OnSetBuffProtector 0x14CD9F0 (LP 648) -> CWvsContext+28672
[[nodiscard]] OutPacket SetBuffProtector(int32_t item_id);

// CUserLocal::OnUserRespawn 0x149D210: only 0 revives, any value is echoed
enum class UserRespawnResult : uint32_t {
  kRevived = 0,
};

// LP 692 0x149D210: CUserLocal::OnRevive and 3000 ms at CUser+0x8CAC
[[nodiscard]] OutPacket UserRespawn(uint32_t character_id,
                                    UserRespawnResult result);

// 0x14659E0 case 36: the green regen number, one row higher while the
// client shows its own recovery tick (IsTryHPRecoveryJust)
[[nodiscard]] OutPacket UserEffectLocalIncDecHpRegen(int32_t amount);
[[nodiscard]] OutPacket UserEffectRemoteIncDecHpRegen(uint32_t character_id,
                                                      int32_t amount);

// 0x14659E0 case 64 draws on moved_character_id, a remote user of the viewer
[[nodiscard]] OutPacket UserEffectRemoteSkillMoveEffect(
    uint32_t character_id, int32_t skill_id, uint32_t moved_character_id);

[[nodiscard]] OutPacket UserEffectLocalIncDecHpEx(int32_t delta);
[[nodiscard]] OutPacket UserEffectRemoteIncDecHpEx(uint32_t character_id,
                                                   int32_t delta);

// 0x14659E0 case 1 SkillUse: u32 skill, u8 the user's level, u8 the skill
// level (none for 51100006, 0x14666A4), then the u32 the skill's branch reads
[[nodiscard]] OutPacket UserEffectRemoteSkillUse(
    uint32_t character_id, int32_t skill_id, int32_t character_level,
    std::optional<int32_t> skill_level, std::span<const int32_t> tail);

[[nodiscard]] OutPacket UserEffectSkillUseBySummoned(
    std::optional<uint32_t> remote_character_id, int32_t summoned_skill_id,
    int32_t skill_id, uint8_t character_level, uint8_t skill_level);

// 0x14659E0 case 1 for 4331006 (0x1466ABA): the SkillUse head, u8, u32 mob
[[nodiscard]] OutPacket UserEffectRemoteChainsOfHell(
    uint32_t character_id, int32_t skill_id, int32_t character_level,
    int32_t skill_level, bool facing_left, uint32_t mob_id);

// 0x14659E0 case 1 for 1320016 and 22160000: the SkillUse head, u8 show
[[nodiscard]] OutPacket UserEffectLocalPassiveToggle(int32_t skill_id,
                                                     int32_t character_level,
                                                     int32_t skill_level,
                                                     bool show);
[[nodiscard]] OutPacket UserEffectRemotePassiveToggle(uint32_t character_id,
                                                      int32_t skill_id,
                                                      int32_t character_level,
                                                      int32_t skill_level,
                                                      bool show);

// 0x14659E0 case 9 SkillSpecial for Dark Shock (0x1467C4C): u32 skill, two u8
// it drops, then the origin and destination it keeps at CUser +47208
[[nodiscard]] OutPacket UserEffectRemoteSkillSpecial(
    uint32_t character_id, int32_t skill_id, int32_t skill_level,
    std::span<const int32_t> tail);
// 0x14659E0 case 61 RegisterPreLoopEndEffect: u32 skill, u32 loop ms
[[nodiscard]] OutPacket UserEffectLocalSkillPreLoopEnd(int32_t skill_id,
                                                       int32_t duration_ms);
[[nodiscard]] OutPacket UserEffectRemoteSkillPreLoopEnd(uint32_t character_id,
                                                        int32_t skill_id,
                                                        int32_t duration_ms);

// 0x14659E0 case 9 for a skill whose branch reads no more: u32 skill only
[[nodiscard]] OutPacket UserEffectLocalSkillSpecial(int32_t skill_id);
[[nodiscard]] OutPacket UserEffectRemoteSkillSpecial(uint32_t character_id,
                                                     int32_t skill_id);

// 0x14659E0 case 3: u32 skill, u8 level, the skill's affected animation.
// Only 31111003 and 25121006 read more, and neither is a party skill
[[nodiscard]] OutPacket UserEffectLocalSkillAffected(int32_t skill_id,
                                                     int32_t level);
[[nodiscard]] OutPacket UserEffectRemoteSkillAffected(uint32_t character_id,
                                                      int32_t skill_id,
                                                      int32_t level);
// 0x1467A25: 31111003 reads a u32 heal for TryRegisterIncDecHPEffect
[[nodiscard]] OutPacket UserEffectLocalSkillAffectedHeal(int32_t skill_id,
                                                         int32_t level,
                                                         int32_t heal);
[[nodiscard]] OutPacket UserEffectRemoteSkillAffectedHeal(uint32_t character_id,
                                                          int32_t skill_id,
                                                          int32_t level,
                                                          int32_t heal);

// ShowSkillAffected 0x1432250 appends no suffix to the effect UOL for -1
inline constexpr int32_t kSkillAffectedNoSuffix = -1;

// 0x14659E0 case 5 -> ShowSkillAffected 0x1432250 (affected<suffix>/<select>)
struct SkillAffectedSelect {
  int32_t select = 0;
  int32_t suffix = kSkillAffectedNoSuffix;
  int32_t skill_id = 0;
  int32_t level = 0;
  // specialAffected instead of affected
  bool special = false;
};
[[nodiscard]] OutPacket UserEffectLocalSkillAffectedSelect(
    const SkillAffectedSelect& effect);
[[nodiscard]] OutPacket UserEffectRemoteSkillAffectedSelect(
    uint32_t character_id, const SkillAffectedSelect& effect);

// 0x14659E0 case 23 -> CAnimationDisplayer::Effect_Reserved 0x50F280: u8
// bScreenCoord, u32 rX, u32 rY, str scene (KMST RESERVEDINFO names)
[[nodiscard]] OutPacket UserEffectLocalReserved(bool screen_coord, int32_t r_x,
                                                int32_t r_y,
                                                std::string_view scene);

// 0x14659E0 case 28 -> an Effect.wz animation over the user
[[nodiscard]] OutPacket UserEffectLocalAvatarOriented(std::string_view path);
[[nodiscard]] OutPacket UserEffectRemoteAvatarOriented(uint32_t character_id,
                                                       std::string_view path);

// 0x14659E0 case 19: u32 item sound, u8 shown, str UOL when shown
[[nodiscard]] OutPacket UserEffectLocalLotteryUse(int32_t item_id,
                                                  std::string_view effect);
[[nodiscard]] OutPacket UserEffectRemoteLotteryUse(uint32_t character_id,
                                                   int32_t item_id,
                                                   std::string_view effect);

// 0x14659E0 case 52: the prize of the last LP 42 into CUISpecialLotteryDlg
[[nodiscard]] OutPacket UserEffectLocalLotteryUiResult(uint8_t effect_result,
                                                       int32_t item_id,
                                                       int32_t count);

// CUserLocal::OnDoLotteryUI 0x148BB30 opens or refills CUISpecialLotteryDlg
[[nodiscard]] OutPacket UserDoLotteryUI(int16_t position,
                                        int32_t lottery_item_id,
                                        bool irrevocable,
                                        std::span<const int32_t> shown_items);

struct FadeInOut {
  int32_t fade_in_ms = 0;
  int32_t hold_ms = 0;
  int32_t fade_out_ms = 0;
  uint8_t alpha = 0;
};
// 0x14659E0 case 43 -> RegisterFadeInOutAnimation, black over the screen
[[nodiscard]] OutPacket UserEffectLocalFadeInOut(const FadeInOut& fade);

// CUserLocal::OnVideoByScript 0x14B23D0: str path, u8 mute_sound
[[nodiscard]] OutPacket VideoByScript(std::string_view path, bool mute_sound);

// CUserLocal::OnChatMsg 0x14CCC70: one line in the local chat log
[[nodiscard]] OutPacket UserChatMsg(ChatLogType type, std::string_view text);

[[nodiscard]] OutPacket UserSetUtilDlg(std::string_view text, int32_t npc_id);

// CUserLocal::OnSkillCooltimeSet 0x1499F20 for one skill, 0 seconds clears
[[nodiscard]] OutPacket SkillCooltimeSet(int32_t skill_id, int32_t seconds);

// CUserLocal::OnFinalAttackRequest 0x149CBA0: the final attack to fire
[[nodiscard]] OutPacket UserFinalAttackRequest(
    const game::skill::FinalAttackGrant& grant);

// CUserLocal::OnChangeLarknessStack 0x148B990: gauges and stacks, no LP 45
[[nodiscard]] OutPacket ChangeLarknessStack(
    const game::stat::LarknessState& state);

// CUserLocal::OnUserBonusAttackRequest 0x1532350 (LP 723): mob i waits i delays
[[nodiscard]] OutPacket UserBonusAttackRequest(
    int32_t skill_id, int32_t attack_count, std::span<const uint32_t> mob_ids,
    std::chrono::milliseconds mob_delay);

// CUserLocal::OnExplosionAttack 0x14D6B40 (LP 619): the explosion at the mob
[[nodiscard]] OutPacket UserExplosionAttack(int32_t skill_id, int32_t x,
                                            int32_t y, uint32_t mob_id,
                                            uint32_t key);

// CUserLocal::OnFlameWizardElementFlameSummon 0x149E180 (LP 707), no payload
[[nodiscard]] OutPacket FlameWizardElementFlameSummon();

// TryRegisterTeleportByCalling 0x1498480 echoes CP 246 for every type but 3
enum class TeleportCallingType : uint8_t {
  kNoEcho = 3,
};

// CUserLocal::OnTeleport 0x14D60F0 (LP 579): the user moves to (x, y)
[[nodiscard]] OutPacket UserTeleportByCalling(bool excl_request_reset,
                                              TeleportCallingType type,
                                              uint32_t caller_id, int16_t x,
                                              int16_t y);

[[nodiscard]] OutPacket UserBuffzoneEffect(int32_t item_id);

// CUserLocal::OnDodgeSkillReady 0x1533CA0 (LP 642) reads no payload
[[nodiscard]] OutPacket DodgeSkillReady();

// CUserLocal::OnSetFlipTheCoinEnabled 0x148BF70 (LP 659) -> CUserLocal+55236
[[nodiscard]] OutPacket SetFlipTheCoinEnabled(bool enabled);

// CUserLocal::OnRequestExJablin 0x1486DF0 (LP 622) reads nothing, arms +0xD40C
[[nodiscard]] OutPacket UserRequestExJablin();

// CUserLocal::OnSeverAckMobZoneStateChange 0x148BEA0 lets CP 421 go again
[[nodiscard]] OutPacket UserSeverAckMobZoneStateChange();

// CUserLocal::OnOpenUI 0x148B910: u16 type into CWvsContext::UI_Open
[[nodiscard]] OutPacket UserOpenUI(uint16_t ui_type);

struct BalloonMessage {
  std::string_view text;
  uint16_t width = 0;
  uint16_t seconds = 0;
  std::optional<std::pair<int32_t, int32_t>> position;
};

[[nodiscard]] OutPacket UserBalloonMsg(const BalloonMessage& balloon);
[[nodiscard]] OutPacket UserEmotionLocal(int32_t emotion, int32_t duration_ms);

// CUserLocal::OnOpenUIWithOption 0x14D6660: only UI 213 reads the option
[[nodiscard]] OutPacket UserOpenUIWithOption(int32_t ui_type, int32_t option,
                                             std::span<const int32_t> values);

[[nodiscard]] OutPacket UserCloseUI(uint8_t ui_type);

// CUserLocal::OnBagItemUseResult 0x14B9FD0: new_bag makes an empty BagData
[[nodiscard]] OutPacket BagItemUseResult(uint8_t bag_index, int32_t bag_item_id,
                                         bool new_bag);

// CUserLocal::OnModComboResponse 0x14C47A0: u32 into CUserLocal+0xD2CC
[[nodiscard]] OutPacket ModComboResponse(int32_t combo);

// CUserLocal::OnDKTransformSkillSlotResult 0x14892F0: one or two slots
[[nodiscard]] OutPacket DKTransformSkillSlotResult(uint8_t slot,
                                                   int32_t skill_id);
[[nodiscard]] OutPacket DKTransformSkillSlotResult(uint8_t slot,
                                                   int32_t skill_id,
                                                   uint8_t second_slot,
                                                   int32_t second_skill_id);
// 0x14892F0 u8 0: the window keeps what it shows
[[nodiscard]] OutPacket DKTransformSkillSlotRefused();

// CUserLocal::OnIncJudgementStackResponse 0x14C4970 -> CUserLocal+54100
[[nodiscard]] OutPacket IncJudgementStackResponse(uint8_t count);

// CUserLocal::OnJaguarSkill 0x1493F70: the skill the jaguar now plays
[[nodiscard]] OutPacket JaguarSkill(int32_t skill_id);

// 0x14659E0 case 1 for 30001061: the SkillUse head, u8 capture result
[[nodiscard]] OutPacket UserEffectLocalCaptureResult(int32_t skill_id,
                                                     int32_t character_level,
                                                     int32_t skill_level,
                                                     uint8_t result);
[[nodiscard]] OutPacket UserEffectRemoteCaptureResult(uint32_t character_id,
                                                      int32_t skill_id,
                                                      int32_t character_level,
                                                      int32_t skill_level,
                                                      uint8_t result);
// 0x14659E0 case 1 for 30001062: the SkillUse head, u8 left, u16 x, u16 y
[[nodiscard]] OutPacket UserEffectLocalCallOfTheHunter(int32_t skill_id,
                                                       int32_t character_level,
                                                       int32_t skill_level,
                                                       bool left, int16_t x,
                                                       int16_t y);
[[nodiscard]] OutPacket UserEffectRemoteCallOfTheHunter(
    uint32_t character_id, int32_t skill_id, int32_t character_level,
    int32_t skill_level, bool left, int16_t x, int16_t y);

// What 0x14659E0 case 70 hands CUser::OnFoxManActionSetUsed 0x14468B0
struct FoxManActionSetUsed {
  uint16_t fox_man_type = 0;
  // CFoxManInfo::GetEvent 0x8B8C90 number of the action set
  uint32_t action_set = 0;
  bool upgraded = false;
  uint8_t skill_level = 0;
};
// Plays the action set on the user's FoxMan, on a local one only if forced
[[nodiscard]] OutPacket UserEffectLocalFoxManActionSetUsed(
    const FoxManActionSetUsed& used, bool force);
[[nodiscard]] OutPacket UserEffectRemoteFoxManActionSetUsed(
    uint32_t character_id, const FoxManActionSetUsed& used);
// 0x14C47F0: SetExclRequestSent(0), then the LP 607 body
[[nodiscard]] OutPacket IncComboResponseByComboRecharge(int32_t combo);

// CUserLocal::OnHireTutor 0x14A2DC0: u8, 0 removes the tutor
[[nodiscard]] OutPacket UserHireTutor(bool hire);
// CUserLocal::OnTutorMsg 0x14AE3E0 u8 1: CTutor::OnMessage hint and ms
[[nodiscard]] OutPacket UserTutorHint(int32_t hint, int32_t duration_ms);
// 0x14AE3E0 u8 0: a balloon of the text, its width and ms
[[nodiscard]] OutPacket UserTutorSay(std::string_view text, int32_t width,
                                     int32_t duration_ms);

// CUserLocal::OnB2BodyResult 0x14DADB0 case 0: one body, the summon owner's
[[nodiscard]] OutPacket UserB2BodyCreateResult(
    uint32_t owner_id, int32_t field_id, uint8_t flag,
    const game::field::B2BodyCreateRequest& body);
// OnB2BodyResult case 3: the velocity GetBodyFromSkillID's body takes
[[nodiscard]] OutPacket UserB2BodySetVelocityResult(uint32_t owner_id,
                                                    int32_t field_id,
                                                    uint32_t body_owner_id,
                                                    int32_t skill_id,
                                                    int32_t vx, int32_t vy);
// CUserLocal::OnB2BodyResult 0x14DADB0 case 4: one body of a remote owner
[[nodiscard]] OutPacket UserB2BodyResult(uint32_t owner_id, int32_t field_id,
                                         const game::field::B2BodyRequest& body,
                                         int32_t life_ms);

// CUser::OnRepeatSkillControl 0x14635A0: u32 skill, u8 unread, u8 level, state
[[nodiscard]] OutPacket RepeatSkillControl(uint32_t character_id,
                                           int32_t skill_id, uint8_t level,
                                           uint8_t state);
// CUser::OnTeslaTriangle 0x143DA00: the first coil holds the triangle
[[nodiscard]] OutPacket UserTeslaTriangle(uint32_t owner_id,
                                          std::span<const uint32_t> coil_ids);
// CUser::OnKishinShoukanBounds 0x14188F0 from OnUserCommonPacket 0x155CF40
[[nodiscard]] OutPacket KishinShoukanBounds(
    uint32_t owner_id, uint32_t summoned_a, uint32_t summoned_b,
    const game::summoned::SummonedBounds& bounds);
// CUserLocal::OnSoulBombAttack 0x1544910: one 42100007 rect per point
[[nodiscard]] OutPacket UserSoulBombAttack(
    std::chrono::milliseconds delay,
    std::span<const game::combat::AttackPoint> points);

// LP 636, CUserLocal::OnRuneStoneUseAck 0x14AF3F0: the time only for a wait
[[nodiscard]] OutPacket RuneStoneUseAck(game::rune_stone::RuneResultType result,
                                        std::chrono::milliseconds remain);
// LP 702, CUserLocal::OnRuneStoneSkillAck 0x148C6E0
[[nodiscard]] OutPacket RuneStoneSkillAck(game::rune_stone::RuneStoneType type);
// LP 703, CUserLocal::ResetRuneStoneAction 0x14A4220, no body
[[nodiscard]] OutPacket ResetRuneStoneAction();

// CUserLocal::OnMoveParticleEff 0x14B4A40 read order
struct MoveParticle {
  std::string_view type;
  int16_t start_x = 0;
  int16_t start_y = 0;
  int16_t end_x = 0;
  int16_t end_y = 0;
  uint16_t move_ms = 0;
  uint16_t total_count = 0;
  uint16_t spray_min = 0;
  uint16_t spray_max = 0;
};

// LP 699 -> CAnimationDisplayer::RegisterMoveRandSprayEffect 0x522C50
[[nodiscard]] OutPacket MoveParticleEff(const MoveParticle& particle);

struct ExplodeVictim {
  uint32_t character_id = 0;
  int32_t damage = 0;
};

[[nodiscard]] OutPacket UserExplode(uint32_t character_id, int32_t reason,
                                    int16_t x, int16_t y,
                                    std::span<const ExplodeVictim> victims);

[[nodiscard]] OutPacket SetDead(uint8_t effect);

}  // namespace lonems::net::packets::user

#endif  // LONEMS_NET_PACKETS_USER_USER_PACKET_H_
