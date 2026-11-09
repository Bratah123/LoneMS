--!strict
-- Knight-in-Training (29906) title quest, start script: the medal 1142066, then the quest completed
local cygnus = require("lib/cygnus_advancement")

cygnus.recordTitle(user, quest, cygnus.titleMedal(quest.id))
