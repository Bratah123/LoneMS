--!strict
-- Crimson Sky Doorway (2085001): in the dock the way into the Dragon Rider party quest, in each stage the way out
local dragonRider = require("lib/dragon_rider")
local partyQuest = require("lib/party_quest")

if user.fieldId ~= dragonRider.field.dock then
	if npc:askYesNo("Do you want to leave Crimson Sky? Your party can go on without you.") then
		dragonRider.leave(user)
	end
	return
end

if not dragonRider.hasSoaring(user) then
	npc:sayOk(dragonRider.noSoaringLine)
	return
end

local greeting = "Beyond this doorway is the Crimson Sky, where the Dragon Rider waits. A party of #b3 to 6 adventurers of level 120 or above#k who have all learned #bSoaring#k may enter."
local daily = partyQuest.dailyLine(user, dragonRider.event)
if daily ~= "" then
	greeting ..= "\r\n" .. daily
end
if npc:askYesNo(greeting .. "\r\nWill you go in?") then
	partyQuest.start(npc, user, dragonRider.event)
end
