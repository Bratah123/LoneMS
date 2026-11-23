--!strict
-- Every Escape stage (921160100-921160700), portal out00: leave the run for Hidden Tower Entrance
local escape = require("lib/escape")

escape.askLeave(user:speaker(escape.npc.capturedExplorer), user)
