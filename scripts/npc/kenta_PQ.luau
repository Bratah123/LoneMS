--!strict
-- Kenta (9020004), placed by the run in Dangerous Cave 1 and 2: starts the defence, leads the party deeper, sees it out
local kenta = require("lib/kenta")

local run = user.partyQuest
if run == nil then
	npc:sayOk("The ocean creatures have suddenly become very violent...")
	return
end

local state = run.state
if user.fieldId == kenta.field.cave1 then
	local defence = state.defence
	if defence == "won" then
		if npc:askYesNo("You kept them away from me! The cave goes deeper from here. Shall we go on?") then
			run:signal("deeper")
		end
	elseif defence == nil or defence == "idle" then
		if
			npc:askYesNo(
				"The ocean creatures have suddenly become very violent... They are coming for me! Will you protect me for #b3 minutes#k?"
			)
		then
			run:signal("defend")
		end
	elseif defence == "running" then
		npc:sayOk("They keep coming! Hold them off a little longer!")
	end
	return
end

if user.fieldId == kenta.field.cave2 then
	local down = state.pianusDown
	local needed = state.pianusNeeded or #kenta.pianusSpots
	if type(down) ~= "number" or down < needed then
		npc:sayOk("Pianus lives in this cave... Please defeat both of them so I can finish my research!")
		return
	end
	if npc:askYesNo("You defeated both Pianus! My research is safe thanks to you. Shall we swim back to the surface?") then
		user:warp(kenta.field.exit)
	end
	return
end

npc:sayOk("The ocean creatures have suddenly become very violent...")
