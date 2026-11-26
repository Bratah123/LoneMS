--!strict
-- Chief Tatamo (9020016), Spiegelmann's Guest House (910002000): Dragon Rider entry and the way to the Crimson Sky Dock
local dragonRider = require("lib/dragon_rider")
local partyQuest = require("lib/party_quest")

local greeting = "Will you help an old timer out? The Dragon Rider threatens Leafre from the Crimson Sky."
local daily = partyQuest.dailyLine(user, dragonRider.event)
if daily ~= "" then
	greeting ..= "\r\n" .. daily
end

local choice = npc:askMenu(greeting, {
	"Enter the Dragon Rider party quest",
	"Go to the Crimson Sky Dock",
	"What is the Dragon Rider party quest?",
})
if choice == 0 then
	if not dragonRider.hasSoaring(user) then
		npc:sayOk(dragonRider.noSoaringLine)
		return
	end
	partyQuest.start(npc, user, dragonRider.event)
elseif choice == 1 then
	user:warp(dragonRider.field.dock)
elseif choice == 2 then
	npc:sayNext(dragonRider.explainLines[1])
	npc:sayOk(dragonRider.explainLines[2])
end
