--!strict
-- Grant (9031000), Elder of Ardentmill: the Luminous auguries, then his quests
local profession = require("lib/profession")

if not require("lib/luminous_auguries").npcTalk(npc, user) then
	profession.grantTalk(npc, user)
end
