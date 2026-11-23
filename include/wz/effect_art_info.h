#ifndef LONEMS_WZ_EFFECT_ART_INFO_H_
#define LONEMS_WZ_EFFECT_ART_INFO_H_

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace lonems::wz {

class WzPackage;

struct EffectArtRect {
  int32_t left = 0;
  int32_t top = 0;
  int32_t right = 0;
  int32_t bottom = 0;
};

struct EffectArtSize {
  int32_t width = 0;
  int32_t height = 0;
};

struct DebuffObjArt {
  std::string effect;
  EffectArtRect ing_rect;
  int32_t start_ms = 0;
  int32_t ing_ms = 0;
  int32_t ing_frames = 0;
};

struct ObtacleAtomArt {
  uint32_t type = 0;
  EffectArtSize ing_size;
};

struct DebuffEffectArt {
  std::string effect;
  EffectArtRect range;
  int32_t area_warning_ms = 0;
  int32_t start_ms = 0;
  int32_t loop_ms = 0;
  int32_t end_ms = 0;
};

class EffectArtInfo {
 public:
  [[nodiscard]] static EffectArtInfo Load(const WzPackage* effect_wz);
  [[nodiscard]] static const EffectArtInfo& Get();

  [[nodiscard]] const DebuffObjArt* GetDebuffObjArt(
      std::string_view effect) const;
  [[nodiscard]] std::optional<EffectArtSize> GetObtacleAtomSize(
      uint32_t type) const;
  [[nodiscard]] const DebuffEffectArt* GetDebuffEffectArt(
      std::string_view effect) const;
  [[nodiscard]] size_t debuff_obj_count() const { return debuff_objs_.size(); }
  [[nodiscard]] size_t obtacle_atom_count() const {
    return obtacle_atoms_.size();
  }
  [[nodiscard]] size_t debuff_effect_count() const {
    return debuff_effects_.size();
  }

 private:
  std::vector<DebuffObjArt> debuff_objs_;
  std::vector<ObtacleAtomArt> obtacle_atoms_;
  std::vector<DebuffEffectArt> debuff_effects_;
};

}  // namespace lonems::wz

#endif
