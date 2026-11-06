--!strict
-- Snow-covered Field 3 (140020200), portal east00: the Thief Crow's harbor while 21301 hunts it
local aran = require("lib/aran")
local aranJob = require("lib/aran_advancement")

local thief = user:quest(aran.quest.catchThatThief)
if thief.state == aran.kStarted and not thief:canComplete() then
	user:createInstance(aranJob.event.crow, aran.field.findTheBlackCrow)
end
user:warp(aran.field.penguinPort, "west00")
