#ifndef LONEMS_SCRIPT_SCRIPT_VM_H_
#define LONEMS_SCRIPT_SCRIPT_VM_H_

#include <lua.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace lonems::script {

class ScriptVm {
 public:
  ScriptVm(size_t memory_limit, std::chrono::nanoseconds resume_budget);
  ~ScriptVm();

  ScriptVm(const ScriptVm&) = delete;
  ScriptVm& operator=(const ScriptVm&) = delete;
  ScriptVm(ScriptVm&&) = delete;
  ScriptVm& operator=(ScriptVm&&) = delete;

  void Sandbox();

  void BeginResume();
  void EndResume();

  [[nodiscard]] lua_State* state() const { return state_; }
  [[nodiscard]] size_t memory_used() const { return memory_used_; }
  [[nodiscard]] size_t memory_limit() const { return memory_limit_; }
  [[nodiscard]] void* host() const { return host_; }
  void set_host(void* host) { host_ = host; }

  [[nodiscard]] static ScriptVm& From(lua_State* state);

 private:
  struct CachedPage {
    void* block = nullptr;
    size_t size = 0;
  };
  static constexpr size_t kMaxCachedPages = 8;

  static void* Allocate(void* user_data, void* block, size_t old_size,
                        size_t new_size);
  static void Interrupt(lua_State* state, int gc);

  size_t memory_limit_;
  size_t memory_used_ = 0;
  std::chrono::nanoseconds resume_budget_;
  std::chrono::steady_clock::time_point resume_deadline_ =
      std::chrono::steady_clock::time_point::max();
  uint32_t interrupt_count_ = 0;
  uint8_t cached_page_count_ = 0;
  bool deadline_armed_ = false;
  bool closing_ = false;
  std::array<CachedPage, kMaxCachedPages> cached_pages_{};
  void* host_ = nullptr;
  lua_State* state_ = nullptr;
};

}  // namespace lonems::script

#endif  // LONEMS_SCRIPT_SCRIPT_VM_H_
