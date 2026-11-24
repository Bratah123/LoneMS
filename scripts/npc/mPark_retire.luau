--!strict
-- Spiegelmann (9071005) on every Monster Park stage: quit the run for the whole party
local monsterPark = require("lib/monster_park")
local partyQuest = require("lib/party_quest")

if user.partyQuest == nil then
	npc:sayOk(monsterPark.text.curious)
	return
end
partyQuest.askQuit(npc, user, monsterPark.text.retireAsk)
