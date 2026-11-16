#ifndef LONEMS_GAME_ANTI_MACRO_ANTI_MACRO_IMAGE_H_
#define LONEMS_GAME_ANTI_MACRO_ANTI_MACRO_IMAGE_H_

#include <cstdint>
#include <string_view>
#include <vector>

#include "util/rng.h"

namespace lonems::game::anti_macro {

// The JPEG the dialog shows for answer. False when it passes the byte cap
[[nodiscard]] bool RenderQuestion(std::string_view answer, util::Rng& random,
                                  std::vector<uint8_t>& out);

}  // namespace lonems::game::anti_macro

#endif  // LONEMS_GAME_ANTI_MACRO_ANTI_MACRO_IMAGE_H_
