--!strict

local boss = require("lib/boss")
local mirror = require("lib/dimensional_mirror")

local gollux = {}
local memories = 863010000
local heartTreeMirrorHub = "tynerum"
local golluxHeart = 9390126

local function sameRoster(before: {number}, after: {number}): boolean
	if #before ~= #after then
		return false
	end
	for index, member in before do
		if after[index] ~= member then
			return false
		end
	end
	return true
end

function gollux.enter(user: User)
	local npc = user:speaker(golluxHeart)
	if user.fieldId ~= memories or user.instanceId ~= 0 then
		return
	end
	if mirror.cameThrough(user, heartTreeMirrorHub) then
		local choice = npc:askMenu("The Heart Tree remembers the mirror that brought you here.", {
			"Enter Gollux.",
			"Return through the Dimensional Mirror.",
		})
		if user.fieldId ~= memories or user.instanceId ~= 0 then
			return
		end
		if choice == 1 then
			mirror.leave(user, heartTreeMirrorHub)
			return
		end
		if choice ~= 0 then
			return
		end
	end
	local roster = user:partyMembers()
	local withParty = user.partyLeader or #roster > 1
	if withParty and not user.partyLeader then
		npc:sayOk("Ask your party leader to speak with me when everyone is here.")
		return
	end
	if not boss.checkEntry(npc, user, "gollux") then
		return
	end
	if not npc:askYesNo("Enter Gollux? Destroying its abdomen or either shoulder weakens the head. You can also pass them by for a harder fight.") then
		return
	end
	if user.fieldId ~= memories or user.instanceId ~= 0 then
		return
	end
	if withParty ~= user.partyLeader or not sameRoster(roster, user:partyMembers()) then
		npc:sayOk("Your party has changed. Speak with me again when everyone is ready.")
		return
	end
	user:createInstance("gollux", nil, withParty)
end

function gollux.leave(user: User)
	local instance = user.instanceId
	if instance == 0 then
		return
	end
	local confirmed = user:speaker(golluxHeart):askYesNo("Leave Gollux and return to Memories of the Heart Tree? You cannot rejoin this fight.")
	if confirmed and user.instanceId == instance then
		user:leaveInstance()
	end
end

return gollux
