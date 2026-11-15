--!strict
-- Philius (2159470), the dreaming Elluel 910150300: 38041-38045
local shade = require("lib/shade")

if require("lib/shade_maple").npcTalk(npc, user) then
	return
end
local dream = tonumber(shade.getRecord(user, shade.record.elfDream))
if dream ~= nil and dream >= 1 and dream <= 4 then
	npc:sayOk("(Philius has fallen into a deep sleep. He sounds like he is having a nightmare.)", { playerSpeaks = true })
else
	npc:sayOk("Welcome to Elluel, home of the Elves.")
end
