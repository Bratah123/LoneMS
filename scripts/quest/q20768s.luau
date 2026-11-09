--!strict
-- Chief Knight (20768) title quest, start script: the medal 1142069, then the quest completed
local cygnus = require("lib/cygnus_advancement")

cygnus.recordTitle(user, quest, cygnus.titleMedal(quest.id))
