#ifndef LONEMS_USER_SCRIPT_USER_CONVERSATION_H_
#define LONEMS_USER_SCRIPT_USER_CONVERSATION_H_

#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "game/gachapon/gachapon.h"
#include "game/shop/shop.h"
#include "net/packet.h"
#include "script/conversation.h"
#include "user/direction_mode.h"
#include "user/direction_state.h"
#include "user/user.h"

namespace lonems::game::field {
class Field;
class MovePath;
struct SummonedDecoyHit;
struct B2BodyRequest;
}  // namespace lonems::game::field

namespace lonems::wz {
class QuestTemplate;
struct QuestNpcSpeech;
}  // namespace lonems::wz

namespace lonems::user {

// An open CShopDlg: the snapshot keeps the slot indices it was shown
struct OpenShopSession {
  std::shared_ptr<const game::shop::ShopInfo> snapshot;
  const game::shop::NpcShop* shop = nullptr;
  int32_t npc_template_id = 0;
  std::optional<uint32_t> npc_object_id;
};

// An open CTrunkDlg: the NPC it opened at and that NPC's Npc.wz costs
struct OpenTrunkSession {
  int32_t npc_template_id = 0;
  uint32_t npc_object_id = 0;
  int32_t cost_get = 0;
  int32_t cost_put = 0;
};

// A CTrunkDlg whose rows are loading. Only the current ticket opens it
struct LoadingTrunkSession {
  OpenTrunkSession session;
  uint64_t load = 0;
};

struct OpenGachaponSession {
  std::shared_ptr<const game::gachapon::GachaponInfo> snapshot;
  game::gachapon::GachaponTabs tabs;
};

// The one shop, trunk or Gachapon window a user has, from open to close
using NpcDialog =
    std::variant<std::monostate, OpenShopSession, LoadingTrunkSession,
                 OpenTrunkSession, OpenGachaponSession>;

class UserConversation {
 public:
  explicit UserConversation(User& user);
  UserConversation(const UserConversation&) = delete;
  UserConversation& operator=(const UserConversation&) = delete;
  UserConversation(UserConversation&&) = delete;
  UserConversation& operator=(UserConversation&&) = delete;
  ~UserConversation() = default;
  // The field a played Effect.wz scene sends the client to, and from when
  struct ReservedTransfer {
    int32_t field_id = 0;
    std::chrono::steady_clock::time_point not_before;
  };

  [[nodiscard]] const std::optional<script::ConversationHandle>& handle()
      const {
    return conversation_;
  }
  void set_conversation(const script::ConversationHandle handle) {
    conversation_ = handle;
  }
  void clear_conversation() { conversation_.reset(); }

  // Sends LP 599. Set false with a delay releases the lock that much later
  void SetDirectionMode(bool set, int32_t delay_ms);
  [[nodiscard]] bool direction_mode() const {
    return direction_state_.direction_mode;
  }
  // Sends LP 600, which also clears the client's visited direction nodes
  void SetInGameDirectionMode(bool set, const InGameDirectionFrame& frame = {});
  [[nodiscard]] bool in_game_direction_mode() const {
    return direction_state_.in_game_direction.has_value();
  }
  // LP 640 ForcedFlip. False while the in-game direction mode is off
  bool SetForcedFlip(InGameForcedFlip flip);
  // Any other LP 640. False while the in-game direction mode is off
  bool SendInGameDirectionEvent(const net::OutPacket& packet);
  // Sends LP 601, which hides the others the way Map.wz standAlone does
  void SetStandAloneMode(bool on);
  // Ends a pending node, releases the camera, the modes and stand-alone
  void ReleaseDirectionModes();
  // LP 602. CUserLocal::Init 0x152E36E re-hires it on each field this session
  void HireTutor(bool hire);
  // LP 603 hint, hiring first when this session has no tutor
  void TutorHint(int32_t hint, int32_t duration_ms);
  // LP 603 text, hiring first when this session has no tutor
  void TutorSay(std::string_view text, int32_t width, int32_t duration_ms);
  [[nodiscard]] DirectionState& direction_state() { return direction_state_; }
  [[nodiscard]] const DirectionState& direction_state() const {
    return direction_state_;
  }
  // CUser::OnEffect 0x14659E0 type 12. The client plays none for CP 244
  void PlayPortalSe();
  // CAnimationDisplayer::Effect_Reserved 0x50F280
  [[nodiscard]] bool ShowReservedEffect(
      std::string_view scene, std::chrono::steady_clock::time_point now,
      bool screen_coord = false);
  // True once for the CP 85 target the last scene sends, after its start
  [[nodiscard]] bool TakeReservedTransfer(
      int32_t field_id, std::chrono::steady_clock::time_point now);
  // The last NPC object CP 134 talked to, for a script's npc:openShop
  [[nodiscard]] uint32_t selected_npc_object_id() const {
    return selected_npc_object_id_;
  }
  void set_selected_npc_object_id(const uint32_t object_id) {
    selected_npc_object_id_ = object_id;
  }
  // Sends LP 596. False below the enchant window's level for that type
  [[nodiscard]] bool OpenUI(uint16_t ui_type) const;
  // The plain resets of User::OnLeaveField
  void OnLeaveField();

  [[nodiscard]] const NpcDialog& npc_dialog() const { return npc_dialog_; }
  [[nodiscard]] NpcDialog& mutable_npc_dialog() { return npc_dialog_; }

 private:
  User& user_;
  bool tutor_hired_ = false;
  std::optional<ReservedTransfer> reserved_transfer_;
  DirectionState direction_state_;
  // The engine's on_close clears it, so a held handle is always open
  std::optional<script::ConversationHandle> conversation_;
  NpcDialog npc_dialog_;
  uint32_t selected_npc_object_id_ = 0;
};

}  // namespace lonems::user

#endif  // LONEMS_USER_SCRIPT_USER_CONVERSATION_H_
