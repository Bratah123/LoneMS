--!strict
-- Crimson Sky Doorway (2085002), hidden in the Nest until the Dragon Rider falls: the job box, then out of the run
local dragonRider = require("lib/dragon_rider")

local run = user.partyQuest
if run == nil or user.fieldId ~= dragonRider.field.nest then
	user:warp(dragonRider.field.dock)
	return
end

if run.state.riderDown ~= true then
	npc:sayOk("The Dragon Rider is still here. Defeat him first.")
	return
end

if not npc:askYesNo("You have defeated the Dragon Rider. Do you want to take your reward and leave?") then
	return
end
if dragonRider.giveBox(npc, user, run.state) then
	dragonRider.leave(user)
end
