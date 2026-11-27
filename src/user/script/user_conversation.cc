#include "user/script/user_conversation.h"

#include <chrono>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

#include "game/character/character_data.h"
#include "game/character/character_stat.h"
#include "game/combat/add_attack.h"
#include "game/constants/item/enchant_constants.h"
#include "game/field/field_config.h"
#include "net/client_socket.h"
#include "net/packets/user/in_game_direction_packet.h"
#include "net/packets/user/user_packet.h"
#include "net/packets/wvs_context/wvs_context_packet.h"
#include "user/user.h"
#include "wz/game_data.h"
#include "wz/wz_package.h"

namespace lonems::user {

namespace {

// CAnimationDisplayer::RESERVEDINFO::Update 0x528D30 case 2 -> CP 85 field
constexpr int32_t kReservedInfoTransferField = 2;

// The packet's rX / rY, copied into RESERVEDINFO +40 / +44
constexpr int32_t kReservedEffectRx = 0;

constexpr int32_t kReservedEffectRy = 0;

struct ReservedScene {
  std::optional<int32_t> transfer_field;
  int32_t transfer_start_ms = 0;
};

// Effect_Reserved 0x50F280 reads the numbered children of the scene
std::optional<ReservedScene> FindReservedScene(const std::string_view scene) {
  const size_t slash = scene.find('/');
  if (slash == std::string_view::npos) {
    return std::nullopt;
  }
  const std::string package_name = std::string(scene.substr(0, slash)) + ".wz";
  const wz::WzPackage* package = wz::GameData::Get().package(package_name);
  if (package == nullptr) {
    return std::nullopt;
  }
  const wz::WzProperty node = package->root().Resolve(scene.substr(slash + 1));
  if (!node) {
    return std::nullopt;
  }
  ReservedScene result;
  for (const wz::WzProperty entry : node) {
    if (entry.GetInt("type", -1) == kReservedInfoTransferField) {
      result.transfer_field = entry.GetInt("field", 0);
      result.transfer_start_ms = entry.GetInt("start", 0);
    }
  }
  return result;
}

}  // namespace

void UserConversation::SetDirectionMode(const bool set,
                                        const int32_t delay_ms) {
  direction_state_.direction_mode = set;
  user_.socket().SendPacket(
      net::packets::user::SetDirectionMode(set, delay_ms));
}

void UserConversation::SetInGameDirectionMode(
    const bool set, const InGameDirectionFrame& frame) {
  std::optional<InGameDirection>& scene = direction_state_.in_game_direction;
  const bool exclusive_held =
      scene && std::chrono::steady_clock::now() < scene->exclusive_until;
  if (set) {
    if (!scene) {
      scene.emplace();
    }
  } else {
    scene.reset();
  }
  direction_state_.visited_nodes.reset();
  user_.socket().SendPacket(
      net::packets::user::SetInGameDirectionMode(set, frame));
  // CInGameDirectionEvent::Update 0x8F7990 never answers while the mode is off
  if (!set && exclusive_held) {
    user_.socket().SendPacket(net::packets::wvs_context::SetExclRequestSent());
  }
}

bool UserConversation::SetForcedFlip(const InGameForcedFlip flip) {
  if (!direction_state_.in_game_direction) {
    return false;
  }
  direction_state_.in_game_direction->forced_flip = flip;
  user_.socket().SendPacket(
      net::packets::user::InGameDirectionEventForcedFlip(flip));
  return true;
}

bool UserConversation::SendInGameDirectionEvent(const net::OutPacket& packet) {
  if (!direction_state_.in_game_direction) {
    return false;
  }
  user_.socket().SendPacket(packet);
  return true;
}

void UserConversation::SetStandAloneMode(const bool on) {
  direction_state_.stand_alone = on;
  user_.socket().SendPacket(net::packets::user::SetStandAloneMode(on));
}

void UserConversation::ReleaseDirectionModes() {
  if (direction_state_.pending_node) {
    user_.socket().SendPacket(net::packets::user::InCurNodeEventEnd());
  }
  if (const std::optional<InGameDirection>& scene =
          direction_state_.in_game_direction) {
    if (scene->camera_moved) {
      user_.socket().SendPacket(
          net::packets::user::InGameDirectionCameraOnUser());
    }
    if (scene->forced_flip != InGameForcedFlip::kNone) {
      SetForcedFlip(InGameForcedFlip::kNone);
    }
    SetInGameDirectionMode(false);
  }
  direction_state_.ResetNodes();
  if (direction_state_.direction_mode) {
    SetDirectionMode(false, 0);
  }
  if (direction_state_.stand_alone) {
    SetStandAloneMode(false);
  }
}

void UserConversation::HireTutor(const bool hire) {
  tutor_hired_ = hire;
  user_.socket().SendPacket(net::packets::user::UserHireTutor(hire));
}

void UserConversation::TutorHint(const int32_t hint,
                                 const int32_t duration_ms) {
  if (!tutor_hired_) {
    HireTutor(true);
  }
  user_.socket().SendPacket(
      net::packets::user::UserTutorHint(hint, duration_ms));
}

void UserConversation::TutorSay(const std::string_view text,
                                const int32_t width,
                                const int32_t duration_ms) {
  if (!tutor_hired_) {
    HireTutor(true);
  }
  user_.socket().SendPacket(
      net::packets::user::UserTutorSay(text, width, duration_ms));
}

void UserConversation::PlayPortalSe() {
  user_.socket().SendPacket(net::packets::user::UserEffectLocal(
      net::packets::user::UserEffectType::kPlayPortalSe));
}

bool UserConversation::ShowReservedEffect(
    const std::string_view scene,
    const std::chrono::steady_clock::time_point now, const bool screen_coord) {
  const std::optional<ReservedScene> found = FindReservedScene(scene);
  if (!found) {
    return false;
  }
  reserved_transfer_.reset();
  if (found->transfer_field) {
    reserved_transfer_ = ReservedTransfer{
        .field_id = *found->transfer_field,
        .not_before = now +
                      std::chrono::milliseconds(found->transfer_start_ms) -
                      game::field::kReservedTransferSlack};
  }
  user_.socket().SendPacket(net::packets::user::UserEffectLocalReserved(
      screen_coord, kReservedEffectRx, kReservedEffectRy, scene));
  return true;
}

bool UserConversation::TakeReservedTransfer(
    const int32_t field_id, const std::chrono::steady_clock::time_point now) {
  if (!reserved_transfer_ || reserved_transfer_->field_id != field_id ||
      now < reserved_transfer_->not_before) {
    return false;
  }
  reserved_transfer_.reset();
  return true;
}

namespace {

namespace ec = game::constants;

}  // namespace

bool UserConversation::OpenUI(const uint16_t ui_type) const {
  if (ui_type == ec::kEquipmentEnchantUiType &&
      user_.character_data().character_stat().level <
          ec::kEquipmentEnchantMinLevel) {
    return false;
  }
  user_.socket().SendPacket(net::packets::user::UserOpenUI(ui_type));
  return true;
}

void UserConversation::OnLeaveField() {
  npc_dialog_ = std::monostate{};
  reserved_transfer_.reset();
}

UserConversation::UserConversation(User& user) : user_(user) {}

}  // namespace lonems::user
