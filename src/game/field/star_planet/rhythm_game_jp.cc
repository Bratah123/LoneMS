#include "game/field/star_planet/rhythm_game_jp.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <string_view>
#include <utility>

#include "game/character/character_records.h"
#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/pool/npc_pool.h"
#include "game/field/pool/user_pool.h"
#include "game/field/star_planet/star_planet_run.h"
#include "game/npc/npc.h"
#include "game/star_planet/star_planet.h"
#include "net/client_socket.h"
#include "net/packets/field/rhythm_game_jp_packet.h"
#include "user/look/user_look.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"

namespace lonems::game::field::star_planet {

namespace {

namespace star_step = net::packets::rhythm_game_jp;
using StarStepNote = star_step::RhythmGameJpNote;
using StarStepMode = star_step::RhythmGameJpParticipantMode;

constexpr std::string_view kStarStepEndTimer = "starStepEnd";
constexpr std::string_view kStarStepCloseTimer = "starStepClose";

// The Sound/BgmEvent2.img songs. Init 0x867F60 plays the first by full path
constexpr std::array<std::string_view, 2> kStarStepSongs{
    "Sound/BgmEvent2.img/rhythmBgm1", "Sound/BgmEvent2.img/rhythmBgm2"};
// Map 814041000 life: PLAYER SLOT 1-5 are NPCs 9136005-9136009
constexpr int32_t kStarStepFirstSlotNpc = 9136005;
// CNpcPool::GetNpc 0x866E20 finds no NPC, so the slot keeps its old look
constexpr uint32_t kStarStepNoSlotNpc = 0;
// Option 0 of every game is owned by everyone
constexpr int32_t kStarStepDefaultNoteSkin = 0;
// Ranks a member who left below every member still playing
constexpr int64_t kStarStepGoneScore = -1;
// CUIRhythmGameJp::StartGame 0x131DE10 sends CP 812 with sequence 0
constexpr uint32_t kStarStepFirstSequenceId = 0;

// Server-chosen Star Step rules
constexpr std::chrono::seconds kStarStepPlayTime{90};
constexpr std::chrono::milliseconds kStarStepResultDisplay{3000};
constexpr std::chrono::seconds kStarStepInstanceMargin{30};
constexpr size_t kStarStepFirstNotes = 3;
constexpr int32_t kStarStepStepsPerExtraNote = 2;
constexpr int32_t kStarStepFirstLimitMs = 5000;
constexpr int32_t kStarStepLimitStepMs = 150;
constexpr int32_t kStarStepMinLimitMs = 2500;
// Space joins the four arrows from this step on
constexpr int32_t kStarStepSpaceFromStep = 5;
constexpr std::chrono::milliseconds kStarStepLatencyGrace{1000};
// A clear faster than this per note is not typed by a person
constexpr std::chrono::milliseconds kStarStepMinNoteInterval{80};
// Below the client's own 500 ms so arrival jitter never mutes a player
constexpr std::chrono::milliseconds kStarStepEmotionInterval{300};
// StepUI/stepInput frame delays. CP 812 waits for the outcome animation
constexpr std::chrono::milliseconds kStarStepClearAnimation{640};
constexpr std::chrono::milliseconds kStarStepFailAnimation{1950};
constexpr std::chrono::milliseconds kStarStepTimeoutAnimation{2250};
constexpr std::chrono::milliseconds kStarStepAnimationTolerance{50};

std::unique_ptr<StarPlanetRun> MakeRhythmGameJpRun(StarPlanetRunStart start) {
  return std::make_unique<RhythmGameJpRun>(std::move(start));
}

[[maybe_unused]] const bool kRhythmGameJpRegistered = RegisterStarPlanetRun(
    constants::StarPlanetMiniGame::kStarStep, &MakeRhythmGameJpRun);

size_t StarStepNoteCount(const int32_t step) {
  return std::min(kStarStepMaxNotes,
                  kStarStepFirstNotes +
                      static_cast<size_t>(step / kStarStepStepsPerExtraNote));
}

int32_t StarStepLimitMs(const int32_t step) {
  return std::max(kStarStepMinLimitMs,
                  kStarStepFirstLimitMs - (step * kStarStepLimitStepMs));
}

std::chrono::milliseconds StarStepOutcomeAnimation(const bool clear,
                                                   const bool timeout) {
  if (clear) {
    return kStarStepClearAnimation;
  }
  return timeout ? kStarStepTimeoutAnimation : kStarStepFailAnimation;
}

int32_t StarStepNoteSkin(const user::User& user) {
  const character::StarPlanetGameRecord* record =
      game::star_planet::FindStarPlanetGame(
          user.character_data().records(),
          constants::StarPlanetMiniGame::kStarStep);
  if (record == nullptr ||
      record->option_selected >= star_step::kRhythmGameJpNoteSkins ||
      ((record->option_owned >> record->option_selected) & 1U) == 0) {
    return kStarStepDefaultNoteSkin;
  }
  return record->option_selected;
}

int32_t StarStepBestStep(const user::User& user) {
  const character::StarPlanetGameRecord* record =
      game::star_planet::FindStarPlanetGame(
          user.character_data().records(),
          constants::StarPlanetMiniGame::kStarStep);
  return record != nullptr ? util::ClampToInt32(record->high_score) : 0;
}

}  // namespace

RhythmGameJpRun::RhythmGameJpRun(StarPlanetRunStart start)
    : StarPlanetRun(std::move(start)),
      rng_((uint64_t{std::random_device{}()} << 32U) | std::random_device{}()),
      song_(kStarStepSongs[static_cast<size_t>(
          rng_.NextInt(0, static_cast<int32_t>(kStarStepSongs.size()) - 1))]) {
  const std::span<const StarPlanetRunMember> seated = members();
  for (size_t slot = 0; slot < seated.size() && slot < seats_.size(); ++slot) {
    seats_[slot].character_id = seated[slot].character_id;
  }
}

void RhythmGameJpRun::OnSequenceRequest(FieldInstance&, user::User& user,
                                        const uint32_t sequence_id) {
  Seat* seat = PlayingSeat(user.character_id());
  if (phase_ != Phase::kPlaying || ended() || seat == nullptr ||
      seat->turn != SeatTurn::kAwaitRequest || seat->turn_id != sequence_id) {
    return;
  }
  const FieldClock::time_point now = FieldClock::now();
  if (sequence_id != kStarStepFirstSequenceId &&
      now - seat->outcome_sent <
          StarStepOutcomeAnimation(
              seat->last_outcome == SequenceOutcome::kClear,
              seat->last_outcome == SequenceOutcome::kTimeout) -
              kStarStepAnimationTolerance) {
    return;
  }
  const size_t count = StarStepNoteCount(seat->step);
  const StarStepNote last_note = seat->step >= kStarStepSpaceFromStep
                                     ? StarStepNote::kSpace
                                     : StarStepNote::kRight;
  for (size_t index = 0; index < count; ++index) {
    seat->notes[index] = static_cast<StarStepNote>(rng_.NextInt(
        std::to_underlying(StarStepNote::kUp), std::to_underlying(last_note)));
  }
  seat->note_count = static_cast<uint8_t>(count);
  seat->limit_ms = StarStepLimitMs(seat->step);
  seat->turn = SeatTurn::kSequenceOpen;
  seat->turn_id = ++seat->last_sequence;
  seat->sequence_sent = now;
  user.socket().SendPacket(star_step::RhythmGameJpNoteSequence(
      seat->turn_id, seat->limit_ms, std::span(seat->notes).first(count)));
}

void RhythmGameJpRun::OnNoteInput(FieldInstance& instance, user::User& user,
                                  const RhythmGameJpNoteInput& input) {
  Seat* seat = PlayingSeat(user.character_id());
  if (phase_ != Phase::kPlaying || ended() || seat == nullptr ||
      seat->turn != SeatTurn::kSequenceOpen ||
      seat->turn_id != input.sequence_id) {
    return;
  }
  const FieldClock::time_point now = FieldClock::now();
  const SequenceOutcome outcome = Judge(*seat, input, now);
  const bool clear = outcome == SequenceOutcome::kClear;
  const bool timeout = outcome == SequenceOutcome::kTimeout;
  if (clear) {
    ++seat->step;
    SetScore(seat->character_id, seat->step);
  }
  seat->turn = SeatTurn::kAwaitRequest;
  seat->outcome_sent = now;
  seat->last_outcome = outcome;
  user.socket().SendPacket(star_step::RhythmGameJpNoteOutcome(
      input.sequence_id, seat->step, clear, timeout));
  if (clear) {
    SendParticipant(instance, user, *seat, StarStepMode::kStep, nullptr);
  }
}

bool RhythmGameJpRun::OnEmotion(FieldInstance& instance, const user::User& user,
                                const int32_t emotion) {
  Seat* seat = PlayingSeat(user.character_id());
  Field* arena = Arena(instance);
  if (ended() || seat == nullptr || !seat->joined || arena == nullptr ||
      emotion < 0 || emotion > star_step::kRhythmGameJpMaxEmotion) {
    return false;
  }
  const FieldClock::time_point now = FieldClock::now();
  const net::OutPacket packet =
      star_step::RhythmGameJpEmotion(user.character_id(), emotion);
  if (seat->last_emotion &&
      now - *seat->last_emotion < kStarStepEmotionInterval) {
    user.socket().SendPacket(packet);
    return true;
  }
  seat->last_emotion = now;
  arena->user_pool().Broadcast(packet);
  return true;
}

void RhythmGameJpRun::OnRunStart(FieldInstance& instance) {
  instance.SetTimeLimit(
      std::chrono::seconds(data().enter_grace_seconds) + kStarStepPlayTime +
          std::chrono::ceil<std::chrono::seconds>(kStarStepResultDisplay) +
          kStarStepInstanceMargin,
      FieldClock::now());
}

void RhythmGameJpRun::OnMemberEnter(FieldInstance& instance, user::User& user) {
  Seat* seat = FindSeat(user.character_id());
  if (seat == nullptr || seat->joined) {
    return;
  }
  for (const Seat& other : seats_) {
    if (!other.joined) {
      continue;
    }
    if (const user::User* inside = instance.FindUser(other.character_id)) {
      const net::packets::rhythm_game_jp::RhythmGameJpParticipant participant =
          MakeParticipant(instance, *inside, other);
      user.socket().SendPacket(star_step::RhythmGameJpParticipantInfo(
          StarStepMode::kJoin, participant,
          inside->character_data().MakeAvatarLook(
              inside->look().dress_changed())));
    }
  }
  seat->joined = true;
  SendParticipant(instance, user, *seat, StarStepMode::kJoin, nullptr);
}

void RhythmGameJpRun::OnAllEntered(FieldInstance& instance) {
  Field* arena = Arena(instance);
  const int32_t minimum = MinimumPlayers();
  if (arena == nullptr || (std::cmp_less(present_count(), minimum) &&
                           std::cmp_greater_equal(members().size(), minimum))) {
    util::LogInfo("[StarPlanet] Star Step instance {}: {} of {} entered",
                  instance.id(), present_count(), members().size());
    AbortGame(instance);
    return;
  }
  for (Seat& seat : seats_) {
    user::User* user =
        seat.joined ? instance.FindUser(seat.character_id) : nullptr;
    if (user == nullptr) {
      continue;
    }
    user->socket().SendPacket(
        star_step::RhythmGameJpMusicInit(song_, StarStepNoteSkin(*user)));
    seat.turn = SeatTurn::kAwaitRequest;
    seat.turn_id = kStarStepFirstSequenceId;
  }
  const FieldClock::time_point now = FieldClock::now();
  arena->SetClock(static_cast<int32_t>(kStarStepPlayTime.count()), now);
  arena->user_pool().Broadcast(star_step::RhythmGameJpStartCountDown());
  phase_ = Phase::kPlaying;
  instance.SetTimer(kStarStepEndTimer, kStarStepPlayTime, now);
  util::LogInfo("[StarPlanet] Star Step instance {}: {} players, {}",
                instance.id(), present_count(), song_);
}

void RhythmGameJpRun::OnMemberGone(FieldInstance& instance,
                                   const uint32_t character_id) {
  SetScore(character_id, kStarStepGoneScore);
  Seat* seat = FindSeat(character_id);
  if (seat == nullptr) {
    return;
  }
  seat->turn = SeatTurn::kIdle;
  if (seat->joined) {
    if (const user::User* user = instance.FindUser(character_id)) {
      SendParticipant(instance, *user, *seat, StarStepMode::kLeave, user);
    } else {
      util::LogWarn(
          "[StarPlanet] Star Step instance {}: {} left unseen, its "
          "slot stays open",
          instance.id(), character_id);
    }
    seat->joined = false;
  }
  const int32_t minimum = MinimumPlayers();
  if (phase_ == Phase::kPlaying && !ended() &&
      std::cmp_less(present_count(), minimum) &&
      std::cmp_greater_equal(members().size(), minimum)) {
    Finish(instance);
  }
}

void RhythmGameJpRun::OnGameTimer(FieldInstance& instance,
                                  const std::string_view name) {
  if (name == kStarStepEndTimer && phase_ == Phase::kPlaying) {
    Finish(instance);
  } else if (name == kStarStepCloseTimer && phase_ == Phase::kResult) {
    if (counted_) {
      EndGame(instance);
    } else {
      AbortGame(instance);
    }
  }
}

void RhythmGameJpRun::OnTimeLimit(FieldInstance& instance) {
  if (phase_ == Phase::kEntering) {
    AbortGame(instance);
    return;
  }
  Finish(instance);
  if (counted_) {
    EndGame(instance);
  } else {
    AbortGame(instance);
  }
}

RhythmGameJpRun::Seat* RhythmGameJpRun::FindSeat(const uint32_t character_id) {
  for (Seat& seat : seats_) {
    if (seat.character_id == character_id) {
      return &seat;
    }
  }
  return nullptr;
}

RhythmGameJpRun::Seat* RhythmGameJpRun::PlayingSeat(
    const uint32_t character_id) {
  const StarPlanetRunMember* member = FindMember(character_id);
  if (member == nullptr || !member->entered || member->gone) {
    return nullptr;
  }
  return FindSeat(character_id);
}

Field* RhythmGameJpRun::Arena(const FieldInstance& instance) const {
  return instance.FindField(constants::StarPlanetMapsOf(game()).arena);
}

star_step::RhythmGameJpParticipant RhythmGameJpRun::MakeParticipant(
    const FieldInstance& instance, const user::User& user,
    const Seat& seat) const {
  const auto slot = static_cast<int32_t>(&seat - seats_.data());
  uint32_t npc_object_id = kStarStepNoSlotNpc;
  if (const Field* arena = Arena(instance)) {
    if (const npc::Npc* npc =
            arena->npc_pool().FindByTemplate(kStarStepFirstSlotNpc + slot)) {
      npc_object_id = npc->object_id();
    }
  }
  if (npc_object_id == kStarStepNoSlotNpc) {
    util::LogWarn("[StarPlanet] Star Step instance {}: no slot NPC {}",
                  instance.id(), kStarStepFirstSlotNpc + slot);
  }
  return {.character_id = user.character_id(),
          .name = user.character_data().character_stat().character_name,
          .slot = slot,
          .slot_npc_object_id = npc_object_id,
          .step = seat.step,
          .best_step = StarStepBestStep(user)};
}

void RhythmGameJpRun::SendParticipant(FieldInstance& instance,
                                      const user::User& user, const Seat& seat,
                                      const StarStepMode mode,
                                      const user::User* except) const {
  const Field* arena = Arena(instance);
  if (arena == nullptr) {
    return;
  }
  arena->user_pool().Broadcast(
      star_step::RhythmGameJpParticipantInfo(
          mode, MakeParticipant(instance, user, seat),
          user.character_data().MakeAvatarLook(user.look().dress_changed())),
      except);
}

int32_t RhythmGameJpRun::MinimumPlayers() const {
  if (rule() == nullptr) {
    return 1;
  }
  return matching_type() == user::StarPlanetMatchingType::kPartyPlay
             ? rule()->party_min_users
             : rule()->min_users;
}

RhythmGameJpRun::SequenceOutcome RhythmGameJpRun::Judge(
    const Seat& seat, const RhythmGameJpNoteInput& input,
    const FieldClock::time_point now) {
  const FieldClock::duration elapsed = now - seat.sequence_sent;
  const bool late = elapsed > std::chrono::milliseconds(seat.limit_ms) +
                                  kStarStepLatencyGrace;
  if (!input.success || input.timeout) {
    return input.timeout || late ? SequenceOutcome::kTimeout
                                 : SequenceOutcome::kFail;
  }
  const bool keys_match =
      input.count == seat.note_count &&
      std::ranges::equal(
          std::span(input.keys).first(input.count),
          std::span(seat.notes).first(seat.note_count), {}, {},
          [](const StarStepNote note) { return std::to_underlying(note); });
  if (!keys_match) {
    util::LogWarn(
        "[StarPlanet] Star Step: {} claimed sequence {} with keys "
        "that do not match",
        seat.character_id, input.sequence_id);
    return SequenceOutcome::kFail;
  }
  if (late) {
    return SequenceOutcome::kTimeout;
  }
  if (elapsed < kStarStepMinNoteInterval * seat.note_count) {
    util::LogWarn(
        "[StarPlanet] Star Step: {} cleared sequence {} in {} ms",
        seat.character_id, input.sequence_id,
        std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());
    return SequenceOutcome::kFail;
  }
  return SequenceOutcome::kClear;
}

void RhythmGameJpRun::Finish(FieldInstance& instance) {
  if (phase_ == Phase::kResult || ended()) {
    return;
  }
  phase_ = Phase::kResult;
  instance.CancelTimer(kStarStepEndTimer);
  for (Seat& seat : seats_) {
    seat.turn = SeatTurn::kIdle;
  }
  if (Field* arena = Arena(instance)) {
    arena->user_pool().Broadcast(star_step::RhythmGameJpResult());
  }
  PlaceByScore();
  counted_ =
      std::ranges::any_of(members(), [](const StarPlanetRunMember& member) {
        return member.entered && !member.gone && member.score >= 1;
      });
  if (!counted_) {
    util::LogInfo("[StarPlanet] Star Step instance {}: nobody cleared a step",
                  instance.id());
  }
  for (const StarPlanetRunMember& member : members()) {
    util::LogInfo("[StarPlanet] Star Step instance {}: {} step {} place {}{}",
                  instance.id(), member.character_id, member.score,
                  member.placement, member.gone ? " (left)" : "");
  }
  if (counted_) {
    SettleResults(instance);
  }
  instance.SetTimer(kStarStepCloseTimer, kStarStepResultDisplay,
                    FieldClock::now());
}

RhythmGameJpRun* RhythmGameJpRunOf(const user::User& user) {
  StarPlanetRun* run = StarPlanetRunOf(user);
  if (run == nullptr ||
      run->game() != constants::StarPlanetMiniGame::kStarStep) {
    return nullptr;
  }
  return dynamic_cast<RhythmGameJpRun*>(run);
}

}  // namespace lonems::game::field::star_planet
