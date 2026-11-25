#include "game/field/star_planet/typing_game.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "game/constants/star_planet/star_planet_constants.h"
#include "game/field/field.h"
#include "game/field/field_instance.h"
#include "game/field/pool/mob_pool.h"
#include "game/field/star_planet/star_planet_run.h"
#include "game/mob/mob.h"
#include "net/client_socket.h"
#include "net/packets/field/typing_game_packet.h"
#include "user/user.h"
#include "util/log.h"
#include "util/numeric.h"
#include "wz/field_info.h"

namespace lonems::game::field::star_planet {

namespace {

namespace typing_net = net::packets::typing_game;
using constants::StarPlanetMiniGame;

constexpr std::string_view kTypingTickTimer = "typingTick";
constexpr std::chrono::milliseconds kTypingTick{200};
constexpr std::chrono::milliseconds kTypingStartDelay{3000};

// CField_TypingGame::Init 0x86EE30 fills the hp gauge to 100.0
constexpr int32_t kTypingMaxHp = 100;
// ActionBar.img/24 F2 tooltip "Recovers 50 HP"
constexpr int32_t kTypingRecoverHp = 50;
// CField_TypingGame::OnUserSkillAttackResult 0x875290 blinds every word at 0
constexpr int32_t kTypingBlindEveryWord = 0;
constexpr int32_t kTypingSoloTargetIndex = 0;

// Server-chosen rules of both typing games
constexpr int32_t kTypingGameLevel = 1;
constexpr int32_t kTypingScorePerLetter = 5;
constexpr int32_t kTypingSpecialScoreFactor = 2;
constexpr int32_t kTypingPotionHeal = 10;
constexpr int32_t kTypingBlindSeconds = 5;
constexpr int32_t kTypingMultiHitWordHp = 4;
constexpr int32_t kTypingSpecialPercent = 10;
constexpr int32_t kTypingPotionPercent = 10;
constexpr int32_t kTypingMultiHitPercent = 10;
constexpr int32_t kTypingMaxChecksPerSecond = 5;
constexpr int32_t kTypingWavesPerTier = 3;
constexpr size_t kTypingWordPickTries = 8;
// A word may report its arrival only this long after its spawn
constexpr std::chrono::seconds kTypingWordMinTravel{2};
// A word whose arrival never comes arrives anyway after this long
constexpr std::chrono::seconds kTypingWordMaxTravel{40};
// How far east of west00 the server's copy of the mob may still be
constexpr int32_t kTypingPassSlack = 40;

// Server-chosen Attack! rules
constexpr int32_t kAttackTypingWaves = 10;
constexpr int32_t kAttackTypingFirstWaveWords = 5;
constexpr int32_t kAttackTypingWordsPerWave = 1;
constexpr std::chrono::milliseconds kAttackTypingWaveBreak{3000};
constexpr int32_t kAttackTypingFirstSpawnMs = 2000;
constexpr int32_t kAttackTypingSpawnStepMs = 120;
constexpr int32_t kAttackTypingMinSpawnMs = 700;
constexpr std::chrono::minutes kAttackTypingTimeLimit{15};
// Damage when a word gets through, by TypingWordKind
constexpr std::array<int32_t, 4> kAttackTypingPassDamage{10, 20, 20, 30};

// Mayhem! rules: the time limit and the pass damage are the design's
constexpr std::chrono::seconds kMayhemTypingSeconds{540};
constexpr std::chrono::seconds kMayhemTypingLimitGrace{30};
constexpr std::chrono::seconds kMayhemTypingWaveTime{60};
constexpr int32_t kMayhemTypingWaves = 9;
constexpr int32_t kMayhemTypingFirstSpawnMs = 1600;
constexpr int32_t kMayhemTypingSpawnStepMs = 100;
constexpr int32_t kMayhemTypingMinSpawnMs = 700;
constexpr int32_t kMayhemStolenWordDamage = 10;
constexpr std::array<int32_t, 4> kMayhemTypingPassDamage{1, 3, 5, 10};

// Mob.wz fixedMoveDir 1: CVecCtrlMob::WorkUpdateActive walks them left
constexpr std::array<std::array<int32_t, 4>, 3> kTypingNormalMobs{{
    {9303110, 9303111, 9303112, 9303114},
    {9303116, 9303117, 9303118, 9303120},
    {9303121, 9303122, 9303123, 9303125},
}};
constexpr std::array<int32_t, 3> kTypingMultiHitMobs{9303113, 9303119, 9303124};
constexpr int32_t kTypingSpecialMob = 9303127;
constexpr int32_t kTypingPotionMob = 9303128;

constexpr std::array<std::string_view, kTypingLaneCount> kTypingLanePortals{
    "east00", "east01", "east02"};
constexpr std::string_view kTypingPassPortal = "west00";
constexpr std::string_view kTypingSoloSeat = "sp";
constexpr std::array<std::string_view, kTypingMaxPlayers> kTypingTeamSeats{
    "sp00", "sp", "sp01"};

constexpr uint32_t SkillBit(const typing_net::TypingSkillType skill) {
  return 1U << static_cast<uint32_t>(std::to_underlying(skill));
}

typing_net::TypingWordType WordTypeOf(const TypingWordKind kind) {
  switch (kind) {
    case TypingWordKind::kSpecial:
      return typing_net::TypingWordType::kIconType2;
    case TypingWordKind::kPotion:
      return typing_net::TypingWordType::kIconType8;
    case TypingWordKind::kNormal:
    case TypingWordKind::kMultiHit:
      break;
  }
  return typing_net::TypingWordType::kPlain;
}

std::unique_ptr<StarPlanetRun> MakeTypingGameRun(StarPlanetRunStart start) {
  return std::make_unique<TypingGameRun>(std::move(start));
}

[[maybe_unused]] const bool kMayhemTypingRegistered = RegisterStarPlanetRun(
    StarPlanetMiniGame::kMayhemTyping, &MakeTypingGameRun);
[[maybe_unused]] const bool kAttackTypingRegistered = RegisterStarPlanetRun(
    StarPlanetMiniGame::kAttackTyping, &MakeTypingGameRun);

}  // namespace

TypingGameRun::TypingGameRun(StarPlanetRunStart start)
    : StarPlanetRun(std::move(start)),
      rng_((uint64_t{std::random_device{}()} << 32U) | std::random_device{}()) {
}

bool TypingGameRun::team() const {
  return game() == StarPlanetMiniGame::kMayhemTyping;
}

Field* TypingGameRun::Arena(const FieldInstance& instance) const {
  return instance.FindField(constants::StarPlanetMapsOf(game()).arena);
}

TypingGameRun::Player* TypingGameRun::FindPlayer(const uint32_t character_id) {
  const auto players = std::span(players_).first(player_count_);
  const auto found =
      std::ranges::find(players, character_id, &Player::character_id);
  return found != players.end() ? &*found : nullptr;
}

TypingGameRun::Word* TypingGameRun::FindWord(const ObjectId mob_id) {
  const auto words = std::span(words_).first(word_count_);
  const auto found = std::ranges::find(words, mob_id, &Word::mob_id);
  return found != words.end() ? &*found : nullptr;
}

std::string_view TypingGameRun::TextOf(const Word& word) const {
  return data().typing_words[word.text_index];
}

size_t TypingGameRun::AliveCount() const {
  return static_cast<size_t>(std::ranges::count_if(
      std::span(players_).first(player_count_),
      [](const Player& player) { return player.present && !player.out; }));
}

void TypingGameRun::Broadcast(const FieldInstance& instance,
                              const net::OutPacket& packet) const {
  if (const Field* arena = Arena(instance)) {
    arena->user_pool().Broadcast(packet);
  }
}

void TypingGameRun::SendScore(const FieldInstance& instance,
                              const Player& player,
                              const ObjectId removed_mob) const {
  Broadcast(instance,
            typing_net::TypingGameScore(player.character_id, removed_mob,
                                        player.score, player.hp));
}

void TypingGameRun::OnCheckMsg(FieldInstance& instance, user::User& user,
                               const ObjectId mob_id,
                               const std::string_view text) {
  Player* player = FindPlayer(user.character_id());
  if (phase_ != Phase::kPlaying || player == nullptr || !player->present ||
      player->out) {
    return;
  }
  const FieldClock::time_point now = FieldClock::now();
  if (now - player->check_window >= std::chrono::seconds(1)) {
    player->check_window = now;
    player->checks_in_window = 0;
  }
  if (++player->checks_in_window > kTypingMaxChecksPerSecond || text.empty() ||
      text.size() > kTypingWordMaxLength) {
    return;
  }
  Word* word = FindWord(mob_id);
  Field* arena = Arena(instance);
  if (word == nullptr || arena == nullptr || TextOf(*word) != text) {
    return;
  }
  const mob::Mob* mob = arena->mob_pool().Find(mob_id);
  if (mob == nullptr) {
    ForgetWord(static_cast<size_t>(word - words_.data()));
    return;
  }
  const int32_t points =
      static_cast<int32_t>(text.size()) * kTypingScorePerLetter *
      (word->kind == TypingWordKind::kSpecial ? kTypingSpecialScoreFactor : 1);
  player->score = util::ClampToInt32(int64_t{player->score} + points);
  Broadcast(instance, typing_net::TypingGamePointEffect(mob_id, mob->x(),
                                                        mob->y(), points));
  if (word->kind == TypingWordKind::kPotion) {
    player->hp = std::min(kTypingMaxHp, player->hp + kTypingPotionHeal);
  }
  if (word->hp > 1) {
    size_t next_text = 0;
    if (PickText(next_text)) {
      --word->hp;
      word->text_index = next_text;
      Broadcast(instance, typing_net::TypingGameResetWord(mob_id, word->hp,
                                                          TextOf(*word)));
      SendScore(instance, *player, typing_net::kTypingScoreNoWord);
      return;
    }
  }
  const int32_t owner = word->target_index;
  RemoveWord(*arena, mob_id, mob::MobLeaveType::kDie, now);
  SendScore(instance, *player, mob_id);
  if (!team() || owner == player->target_index) {
    return;
  }
  const auto players = std::span(players_).first(player_count_);
  const auto victim = std::ranges::find(players, owner, &Player::target_index);
  if (victim != players.end()) {
    Damage(instance, *victim, kMayhemStolenWordDamage, now);
    CheckEnd(instance, now);
  }
}

void TypingGameRun::OnWordMobAttack(FieldInstance& instance, user::User& user,
                                    const ObjectId mob_id) {
  const Player* player = FindPlayer(user.character_id());
  const Word* word = FindWord(mob_id);
  const Field* arena = Arena(instance);
  if (phase_ != Phase::kPlaying || player == nullptr || !player->present ||
      word == nullptr || arena == nullptr) {
    return;
  }
  const FieldClock::time_point now = FieldClock::now();
  if (now - word->spawned < kTypingWordMinTravel) {
    return;
  }
  if (const mob::Mob* mob = arena->mob_pool().Find(mob_id);
      mob != nullptr && mob->x() > pass_x_ + kTypingPassSlack) {
    return;
  }
  PassWord(instance, mob_id, now);
}

void TypingGameRun::OnSkillAttack(FieldInstance& instance, user::User& user,
                                  const typing_net::TypingSkillType skill) {
  Player* player = FindPlayer(user.character_id());
  if (phase_ != Phase::kPlaying || player == nullptr || !player->present ||
      player->out) {
    return;
  }
  if (skill != typing_net::TypingSkillType::kBlind &&
      skill != typing_net::TypingSkillType::kRecoverHp &&
      skill != typing_net::TypingSkillType::kEliminateSameColor) {
    return;
  }
  if ((player->used_skills & SkillBit(skill)) != 0) {
    util::LogInfo("[StarPlanet] typing {}: skill {} already used",
                  user.character_id(), std::to_underlying(skill));
    return;
  }
  player->used_skills |= SkillBit(skill);
  const FieldClock::time_point now = FieldClock::now();
  switch (skill) {
    case typing_net::TypingSkillType::kEliminateSameColor:
      RemoveWordsOf(instance, player->target_index, true, now);
      break;
    case typing_net::TypingSkillType::kRecoverHp:
      player->hp = std::min(kTypingMaxHp, player->hp + kTypingRecoverHp);
      SendScore(instance, *player, typing_net::kTypingScoreNoWord);
      break;
    case typing_net::TypingSkillType::kBlind:
      Broadcast(instance, typing_net::TypingGameUserSkillAttack(
                              player->character_id, skill, kTypingBlindSeconds,
                              kTypingBlindEveryWord));
      break;
    default:
      break;
  }
}

void TypingGameRun::OnFieldOut(FieldInstance& instance, user::User& user) {
  if (ended() || FindMember(user.character_id()) == nullptr) {
    return;
  }
  util::LogInfo("[StarPlanet] typing {}: left the game", user.character_id());
  instance.ExitUser(user, FieldClock::now());
}

void TypingGameRun::OnMobDie(FieldInstance&, const InstanceMobDied& mob) {
  if (const Word* word = FindWord(mob.mob_id)) {
    ForgetWord(static_cast<size_t>(word - words_.data()));
  }
}

void TypingGameRun::OnRunStart(FieldInstance& instance) {
  const std::span<const StarPlanetRunMember> members = this->members();
  player_count_ = std::min(members.size(), players_.size());
  for (size_t seat = 0; seat < player_count_; ++seat) {
    Player& player = players_[seat];
    player.character_id = members[seat].character_id;
    player.target_index =
        team() ? static_cast<int32_t>(seat) + 1 : kTypingSoloTargetIndex;
    player.hp = kTypingMaxHp;
  }
  if (team()) {
    instance.SetTimeLimit(
        std::chrono::duration_cast<std::chrono::seconds>(
            kTypingStartDelay + kMayhemTypingSeconds + kMayhemTypingLimitGrace),
        FieldClock::now());
  } else {
    instance.SetTimeLimit(kAttackTypingTimeLimit, FieldClock::now());
  }
}

void TypingGameRun::OnMemberEnter(FieldInstance&, user::User& user) {
  Player* player = FindPlayer(user.character_id());
  if (player == nullptr) {
    return;
  }
  player->present = true;
  const auto seat = static_cast<size_t>(player - players_.data());
  user.socket().SendPacket(typing_net::TypingGameStart(
      kTypingGameLevel, team() ? kMayhemTypingWaves : kAttackTypingWaves));
  user.socket().SendPacket(
      typing_net::TypingGameEnter(team() ? typing_net::TypingGameMode::kTeam
                                         : typing_net::TypingGameMode::kSolo));
  user.socket().SendPacket(typing_net::TypingGameMoveToPortal(
      team() ? kTypingTeamSeats[seat] : kTypingSoloSeat));
}

void TypingGameRun::OnAllEntered(FieldInstance& instance) {
  const Field* arena = Arena(instance);
  if (arena == nullptr || !LoadLanes(*arena) || data().typing_words.empty()) {
    util::LogWarn(
        "[StarPlanet] typing instance {}: no arena portals or no words",
        instance.id());
    AbortGame(instance);
    return;
  }
  if (team() && AliveCount() < 2) {
    util::LogInfo("[StarPlanet] typing instance {}: too few players entered",
                  instance.id());
    AbortGame(instance);
    return;
  }
  const FieldClock::time_point now = FieldClock::now();
  phase_ = Phase::kStarting;
  phase_end_ = now + kTypingStartDelay;
  ArmTick(instance, now);
}

void TypingGameRun::OnMemberGone(FieldInstance& instance,
                                 const uint32_t character_id) {
  Player* player = FindPlayer(character_id);
  if (player == nullptr || !player->present) {
    return;
  }
  player->present = false;
  if (phase_ != Phase::kStarting && phase_ != Phase::kPlaying) {
    return;
  }
  const FieldClock::time_point now = FieldClock::now();
  if (team()) {
    RemoveWordsOf(instance, player->target_index, false, now);
  }
  CheckEnd(instance, now);
}

void TypingGameRun::OnGameTimer(FieldInstance& instance,
                                const std::string_view name) {
  if (name == kTypingTickTimer) {
    Tick(instance, FieldClock::now());
  }
}

void TypingGameRun::OnTimeLimit(FieldInstance& instance) {
  if (phase_ == Phase::kStarting || phase_ == Phase::kPlaying) {
    Place();
  }
  phase_ = Phase::kDone;
  StarPlanetRun::OnTimeLimit(instance);
}

bool TypingGameRun::LoadLanes(const Field& arena) {
  const wz::FieldTemplate& field_template = arena.field_template();
  for (size_t lane = 0; lane < kTypingLaneCount; ++lane) {
    const wz::Portal* portal =
        field_template.GetPortalByName(kTypingLanePortals[lane]);
    if (portal == nullptr) {
      return false;
    }
    lanes_[lane] = {.x = portal->x, .y = portal->y};
  }
  const wz::Portal* pass = field_template.GetPortalByName(kTypingPassPortal);
  if (pass == nullptr) {
    return false;
  }
  pass_x_ = pass->x;
  return true;
}

void TypingGameRun::Tick(FieldInstance& instance,
                         const FieldClock::time_point now) {
  if (ended()) {
    return;
  }
  if (phase_ == Phase::kStarting && now >= phase_end_) {
    phase_ = Phase::kPlaying;
    play_end_ = now + kMayhemTypingSeconds;
    for (const Player& player : std::span(players_).first(player_count_)) {
      if (team() && player.present) {
        SendScore(instance, player, typing_net::kTypingScoreNoWord);
      }
    }
    StartWave(instance, now);
    CheckEnd(instance, now);
  }
  if (phase_ == Phase::kPlaying) {
    Field* arena = Arena(instance);
    std::array<ObjectId, kTypingMaxLiveWords> overdue{};
    size_t overdue_count = 0;
    for (size_t index = word_count_; index-- > 0;) {
      const Word& word = words_[index];
      if (arena == nullptr || arena->mob_pool().Find(word.mob_id) == nullptr) {
        ForgetWord(index);
      } else if (now - word.spawned >= kTypingWordMaxTravel) {
        overdue[overdue_count++] = word.mob_id;
      }
    }
    for (size_t index = 0; index < overdue_count && phase_ == Phase::kPlaying;
         ++index) {
      PassWord(instance, overdue[index], now);
    }
    if (phase_ == Phase::kPlaying && team()) {
      if (now >= play_end_) {
        Finish(instance, true, now);
      } else if (now >= next_wave_ && wave_ < kMayhemTypingWaves) {
        StartWave(instance, now);
      }
    }
    if (phase_ == Phase::kPlaying && arena != nullptr &&
        (team() || words_to_spawn_ > 0) && now >= next_spawn_) {
      SpawnWord(instance, *arena, now);
      const int32_t first =
          team() ? kMayhemTypingFirstSpawnMs : kAttackTypingFirstSpawnMs;
      const int32_t step =
          team() ? kMayhemTypingSpawnStepMs : kAttackTypingSpawnStepMs;
      const int32_t floor =
          team() ? kMayhemTypingMinSpawnMs : kAttackTypingMinSpawnMs;
      next_spawn_ = now + std::chrono::milliseconds(
                              std::max(floor, first - ((wave_ - 1) * step)));
    }
    if (phase_ == Phase::kPlaying && !team() && words_to_spawn_ == 0 &&
        word_count_ == 0) {
      if (wave_ >= kAttackTypingWaves) {
        Finish(instance, true, now);
      } else if (next_wave_ == FieldClock::time_point{}) {
        next_wave_ = now + kAttackTypingWaveBreak;
      } else if (now >= next_wave_) {
        StartWave(instance, now);
      }
    }
  }
  ArmTick(instance, now);
}

void TypingGameRun::StartWave(FieldInstance& instance,
                              const FieldClock::time_point now) {
  ++wave_;
  next_spawn_ = now;
  if (team()) {
    next_wave_ = now + kMayhemTypingWaveTime;
  } else {
    words_to_spawn_ =
        kAttackTypingFirstWaveWords + ((wave_ - 1) * kAttackTypingWordsPerWave);
    next_wave_ = {};
  }
  for (const Player& player : std::span(players_).first(player_count_)) {
    if (!player.present) {
      continue;
    }
    if (user::User* user = instance.FindUser(player.character_id)) {
      user->socket().SendPacket(
          typing_net::TypingGameWaveInfo(wave_, false, player.score));
    }
  }
}

void TypingGameRun::SpawnWord(FieldInstance& instance, Field& arena,
                              const FieldClock::time_point now) {
  size_t text_index = 0;
  if (word_count_ >= words_.size() || !PickText(text_index)) {
    return;
  }
  int32_t target_index = kTypingSoloTargetIndex;
  if (team()) {
    std::array<int32_t, kTypingMaxPlayers> alive{};
    size_t alive_count = 0;
    for (const Player& player : std::span(players_).first(player_count_)) {
      if (player.present && !player.out) {
        alive[alive_count++] = player.target_index;
      }
    }
    if (alive_count == 0) {
      return;
    }
    target_index = alive[static_cast<size_t>(
        rng_.NextInt(0, static_cast<int32_t>(alive_count) - 1))];
  }
  const int32_t roll = rng_.NextInt(1, static_cast<int32_t>(util::kPercent));
  TypingWordKind kind = TypingWordKind::kNormal;
  if (roll <= kTypingSpecialPercent) {
    kind = TypingWordKind::kSpecial;
  } else if (roll <= kTypingSpecialPercent + kTypingPotionPercent) {
    kind = TypingWordKind::kPotion;
  } else if (roll <= kTypingSpecialPercent + kTypingPotionPercent +
                         kTypingMultiHitPercent) {
    kind = TypingWordKind::kMultiHit;
  }
  const auto tier = static_cast<size_t>(
      std::min<int32_t>(static_cast<int32_t>(kTypingNormalMobs.size()) - 1,
                        (wave_ - 1) / kTypingWavesPerTier));
  int32_t template_id = 0;
  switch (kind) {
    case TypingWordKind::kSpecial:
      template_id = kTypingSpecialMob;
      break;
    case TypingWordKind::kPotion:
      template_id = kTypingPotionMob;
      break;
    case TypingWordKind::kMultiHit:
      template_id = kTypingMultiHitMobs[tier];
      break;
    case TypingWordKind::kNormal:
      template_id = kTypingNormalMobs[tier][static_cast<size_t>(rng_.NextInt(
          0, static_cast<int32_t>(kTypingNormalMobs[tier].size()) - 1))];
      break;
  }
  const LanePoint& lane = lanes_[static_cast<size_t>(
      rng_.NextInt(0, static_cast<int32_t>(lanes_.size()) - 1))];
  const std::optional<ObjectId> mob_id =
      arena.SpawnMob(template_id, lane.x, lane.y, mob::MobAppearType::kNormal);
  if (!mob_id) {
    util::LogWarn("[StarPlanet] typing instance {}: mob {} did not spawn",
                  instance.id(), template_id);
    return;
  }
  const int32_t word_hp =
      kind == TypingWordKind::kMultiHit ? kTypingMultiHitWordHp : 1;
  words_[word_count_++] = {.mob_id = *mob_id,
                           .kind = kind,
                           .hp = word_hp,
                           .target_index = target_index,
                           .text_index = text_index,
                           .spawned = now};
  if (!team()) {
    --words_to_spawn_;
  }
  Broadcast(instance, typing_net::TypingGameSummon(
                          {.mob_id = *mob_id,
                           .word_type = WordTypeOf(kind),
                           .word_hp = word_hp,
                           .text = data().typing_words[text_index],
                           .target_index = target_index}));
}

bool TypingGameRun::PickText(size_t& text_index) {
  const std::vector<std::string>& texts = data().typing_words;
  if (texts.empty()) {
    return false;
  }
  for (size_t attempt = 0; attempt < kTypingWordPickTries; ++attempt) {
    const auto candidate = static_cast<size_t>(rng_.NextInt(
        0, util::ClampToInt32(static_cast<int64_t>(texts.size())) - 1));
    const std::string_view text = texts[candidate];
    if (text.empty() || text.size() > kTypingWordMaxLength) {
      continue;
    }
    const bool live = std::ranges::any_of(
        std::span(words_).first(word_count_),
        [this, text](const Word& word) { return TextOf(word) == text; });
    if (!live) {
      text_index = candidate;
      return true;
    }
  }
  return false;
}

void TypingGameRun::ForgetWord(const size_t index) {
  if (index >= word_count_) {
    return;
  }
  words_[index] = words_[word_count_ - 1];
  --word_count_;
}

void TypingGameRun::RemoveWord(Field& arena, const ObjectId mob_id,
                               const mob::MobLeaveType leave,
                               const FieldClock::time_point now) {
  if (const Word* word = FindWord(mob_id)) {
    ForgetWord(static_cast<size_t>(word - words_.data()));
  }
  static_cast<void>(arena.RemoveMob(mob_id, leave, now));
}

void TypingGameRun::RemoveWordsOf(FieldInstance& instance,
                                  const int32_t target_index, const bool bomb,
                                  const FieldClock::time_point now) {
  Field* arena = Arena(instance);
  if (arena == nullptr) {
    return;
  }
  std::array<ObjectId, kTypingMaxLiveWords> doomed{};
  size_t doomed_count = 0;
  for (const Word& word : std::span(words_).first(word_count_)) {
    if (word.target_index == target_index) {
      doomed[doomed_count++] = word.mob_id;
    }
  }
  for (const ObjectId mob_id : std::span(doomed).first(doomed_count)) {
    if (bomb) {
      Broadcast(instance, typing_net::TypingGameEffect(
                              typing_net::TypingEffectType::kBomb, mob_id));
    }
    RemoveWord(*arena, mob_id,
               bomb ? mob::MobLeaveType::kDie : mob::MobLeaveType::kRemove,
               now);
  }
}

void TypingGameRun::PassWord(FieldInstance& instance, const ObjectId mob_id,
                             const FieldClock::time_point now) {
  const Word* word = FindWord(mob_id);
  Field* arena = Arena(instance);
  if (word == nullptr || arena == nullptr) {
    return;
  }
  const auto kind = static_cast<size_t>(std::to_underlying(word->kind));
  RemoveWord(*arena, mob_id, mob::MobLeaveType::kRemove, now);
  const int32_t damage =
      team() ? kMayhemTypingPassDamage[kind] : kAttackTypingPassDamage[kind];
  for (Player& player : std::span(players_).first(player_count_)) {
    Damage(instance, player, damage, now);
  }
  CheckEnd(instance, now);
}

void TypingGameRun::Damage(FieldInstance& instance, Player& player,
                           const int32_t amount,
                           const FieldClock::time_point now) {
  if (!player.present || player.out || amount <= 0) {
    return;
  }
  player.hp = std::max(0, player.hp - amount);
  SendScore(instance, player, typing_net::kTypingScoreNoWord);
  if (player.hp == 0) {
    KnockOut(instance, player, now);
  }
}

void TypingGameRun::KnockOut(FieldInstance& instance, Player& player,
                             const FieldClock::time_point now) {
  player.out = true;
  player.out_order = ++knocked_out_;
  util::LogInfo("[StarPlanet] typing instance {}: {} is out", instance.id(),
                player.character_id);
  if (team()) {
    RemoveWordsOf(instance, player.target_index, false, now);
  }
}

void TypingGameRun::CheckEnd(FieldInstance& instance,
                             const FieldClock::time_point now) {
  if (phase_ != Phase::kPlaying) {
    return;
  }
  if (team()) {
    if (AliveCount() <= 1) {
      Finish(instance, true, now);
    }
    return;
  }
  if (player_count_ > 0 && players_[0].out) {
    Finish(instance, false, now);
  }
}

void TypingGameRun::Place() {
  const auto players = std::span(players_).first(player_count_);
  for (const Player& player : players) {
    SetScore(player.character_id, player.score);
  }
  if (!team()) {
    PlaceByScore();
    return;
  }
  std::array<const Player*, kTypingMaxPlayers> order{};
  size_t count = 0;
  for (const Player& player : players) {
    if (player.present) {
      order[count++] = &player;
    }
  }
  std::ranges::stable_sort(std::span(order).first(count),
                           [](const Player* a, const Player* b) {
                             if (a->out != b->out) {
                               return !a->out;
                             }
                             if (a->out) {
                               return a->out_order > b->out_order;
                             }
                             if (a->hp != b->hp) {
                               return a->hp > b->hp;
                             }
                             return a->score > b->score;
                           });
  for (size_t index = 0; index < count; ++index) {
    SetPlacement(order[index]->character_id, static_cast<int32_t>(index) + 1,
                 false);
  }
}

void TypingGameRun::Finish(FieldInstance& instance, const bool cleared,
                           const FieldClock::time_point now) {
  if (phase_ != Phase::kStarting && phase_ != Phase::kPlaying) {
    return;
  }
  Place();
  phase_ = Phase::kDone;
  Broadcast(instance, typing_net::TypingGameState(
                          typing_net::TypingGameFieldState::kClearWords));
  if (Field* arena = Arena(instance)) {
    while (word_count_ > 0) {
      RemoveWord(*arena, words_[word_count_ - 1].mob_id,
                 mob::MobLeaveType::kRemove, now);
    }
  }
  word_count_ = 0;
  for (const Player& player : std::span(players_).first(player_count_)) {
    user::User* user =
        player.present ? instance.FindUser(player.character_id) : nullptr;
    if (user == nullptr) {
      continue;
    }
    const StarPlanetRunMember* member = FindMember(player.character_id);
    const bool fail =
        team() ? member == nullptr || member->placement != 1 : !cleared;
    user->socket().SendPacket(
        typing_net::TypingGameResult(fail, wave_, player.score));
    util::LogInfo(
        "[StarPlanet] typing instance {}: {} wave {} score {} hp {} "
        "placement {}",
        instance.id(), player.character_id, wave_, player.score, player.hp,
        member != nullptr ? member->placement : 0);
  }
  EndGame(instance);
}

void TypingGameRun::ArmTick(FieldInstance& instance,
                            const FieldClock::time_point now) {
  if (!ended() && phase_ != Phase::kDone) {
    instance.SetTimer(kTypingTickTimer, kTypingTick, now);
  }
}

TypingGameRun* TypingGameRunOf(const user::User& user) {
  StarPlanetRun* run = StarPlanetRunOf(user);
  if (run == nullptr || (run->game() != StarPlanetMiniGame::kMayhemTyping &&
                         run->game() != StarPlanetMiniGame::kAttackTyping)) {
    return nullptr;
  }
  return dynamic_cast<TypingGameRun*>(run);
}

}  // namespace lonems::game::field::star_planet
