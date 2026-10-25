#ifndef LONEMS_WORLD_WORLD_ID_H_
#define LONEMS_WORLD_WORLD_ID_H_

#include <cstdint>
#include <string_view>

namespace lonems::world {

enum class WorldId : uint8_t {
  kScania = 0,
  kBera = 1,
  kBroa = 2,
  kWindia = 3,
  kKhaini = 4,
  kBellocan = 5,
  kMardia = 6,
  kKradia = 7,
  kYellonde = 8,
  kDemethos = 9,
  kGalicia = 10,
  kElNido = 11,
  kZenith = 12,
  kArcania = 13,
  kChaos = 14,
  kNova = 15,
  kRenegades = 16,
};

constexpr std::string_view WorldName(WorldId world_id) {
  switch (world_id) {
    case WorldId::kScania:
      return "Scania";
    case WorldId::kBera:
      return "Bera";
    case WorldId::kBroa:
      return "Broa";
    case WorldId::kWindia:
      return "Windia";
    case WorldId::kKhaini:
      return "Khaini";
    case WorldId::kBellocan:
      return "Bellocan";
    case WorldId::kMardia:
      return "Mardia";
    case WorldId::kKradia:
      return "Kradia";
    case WorldId::kYellonde:
      return "Yellonde";
    case WorldId::kDemethos:
      return "Demethos";
    case WorldId::kGalicia:
      return "Galicia";
    case WorldId::kElNido:
      return "El Nido";
    case WorldId::kZenith:
      return "Zenith";
    case WorldId::kArcania:
      return "Arcania";
    case WorldId::kChaos:
      return "Chaos";
    case WorldId::kNova:
      return "Nova";
    case WorldId::kRenegades:
      return "Renegades";
  }
  return "";
}

}  // namespace lonems::world

#endif  // LONEMS_WORLD_WORLD_ID_H_
