--!strict
-- Getting Caught?! (23615), start script, Stephan (2159421): the solo fight in 931060030
local xenon = require("lib/xenon")
local advancement = require("lib/xenon_advancement")

advancement.gettingCaught(npc:speaker(xenon.npc.stephan), user, quest)
