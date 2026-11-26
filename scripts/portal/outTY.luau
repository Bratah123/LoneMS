--!strict
-- Kitchen Exit (912080110 / 912080120), out00: leave the run, without the reward when it was not claimed
local tangyoon = require("lib/tangyoon")

local run = user.partyQuest
if run == nil then
	user:warp(tangyoon.field.kitchen)
	return
end
local owed = run.state.owed
if owed ~= nil and owed[user.id] ~= nil then
	if not user:speaker(tangyoon.npc.kitchen):askYesNo("You have not claimed your reward from Tangyoon yet. Leave without it?") then
		return
	end
end
user:leaveInstance()
