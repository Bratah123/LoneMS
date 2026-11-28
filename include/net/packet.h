#ifndef LONEMS_NET_PACKET_H_
#define LONEMS_NET_PACKET_H_

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <string_view>
#include <utility>

#include "net/opcodes.h"
#include "util/buffer_pool.h"

namespace lonems::net {

static_assert(std::endian::native == std::endian::little);

inline constexpr size_t kMaxPacketSize = 0xFFFF;
// CInPacket::AppendBuffer 0xBA3F50 reads a u32 length after a u16 >= 0xFF00
inline constexpr uint16_t kExtendedLengthMarker = 0xFF00;
// CClientSocket::ManipulatePacket 0x613310 refuses a length past 0x30000
inline constexpr size_t kMaxSendPacketSize = 0x30000;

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

// Writes go into the whole pooled capacity, so each is one check and a copy
class OutPacket {
 public:
  OutPacket() : buffer_(util::BufferPool::Acquire()) {
    buffer_.resize(std::max(buffer_.capacity(), kInitialWindow));
  }
  explicit OutPacket(opcode::Server opcode) : OutPacket() {
    known_opcode_ = IsKnown(opcode);
    Encode2(static_cast<uint16_t>(std::to_underlying(opcode)));
  }
  explicit OutPacket(opcode::ChatServer opcode) : OutPacket() {
    known_opcode_ = IsKnown(opcode);
    Encode2(static_cast<uint16_t>(std::to_underlying(opcode)));
  }
  ~OutPacket() { util::BufferPool::Release(std::move(buffer_)); }

  OutPacket(OutPacket&& other) noexcept
      : buffer_(std::move(other.buffer_)),
        size_(std::exchange(other.size_, 0)),
        known_opcode_(other.known_opcode_) {
    other.buffer_.clear();
  }
  OutPacket& operator=(OutPacket&& other) noexcept {
    if (this != &other) {
      util::BufferPool::Release(std::move(buffer_));
      buffer_ = std::move(other.buffer_);
      other.buffer_.clear();
      size_ = std::exchange(other.size_, 0);
      known_opcode_ = other.known_opcode_;
    }
    return *this;
  }
  OutPacket(const OutPacket&) = delete;
  OutPacket& operator=(const OutPacket&) = delete;

  void Encode1(uint8_t value) {
    Reserve(1);
    buffer_[size_++] = value;
  }
  void Encode2(uint16_t value) { EncodeRaw(value); }
  void Encode4(uint32_t value) { EncodeRaw(value); }
  void Encode8(uint64_t value) { EncodeRaw(value); }

  void EncodeStr(std::string_view value) {
    const size_t length =
        std::min<size_t>(value.size(), std::numeric_limits<uint16_t>::max());
    Reserve(sizeof(uint16_t) + length);
    const auto prefix = static_cast<uint16_t>(length);
    std::memcpy(buffer_.data() + size_, &prefix, sizeof(prefix));
    size_ += sizeof(prefix);
    Write(value.data(), length);
  }

  void EncodeFixedStr(std::string_view value, size_t size) {
    Reserve(size);
    const size_t length = std::min(value.size(), size);
    Write(value.data(), length);
    std::memset(buffer_.data() + size_, 0, size - length);
    size_ += size - length;
  }

  void EncodeBuffer(std::span<const uint8_t> value) {
    Reserve(value.size());
    Write(value.data(), value.size());
  }

  [[nodiscard]] std::span<const uint8_t> data() const {
    return {buffer_.data(), size_};
  }
  [[nodiscard]] size_t size() const { return size_; }
  [[nodiscard]] bool known_opcode() const { return known_opcode_; }

 private:
  static constexpr size_t kInitialWindow = 256;

  void Reserve(size_t bytes) {
    if (buffer_.size() - size_ < bytes) [[unlikely]] {
      Grow(bytes);
    }
  }

  void Grow(size_t bytes) {
    buffer_.resize(std::max(buffer_.size() * 2, size_ + bytes));
  }

  void Write(const void* source, size_t bytes) {
    if (bytes != 0) {
      std::memcpy(buffer_.data() + size_, source, bytes);
      size_ += bytes;
    }
  }

  template <typename T>
  void EncodeRaw(T value) {
    Reserve(sizeof(T));
    std::memcpy(buffer_.data() + size_, &value, sizeof(T));
    size_ += sizeof(T);
  }

  util::Buffer buffer_;
  size_t size_ = 0;
  bool known_opcode_ = true;
};

}  // namespace lonems::net

#endif  // LONEMS_NET_PACKET_H_
