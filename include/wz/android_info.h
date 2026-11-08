#ifndef LONEMS_WZ_ANDROID_INFO_H_
#define LONEMS_WZ_ANDROID_INFO_H_

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

namespace lonems::wz {

class WzPackage;

// Etc.wz/Android/%04d.img, KMST CAndroidTemplate::Load 0x4D8050
struct AndroidTemplate {
  uint8_t template_id = 0;
  // info/gender: 0 male, 1 female
  uint8_t gender = 0;
  uint32_t skin_offset = 0;
  uint16_t skin_count = 0;
  uint32_t hair_offset = 0;
  uint16_t hair_count = 0;
  uint32_t face_offset = 0;
  uint16_t face_count = 0;
};

class AndroidInfo {
 public:
  [[nodiscard]] static AndroidInfo Load(const WzPackage& etc_wz);
  [[nodiscard]] static const AndroidInfo& Get();

  // CAndroidTemplate::GetAndroidTemplate 0x4D5CA0 by the u8 template id
  [[nodiscard]] const AndroidTemplate* Find(uint8_t template_id) const;
  // The WZ values, 2000 + the skin index
  [[nodiscard]] std::span<const int32_t> skins(
      const AndroidTemplate& android) const {
    return std::span(ids_).subspan(android.skin_offset, android.skin_count);
  }
  [[nodiscard]] std::span<const int32_t> hairs(
      const AndroidTemplate& android) const {
    return std::span(ids_).subspan(android.hair_offset, android.hair_count);
  }
  [[nodiscard]] std::span<const int32_t> faces(
      const AndroidTemplate& android) const {
    return std::span(ids_).subspan(android.face_offset, android.face_count);
  }
  [[nodiscard]] size_t template_count() const { return templates_.size(); }

 private:
  static constexpr uint8_t kNoTemplate = std::numeric_limits<uint8_t>::max();

  std::vector<AndroidTemplate> templates_;
  std::vector<int32_t> ids_;
  // Template id to its index in templates_, kNoTemplate when absent
  std::array<uint8_t, std::numeric_limits<uint8_t>::max() + 1> index_{};
};

}  // namespace lonems::wz

#endif  // LONEMS_WZ_ANDROID_INFO_H_
