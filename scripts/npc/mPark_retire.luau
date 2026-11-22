--!strict
-- Spiegelmann (9071005) on every Monster Park stage: leave the run
local monsterPark = require("lib/monster_park")

if user.partyQuest == nil then
	npc:sayOk(monsterPark.text.curious)
	return
end
if npc:askYesNo(monsterPark.text.retireAsk) then
	user:leaveInstance()
end
