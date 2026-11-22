#ifndef LONEMS_WORLD_WORLD_SERVICE_H_
#define LONEMS_WORLD_WORLD_SERVICE_H_

#include <algorithm>
#include <array>
#include <asio/io_context.hpp>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "util/ascii.h"
#include "util/load_gate.h"

namespace lonems::db {
class Database;
}  // namespace lonems::db

namespace lonems::world {

// Every world's Service, built once in main
template <typename Service>
class WorldServices {
 public:
  Service& Add(asio::io_context& context, db::Database& database,
               const uint8_t world_id) {
    return *services_.emplace_back(
        std::make_unique<Service>(context, database, world_id));
  }

  [[nodiscard]] Service* Find(const uint8_t world_id) const {
    const auto found = std::ranges::find(
        services_, world_id, [](const std::unique_ptr<Service>& service) {
          return service->world_id();
        });
    return found == services_.end() ? nullptr : found->get();
  }

  void Start() {
    for (const std::unique_ptr<Service>& service : services_) {
      service->Start();
    }
  }

  void Drain() {
    for (const std::unique_ptr<Service>& service : services_) {
      service->Drain();
    }
  }

 private:
  std::vector<std::unique_ptr<Service>> services_;
};

// characters.name is ascii_general_ci, so names match case-insensitively
inline constexpr size_t kOnlineNameKeyCapacity = 32;

struct OnlineNameKey {
  std::array<char, kOnlineNameKeyCapacity> text{};
  size_t size = 0;

  [[nodiscard]] std::string_view view() const { return {text.data(), size}; }
};

[[nodiscard]] inline std::optional<OnlineNameKey> MakeOnlineNameKey(
    const std::string_view name) {
  if (name.size() > kOnlineNameKeyCapacity) {
    return std::nullopt;
  }
  OnlineNameKey key;
  key.size = name.size();
  std::ranges::transform(name, key.text.begin(), util::ToLowerAscii);
  return key;
}

// The online characters of a service, by id and by name
template <typename Character>
class OnlineDirectory {
  struct NameHash {
    using is_transparent = void;
    size_t operator()(const std::string_view name) const {
      return std::hash<std::string_view>{}(name);
    }
  };

 public:
  [[nodiscard]] const Character* Find(const uint32_t character_id) const {
    const auto found = characters_.find(character_id);
    return found == characters_.end() ? nullptr : &found->second;
  }
  // Never change the name through it, the name index keeps the old one
  [[nodiscard]] Character* Find(const uint32_t character_id) {
    const auto found = characters_.find(character_id);
    return found == characters_.end() ? nullptr : &found->second;
  }

  [[nodiscard]] const Character* FindByName(const std::string_view name) const {
    const std::optional<OnlineNameKey> key = MakeOnlineNameKey(name);
    if (!key) {
      return nullptr;
    }
    const auto found = by_name_.find(key->view());
    return found == by_name_.end() ? nullptr : Find(found->second);
  }

  [[nodiscard]] bool contains(const uint32_t character_id) const {
    return characters_.contains(character_id);
  }

  [[nodiscard]] const std::unordered_map<uint32_t, Character>& characters()
      const {
    return characters_;
  }

  void Set(Character character) {
    const uint32_t character_id = character.character_id;
    Erase(character_id);
    if (const std::optional<OnlineNameKey> key =
            MakeOnlineNameKey(character.name)) {
      by_name_.insert_or_assign(std::string(key->view()), character_id);
    }
    characters_.insert_or_assign(character_id, std::move(character));
  }

  void Erase(const uint32_t character_id) {
    const auto found = characters_.find(character_id);
    if (found == characters_.end()) {
      return;
    }
    if (const std::optional<OnlineNameKey> key =
            MakeOnlineNameKey(found->second.name)) {
      if (const auto named = by_name_.find(key->view());
          named != by_name_.end() && named->second == character_id) {
        by_name_.erase(named);
      }
    }
    characters_.erase(found);
  }

 private:
  std::unordered_map<uint32_t, Character> characters_;
  // ASCII-lowercased name to character id, as characters.name compares
  std::unordered_map<std::string, uint32_t, NameHash, std::equal_to<>> by_name_;
};

// Each channel's inbox, registered before the service starts
template <typename Mailbox>
class ChannelMailboxes {
 public:
  void Register(const uint8_t channel_id, Mailbox& mailbox) {
    if (mailboxes_.size() <= channel_id) {
      mailboxes_.resize(size_t{channel_id} + 1, nullptr);
    }
    mailboxes_[channel_id] = &mailbox;
  }

  [[nodiscard]] Mailbox* Find(const size_t channel_id) const {
    return channel_id < mailboxes_.size() ? mailboxes_[channel_id] : nullptr;
  }

 private:
  std::vector<Mailbox*> mailboxes_;
};

// Runs a service's requests on its context, queued until its load opens
class WorldRequestGate {
 public:
  WorldRequestGate(asio::io_context& context, std::string_view log_tag,
                   uint8_t world_id, size_t max_queued, size_t max_posted);

  void Open() { load_gate_.Open(); }
  void Fail() { load_gate_.Fail(); }

  // On the context's thread
  void RunOrQueue(std::function<void()> request);
  void Submit(std::function<void()> request);
  // Dropped when max_posted requests are already posted and not yet run
  void SubmitClientRequest(std::function<void()> request);
  // Blocks until every request posted before the call has run
  void Drain() const;

 private:
  asio::io_context& context_;
  std::string log_tag_;
  uint8_t world_id_;
  size_t max_posted_;
  std::atomic<size_t> posted_client_requests_ = 0;
  util::LoadGate load_gate_;
};

}  // namespace lonems::world

#endif  // LONEMS_WORLD_WORLD_SERVICE_H_
