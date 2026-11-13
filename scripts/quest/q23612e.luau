--!strict
-- Only the Brave (23612), end script, Promathus (2300002), after 23615: the 3rd job advancement
local xenon = require("lib/xenon")
local advancement = require("lib/xenon_advancement")

advancement.braveProven(npc:speaker(xenon.npc.promathus), user, quest)
