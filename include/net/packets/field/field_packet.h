#ifndef LONEMS_NET_PACKETS_FIELD_FIELD_PACKET_H_
#define LONEMS_NET_PACKETS_FIELD_FIELD_PACKET_H_

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "game/field/pool/falling_catcher_pool.h"
#include "game/field/quick_move/quick_move.h"
#include "game/mob/elite_mob/elite_stage.h"
#include "net/packet.h"

namespace lonems::game::combat {
enum class ForceAtomType : int32_t;
struct ForceAtomInfo;
struct ForceAtomRect;
}  // namespace lonems::game::combat

namespace lonems::net::packets::field {

struct ObtacleAtomInfo {
  uint32_t type = 0;
  uint32_t key = 0;
  int32_t x = 0;
  int32_t y = 0;
  int32_t speed = 0;
  int32_t speed_factor = 0;
  uint32_t unused = 0;
  uint32_t radius = 0;
  uint32_t damage_r = 0;
  uint32_t delay_ms = 0;
  uint32_t distance = 0;
  uint32_t angle = 0;

  void Encode(OutPacket& packet) const;
};

struct ObtacleAtomCreateEffect {
  uint32_t effect_id = 0;
  bool flip = false;
  uint32_t duration_ms = 0;
  int32_t y = 0;
  int32_t x1 = 0;
  int32_t x2 = 0;
};

[[nodiscard]] OutPacket ObtacleAtomCreate(
    std::span<const ObtacleAtomInfo> atoms,
    const std::optional<ObtacleAtomCreateEffect>& effect = std::nullopt);

[[nodiscard]] OutPacket ObtacleAtomClear();

enum class DebuffObjKind : uint8_t {
  kOneShot = 0,
  kPersistent = 1,
};

struct DebuffObjEntry {
  uint32_t key = 0;
  uint32_t data_type = 0;
  std::string_view tag;
  std::string_view effect;
  DebuffObjKind kind = DebuffObjKind::kPersistent;
};

[[nodiscard]] OutPacket DebuffObjOn(std::span<const DebuffObjEntry> entries);

[[nodiscard]] OutPacket DebuffObjOnIfAbsent(
    std::span<const DebuffObjEntry> entries);

[[nodiscard]] OutPacket DebuffObjOff();

[[nodiscard]] OutPacket FieldCreateFallingCatcher(
    std::string_view effect, uint32_t key,
    std::span<const game::field::FallingCatcherPoint> points);

[[nodiscard]] OutPacket FieldValue(std::string_view key,
                                   std::string_view value);

[[nodiscard]] OutPacket DeathCountInfo(int32_t lives_left);

// LP 433 CField::OnEliteState 0x7A8E60: BGM for stage 2, BGM and back for 3
[[nodiscard]] OutPacket EliteState(game::mob::EliteStage stage, bool skip_popup,
                                   std::string_view bgm, std::string_view back);

// CField::OnGroupMessage nType, the same value CP 316 sends
enum class GroupMessageType : uint8_t {
  kFriend = 0,
  kParty = 1,
  kGuild = 2,
  kAlliance = 3,
  kExpedition = 6,
};

// CField::OnGroupMessage 0x7B2080 (LP 375)
[[nodiscard]] OutPacket GroupMessage(GroupMessageType type,
                                     std::string_view name,
                                     std::string_view text);

// CP 318 u8 flag. CField::SendChatMsgWhisper 0x7AAEB0 and its senders
enum class WhisperRequest : uint8_t {
  kFind = 5,
  kWhisper = 6,
  // The target is in the set at dword_1E27BB4 + 92, the client name is unknown
  kWhisperListed = 7,
  kBlocked = 0x22,
  // CTabFriend::OnClick 0x13E1D59, CField::SendLocationWhisper 0x7AB9A0
  kFindLocation = 0x44,
  // The StringPool 3872-3877 and 12821 names, the client name is unknown
  kWhisperReserved = 0x86,
};

// CField::OnWhisper 0x7B2450 u8 type
enum class WhisperType : uint8_t {
  kFindResult = 9,
  kWhisperResult = 10,
  kWhisper = 0x12,
  kMonsterLifeWhisper = 19,
  kBlocked = 0x22,
  kFindLocationResult = 0x48,
  kReservedResult = 0x8A,
  kBlowWeather = 146,
};

// CField::OnWhisper 0x7B2BB7 find result
enum class WhisperFindResult : uint8_t {
  kField = 1,
  kCashShop = 2,
  kChannel = 3,
  kNotFound = 4,
  kMonsterLife = 5,
  kRegionServer = 6,
  kIndunServer = 7,
};

// CField::OnWhisper 0x7B2450: the x and y go only with kFindResult
[[nodiscard]] OutPacket WhisperFindInField(WhisperType type,
                                           std::string_view name,
                                           uint32_t field_id, int32_t x,
                                           int32_t y);
// The value is the channel for kChannel, nothing reads it otherwise
[[nodiscard]] OutPacket WhisperFound(WhisperType type, std::string_view name,
                                     WhisperFindResult result,
                                     uint32_t value = 0);
[[nodiscard]] OutPacket WhisperResult(WhisperType type, std::string_view target,
                                      bool delivered);
[[nodiscard]] OutPacket WhisperMessage(std::string_view sender,
                                       uint8_t channel_id, bool is_admin,
                                       std::string_view text);
[[nodiscard]] OutPacket WhisperBlocked(std::string_view name);

// CField::OnChatLetClientConnect 0x788790 connects the chat socket only when
// the id is CWvsContext+8724, the local character
[[nodiscard]] OutPacket ChatLetClientConnect(uint32_t character_id);

// CField::OnChangeMobZone 0x78B180: the zone a zone mob shows (0 none)
[[nodiscard]] OutPacket ChangeMobZone(uint32_t mob_id, int32_t zone);

// CField::OnSetQuickMoveInfo 0x7A8B10. An empty list hides the button
[[nodiscard]] OutPacket SetQuickMoveInfo(
    const game::field::QuickMoveList& list);

// CField::OnTransferFieldReqIgnored 0x7AD890 codes, named from their text
enum class TransferFieldReqIgnoredCode : uint8_t {
  kPortalClosed = 1,
  kCannotGoThere = 2,
  kGroundForce = 3,
  kCannotTeleport = 4,
  kGroundForce5 = 5,
  kPartyLevelDifference = 6,
  kPartyMembersOnly = 7,
  kPartyLeaderOnly = 8,
  kPartyNotGathered = 9,
  kExpeditionMembersOnly = 10,
  kDungeonsFull = 11,
  kEntranceTimeExpired = 12,
  kFieldsFull = 18,
  kReformParty = 19,
  kCashShopUnavailable = 20,
};

// Unlocks exclusive requests and shows the code's message
[[nodiscard]] OutPacket TransferFieldReqIgnored(
    TransferFieldReqIgnoredCode code);

// CField::OnTransferChannelReqIgnored 0x7ADC80 codes, named from their text
enum class TransferChannelReqIgnoredCode : uint8_t {
  kCannotMoveToChannel = 1,
  kCannotEnterCashShop = 2,
  kCannotEnterMonsterLife = 3,
  kPvEServerOnly = 4,
  kCashShopRestricted = 5,
  kCannotDoItNow = 6,
  kPlayerNotFound = 7,
  kCannotMoveToChannel8 = 8,
  kItcUnavailable = 9,
  kItcUserCountLimit = 10,
  kItcLevelLimit = 11,
};

// Unlocks exclusive requests and shows the code's message
[[nodiscard]] OutPacket TransferChannelReqIgnored(
    TransferChannelReqIgnoredCode code);

// CField::OnClock 0x797360 u8 clock type
enum class ClockType : uint8_t {
  kEventTimer = 0,
  kWallClock = 1,
  // u32 seconds left, CClock at CField+1008 counts down from it
  kCountdown = 2,
  kPvpTimeCounter = 3,
  kTimerGauge = 4,
  kArrowCountdown = 5,
  kTimer3Countdown = 6,
  // CField::OnClock 0x797360 -> GiantBoss gauge
  kGiantBoss = 7,
  kSmallCountdown = 101,
};

// LP 389 with a countdown. A negative value is skipped by the client
[[nodiscard]] OutPacket Clock(int32_t seconds);
// CField::OnDestroyClock 0x782540 (LP 396)
[[nodiscard]] OutPacket DestroyClock();

[[nodiscard]] OutPacket ClockWithArrow(bool slow, int32_t seconds);
[[nodiscard]] OutPacket TimerGauge(int32_t total_ms, int32_t remaining_ms);
[[nodiscard]] OutPacket DestroyTimerGauge();

[[nodiscard]] OutPacket GiantBossClock(int32_t total_ms, int32_t remaining_ms);
[[nodiscard]] OutPacket DestroyGiantBossClock();

struct GiantBossFieldVariable {
  std::string_view room;
  std::string_view progress;
};

[[nodiscard]] OutPacket GiantBossSetFieldVariables(
    std::span<const GiantBossFieldVariable> variables);
[[nodiscard]] OutPacket GiantBossPortalOpen(std::string_view name,
                                            int32_t state);

// The body type byte of LP 417 (CField::OnB2FootHoldCreate 0x7B3F70)
enum class B2FootHoldBodyType : uint8_t {
  kWreckage = 7,
  kWreckageDebris = 9,
};

struct B2FootHoldBody {
  B2FootHoldBodyType body_type = B2FootHoldBodyType::kWreckageDebris;
  int16_t x = 0;
  int16_t y = 0;
  int16_t life_seconds = 0;
  // b2FixtureDef density, friction and restitution, each times 10
  uint16_t density = 0;
  uint16_t friction = 0;
  uint16_t restitution = 0;
  uint16_t velocity_y = 0;
};

// CField::OnB2FootHoldCreate 0x7B3F70
[[nodiscard]] OutPacket B2FootHoldCreate(
    int32_t field_id, std::span<const B2FootHoldBody> bodies);

struct FootHoldGroup {
  std::string_view name;
  bool active = false;
  std::span<const int32_t> serial_numbers;
};

[[nodiscard]] OutPacket FootHoldInfo(std::span<const FootHoldGroup> groups);

// LP 1059 / 1018 u8: which StringPool line the client prints
enum class ClosingNoticeKind : uint8_t {
  // StringPool 4992 / 4995: closes unless the boss is summoned in time
  kUntilSummon = 0,
  // StringPool 4993 / 4996: closes in the given minutes
  kUntilClose = 1,
};

// CField::OnZakumTimer 0x7AE4D0: u8 kind, i32 minutes (0 prints closed)
[[nodiscard]] OutPacket ZakumTimer(ClosingNoticeKind kind, int32_t minutes);
// 0x7B1380, OnZakumTimer's layout with the Horntail's Cave lines
[[nodiscard]] OutPacket HorntailCaveClosureNotice(ClosingNoticeKind kind,
                                                  int32_t minutes);

// CField::OnFieldEffect 0x7B82D0 type. v162 lacks KMST 8 and 9
enum class FieldEffectType : uint8_t {
  kSummon = 0,
  kTremble = 1,
  kObject = 2,
  kObjectDisable = 3,
  kScreen = 4,
  kSound = 5,
  kMobHpTag = 6,
  kChangeBgm = 7,
  kRewordRullet = 8,
  kTopScreen = 9,
  kScreenDelayed = 10,
  kTopScreenDelayed = 11,
  kScreenAutoLetterBox = 12,
  kFloatingUi = 13,
  kBlind = 14,
  kGrayScale = 15,
  kOnOffLayer = 16,
  kOverlap = 17,
  kOverlapDetail = 18,
  kRemoveOverlapDetail = 19,
  kColorChange = 20,
  kStageClear = 21,
  kPlayBgm = 22,
};

// LP 380 type 1 -> Effect_Tremble(force, heavy, delay)
[[nodiscard]] OutPacket FieldEffectTremble(bool heavy, int32_t delay_ms,
                                           uint16_t force);
// LP 380 type 4: a path without .img is under Map/Effect.img
[[nodiscard]] OutPacket FieldEffectScreen(std::string_view path);
// CField::ShowScreenEffect 0x79E920 adds this to the screen layer's z
inline constexpr int32_t kScreenEffectZOffset = 0;
// Centred on screen and never flipped, 1024x768 art gets side bars
[[nodiscard]] OutPacket FieldEffectScreenAutoLetterBox(std::string_view path,
                                                       int32_t z_offset);
// LP 380 type 5: a path without .img is under Sound/Field.img
[[nodiscard]] OutPacket FieldEffectSound(std::string_view path);
// LP 380 type 2 -> SetObjectState(name, -1), replays the obj's current state
[[nodiscard]] OutPacket FieldEffectObject(std::string_view name);
// LP 380 type 9 -> ShowTopScreenEffect(path, 0)
[[nodiscard]] OutPacket FieldEffectTopScreen(std::string_view path);
// LP 380 type 21: UIWindow4.img/stageClear/onlyExp with exp drawn when >= 0
[[nodiscard]] OutPacket FieldEffectStageClear(int32_t exp);

// CField_KillCount::OnKillCountInfo 0x80A480 -> m_nOnKill, drawn under the map
[[nodiscard]] OutPacket FieldKillCount(int32_t count);

struct ChangingObjectState {
  std::string_view name;
  int32_t state = 0;
};
// CField::OnSetObjectState 0x79F5E0: a named Map.wz obj to a state
[[nodiscard]] OutPacket SetObjectState(std::string_view name, int32_t state);
// CField::OnSetChangingObjectStates 0x79DD80: u32 n, n x (str, u32)
[[nodiscard]] OutPacket SetChangingObjectStates(
    std::span<const ChangingObjectState> states);
// CField::OnResetChangingObjectStates 0x788090: every named obj to state 0
[[nodiscard]] OutPacket ResetChangingObjectStates();

// LP 380 type 7 -> PlayBGM("Sound/" + path) from start_ms
[[nodiscard]] OutPacket FieldEffectChangeBgm(std::string_view path,
                                             int32_t start_ms);

// LP 380 type 14 colour layer, faded to alpha over ms
struct FieldBlind {
  bool on = false;
  uint16_t alpha = 0;
  uint16_t red = 0;
  uint16_t green = 0;
  uint16_t blue = 0;
  int32_t ms = 0;
};
[[nodiscard]] OutPacket FieldEffectBlind(const FieldBlind& blind);

struct MobHpTag {
  int32_t template_id = 0;
  int32_t hp = 0;
  int32_t max_hp = 0;
  uint8_t tag_color = 0;
  uint8_t tag_bgcolor = 0;
};
[[nodiscard]] OutPacket FieldEffectMobHpTag(const MobHpTag& tag);

// CField::OnCreateForceAtom 0x7B4520 (LP 411): a user's atom at one mob
[[nodiscard]] OutPacket CreateForceAtom(
    uint32_t character_id, game::combat::ForceAtomType type,
    uint32_t target_mob_id, int32_t skill_id,
    const game::combat::ForceAtomInfo& atom);

// LP 411 by a mob of a type 0 / 9 / 14: they fly at whoever receives it
[[nodiscard]] OutPacket CreateMobStartLocalForceAtom(
    uint32_t character_id, uint32_t mob_id, game::combat::ForceAtomType type,
    std::span<const game::combat::ForceAtomInfo> atoms);

// LP 411 by a mob: type 11 atoms start in the rect and cycle the targets
[[nodiscard]] OutPacket CreateMobForceAtom(
    uint32_t character_id, uint32_t mob_id, std::span<const uint32_t> targets,
    int32_t skill_id, std::span<const game::combat::ForceAtomInfo> atoms,
    const game::combat::ForceAtomRect& rect, int32_t item_id);

// LP 411 by a user of a count list type with no tail: atom i at target i
[[nodiscard]] OutPacket CreateUserForceAtomTargets(
    uint32_t character_id, game::combat::ForceAtomType type,
    std::span<const uint32_t> targets, int32_t skill_id,
    std::span<const game::combat::ForceAtomInfo> atoms);

// LP 411 type 17: a CForceAtom_NonTargetAttack out to its arrive point and back
[[nodiscard]] OutPacket CreateNonTargetForceAtom(
    uint32_t character_id, int32_t skill_id,
    const game::combat::ForceAtomInfo& atom, int32_t arrive_direction,
    int32_t arrive_distance);

// LP 411 by a mob of a one target type with no tail, such as type 4
[[nodiscard]] OutPacket CreateMobForceAtomToMob(
    uint32_t character_id, uint32_t mob_id, game::combat::ForceAtomType type,
    uint32_t target_mob_id, int32_t skill_id,
    const game::combat::ForceAtomInfo& atom);

// LP 411 by a user of type 15: the local owner's atom starts in the rect
[[nodiscard]] OutPacket CreateRectForceAtom(
    uint32_t character_id, game::combat::ForceAtomType type,
    uint32_t target_mob_id, int32_t skill_id,
    const game::combat::ForceAtomInfo& atom,
    const game::combat::ForceAtomRect& rect);

// LP 411 by a mob of type 16: the u32 x, y tail starts it once the mob is gone
[[nodiscard]] OutPacket CreateMobForceAtomToPoint(
    uint32_t character_id, uint32_t mob_id, game::combat::ForceAtomType type,
    uint32_t target_mob_id, int32_t skill_id,
    const game::combat::ForceAtomInfo& atom, int32_t x, int32_t y);

[[nodiscard]] OutPacket BlowWeather(int32_t item_id, std::string_view text);
[[nodiscard]] OutPacket SmartMobNotice(uint32_t type, uint32_t kind,
                                       uint32_t index, std::string_view text);
[[nodiscard]] OutPacket MobChaseEffectSet(uint32_t character_id, bool show,
                                          uint32_t mob_id);

struct TaggedObjectVisible {
  std::string_view tag;
  bool visible = false;
};
// CMapLoadable::OnSetMapTagedObjectVisible 0xA519E0: u8 n, n x (str, u8)
[[nodiscard]] OutPacket SetMapTagedObjectVisible(
    std::span<const TaggedObjectVisible> objects);
// CMapLoadable::OnSetMapTaggedObjectSmoothVisible 0xA51A90: a 2 s fade
[[nodiscard]] OutPacket SetMapTaggedObjectSmoothVisible(
    std::span<const TaggedObjectVisible> objects);

struct FootholdOnOff {
  int32_t foothold_id = 0;
  bool off = false;
};
// CField::OnFootHoldOnOff 0x78E840: u32 n, n x (u32 foothold, u8 off)
[[nodiscard]] OutPacket FootHoldOnOff(std::span<const FootholdOnOff> footholds);

// CField_Witchtower::OnScoreUpdate 0x876D80: the first one makes the board
[[nodiscard]] OutPacket WitchtowerScore(uint8_t score);

}  // namespace lonems::net::packets::field

#endif  // LONEMS_NET_PACKETS_FIELD_FIELD_PACKET_H_
