--!strict
local maple = require("lib/kaiser_maple")

if require("lib/luminous_auguries").npcTalk(npc, user) then return end
if maple.ilji(npc, user) then
	return
end
npc:sayOk("Hm? I'm training right now.")
