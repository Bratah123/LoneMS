--!strict
-- Official Knight (29907) title quest, start script: the medal 1142067, then the quest completed
local cygnus = require("lib/cygnus_advancement")

cygnus.recordTitle(user, quest, cygnus.titleMedal(quest.id))
