--!strict
-- Only the Brave (23612), start script, no start NPC (selfStart, level 60): Promathus asks for proof
local xenon = require("lib/xenon")
local advancement = require("lib/xenon_advancement")

advancement.onlyTheBrave(npc:speaker(xenon.npc.promathus), user, quest)
