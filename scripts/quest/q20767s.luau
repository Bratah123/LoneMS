--!strict
-- Advanced Knight (20767) title quest, start script: the medal 1142068, then the quest completed
local cygnus = require("lib/cygnus_advancement")

cygnus.recordTitle(user, quest, cygnus.titleMedal(quest.id))
