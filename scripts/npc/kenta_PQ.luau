--!strict
-- Kenta (9020004), placed by the run in Dangerous Cave 1 and 2: starts the defence, leads the party deeper, sees it out
local kenta = require("lib/kenta")
local partyQuest = require("lib/party_quest")

local run = user.partyQuest
if run == nil then
	npc:sayOk("The ocean creatures have suddenly become very violent...")
	return
end

local state = run.state
if user.fieldId == kenta.field.cave1 then
	local defence = state.defence
	if defence == "won" then
		local choice = partyQuest.askMenuWithQuit(
			npc,
			user,
			"You kept them away from me! The cave goes deeper from here. Shall we go on?",
			{ "Go deeper into the cave" }
		)
		if choice == 0 then
			local after = user.partyQuest
			if after ~= nil then
				after:signal("deeper")
			end
		end
	elseif defence == nil or defence == "idle" then
		local choice = partyQuest.askMenuWithQuit(
			npc,
			user,
			"The ocean creatures have suddenly become very violent... They are coming for me! Will you protect me for #b3 minutes#k?",
			{ "Protect Kenta" }
		)
		if choice == 0 then
			local after = user.partyQuest
			if after ~= nil then
				after:signal("defend")
			end
		end
	elseif defence == "running" then
		partyQuest.sayWithQuit(npc, user, "They keep coming! Hold them off a little longer!")
	else
		partyQuest.sayWithQuit(npc, user, "The ocean creatures have suddenly become very violent...")
	end
	return
end

if user.fieldId == kenta.field.cave2 then
	local down = state.pianusDown
	local needed = state.pianusNeeded or #kenta.pianusSpots
	if type(down) ~= "number" or down < needed then
		partyQuest.sayWithQuit(
			npc,
			user,
			"Pianus lives in this cave... Please defeat both of them so I can finish my research!"
		)
		return
	end
	partyQuest.askQuit(
		npc,
		user,
		"You defeated both Pianus! My research is safe thanks to you. Shall we all swim back to the surface?"
	)
	return
end

partyQuest.sayWithQuit(npc, user, "The ocean creatures have suddenly become very violent...")
