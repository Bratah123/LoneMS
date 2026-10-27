#ifndef LONEMS_NET_PACKET_H_
#define LONEMS_NET_PACKET_H_

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string_view>
#include <utility>

#include "net/opcodes.h"
#include "util/buffer_pool.h"

namespace lonems::net {

static_assert(std::endian::native == std::endian::little);

inline constexpr size_t kMaxPacketSize = 0xFFFF;

class InPacket {
 public:
  explicit InPacket(std::span<const uint8_t> data) : data_(data) {}

  uint8_t Decode1() { return DecodeRaw<uint8_t>(); }
  uint16_t Decode2() { return DecodeRaw<uint16_t>(); }
  uint32_t Decode4() { return DecodeRaw<uint32_t>(); }
  uint64_t Decode8() { return DecodeRaw<uint64_t>(); }

  std::string_view DecodeStr() {
    const std::span<const uint8_t> bytes = DecodeBuffer(Decode2());
    return {reinterpret_cast<const char*>(bytes.data()), bytes.size()};
  }

  std::string_view DecodeFixedStr(size_t size) {
    const std::span<const uint8_t> bytes = DecodeBuffer(size);
    const std::string_view text(reinterpret_cast<const char*>(bytes.data()),
                                bytes.size());
    return text.substr(0, text.find('\0'));
  }

  std::span<const uint8_t> DecodeBuffer(size_t size) {
    if (remaining() < size) {
      Fail();
      return {};
    }
    const std::span<const uint8_t> bytes = data_.subspan(offset_, size);
    offset_ += size;
    return bytes;
  }

  [[nodiscard]] std::span<const uint8_t> data() const { return data_; }
  [[nodiscard]] std::span<const uint8_t> unread() const {
    return data_.subspan(offset_);
  }
  [[nodiscard]] size_t offset() const { return offset_; }
  [[nodiscard]] size_t remaining() const { return data_.size() - offset_; }
  [[nodiscard]] bool failed() const { return failed_; }

 private:
  template <typename T>
  T DecodeRaw() {
    T value{};
    if (remaining() < sizeof(T)) {
      Fail();
      return value;
    }
    std::memcpy(&value, data_.data() + offset_, sizeof(T));
    offset_ += sizeof(T);
    return value;
  }

  void Fail() {
    failed_ = true;
    offset_ = data_.size();
  }

  std::span<const uint8_t> data_;
  size_t offset_ = 0;
  bool failed_ = false;
};

class OutPacket {
 public:
  OutPacket() : buffer_(util::BufferPool::Acquire()) {}
  explicit OutPacket(opcode::Server opcode) : OutPacket() {
    known_opcode_ = IsKnown(opcode);
    Encode2(static_cast<uint16_t>(opcode));
  }
  ~OutPacket() { util::BufferPool::Release(std::move(buffer_)); }

  OutPacket(OutPacket&&) noexcept = default;
  OutPacket& operator=(OutPacket&&) noexcept = default;
  OutPacket(const OutPacket&) = delete;
  OutPacket& operator=(const OutPacket&) = delete;

  void Encode1(uint8_t value) { buffer_.push_back(value); }
  void Encode2(uint16_t value) { EncodeRaw(value); }
  void Encode4(uint32_t value) { EncodeRaw(value); }
  void Encode8(uint64_t value) { EncodeRaw(value); }

  void EncodeStr(std::string_view value) {
    Encode2(static_cast<uint16_t>(value.size()));
    buffer_.insert(buffer_.end(), value.begin(), value.end());
  }

  void EncodeFixedStr(std::string_view value, size_t size) {
    const size_t length = std::min(value.size(), size);
    buffer_.insert(buffer_.end(), value.begin(), value.begin() + length);
    buffer_.insert(buffer_.end(), size - length, 0);
  }

  void EncodeBuffer(std::span<const uint8_t> value) {
    buffer_.insert(buffer_.end(), value.begin(), value.end());
  }

  [[nodiscard]] std::span<const uint8_t> data() const { return buffer_; }
  [[nodiscard]] size_t size() const { return buffer_.size(); }
  [[nodiscard]] bool known_opcode() const { return known_opcode_; }

 private:
  template <typename T>
  void EncodeRaw(T value) {
    const size_t offset = buffer_.size();
    buffer_.resize(offset + sizeof(T));
    std::memcpy(buffer_.data() + offset, &value, sizeof(T));
  }

  util::Buffer buffer_;
  bool known_opcode_ = true;
};

}  // namespace lonems::net

#endif  // LONEMS_NET_PACKET_H_
