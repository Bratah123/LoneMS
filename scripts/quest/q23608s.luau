--!strict
-- Modal Shift (23608), start script, Roo-D (2300000): autoStart after 23611, started and completed here with Modal Shift
local xenon = require("lib/xenon")
local advancement = require("lib/xenon_advancement")

advancement.modalShift(npc:speaker(xenon.npc.rooD), user, quest)
