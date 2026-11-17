--!strict
-- Grand Athenaeum (302000000) out00: back where the mirror was used
local legacy = require("lib/shade_advancement").athenaeumReturnField(user)
require("lib/dimensional_mirror").leave(user, "athenaeum", legacy)
