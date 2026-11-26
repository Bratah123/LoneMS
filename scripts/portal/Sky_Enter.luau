--!strict
-- Crimson Sky Dock (240080000), portal enter00: the leader takes the party into the Dragon Rider party quest
local dragonRider = require("lib/dragon_rider")
local partyQuest = require("lib/party_quest")

if not dragonRider.hasSoaring(user) then
	user:message(dragonRider.noSoaringLine)
	return
end
local result, line = user:checkPartyQuest(dragonRider.event)
if result == "memberRule" and type(line) == "string" then
	user:message(line)
	return
end
if result ~= "ok" then
	user:message(partyQuest.refusal(result))
	return
end
user:createInstance(dragonRider.event, nil, true)
