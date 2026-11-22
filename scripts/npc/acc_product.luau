--!strict
-- Intaglio, Master of Accessory Crafting (9031004) in Ardentmill
local profession = require("lib/profession")

if not require("lib/luminous_auguries").npcTalk(npc, user) then
	profession.masterTalk(npc, user, profession.skill.accessory)
end
